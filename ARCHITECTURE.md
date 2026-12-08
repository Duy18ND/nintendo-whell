# ARCHITECTURE: Switch Game Wheel

## 1. Mục tiêu
- Đọc toàn bộ game đang cài, hiển thị icon + tên.
- Chia folder (do app tự quản lý vì Switch không có folder gốc).
- Chọn folder, bấm A: dải thẻ ngang chạy qua vạch giữa rồi dừng ở game trúng (kiểu case opening, có tiếng tách tự tổng hợp).
- Mở game trúng.
- Game mới cài hoặc đã xóa tự cập nhật nhờ quét lại danh sách mỗi lần mở app, mỗi lần vào màn hình quay và khi bấm nút làm mới.

## 2. Luồng màn hình
```
Start -> [FolderSelect] --A--> [Wheel] --(dừng)--> [Result] --A--> Launch game
              |  Y                  |  B (quay lại)       |  B (quay lại Wheel)
              v                     v
          [Assign]            [FolderSelect]
 (gán game vào folder)
```
Nút `X` (trừ màn Result và lúc đang quay): làm mới danh sách game. `+` thoát app ở mọi màn hình.

## 3. Module và interface công khai

| File | Trách nhiệm |
|---|---|
| `games.h/.cpp` | Quét game đã cài, lấy tên + icon, cache icon, tạo texture |
| `folders.h/.cpp` | Đọc/ghi `folders.json`, phân nhóm game, nhóm "Chưa phân loại" |
| `wheel.h/.cpp` | Máy trạng thái và vẽ dải thẻ case-opening |
| `launcher.h/.cpp` | Mở game theo title ID |
| `sound.h/.cpp` | Tổng hợp và phát tiếng tách / tiếng trúng (SDL audio queue) |
| `rumble.h/.cpp` | Rung HD Rumble theo nhịp thẻ qua vạch và khi trúng |
| `backdrop.h/.cpp` | 6 ảnh nền romfs (1 texture tại một thời điểm), vignette, hạt ambient, lưu `theme.txt` |
| `home_groups.h/.cpp` | Thử nghiệm: chép (chỉ đọc) dữ liệu Nhóm của màn HOME ra SD để phân tích định dạng |
| `ui.h/.cpp` | Điều phối màn hình, nhập liệu Joy-Con, vẽ chung (font, nút gợi ý) |
| `draw.h/.cpp` | Hàm vẽ dùng chung cho ui/wheel: bo góc bằng `SDL_RenderFillRect`, cắt chữ UTF-8 "..." |
| `main.cpp` | Khởi tạo/giải phóng libnx + SDL2, vòng lặp chính |

### games
```cpp
struct GameEntry {
    u64 title_id;
    std::string name;
    std::string author;
    u32 version;                    // dùng để làm mới icon cache khi game cập nhật
    std::vector<uint8_t> icon_jpeg; // dữ liệu JPEG thô (có thể rỗng)
    SDL_Texture* icon = nullptr;    // texture đã thu nhỏ, do games_ensure_texture tạo
    bool icon_failed = false;       // icon không giải mã được: games_ensure_texture không thử lại
};
bool games_init();
void games_exit();
// Quét lại, trả về chỉ game đang cài thật sự. Ghi giữ texture cũ nếu title_id + version không đổi.
bool games_refresh(std::vector<GameEntry>& games);
bool games_is_launchable(u64 title_id);   // thêm ở task 4: kiểm tra lại ngay lúc mở game
bool games_ensure_texture(SDL_Renderer* r, GameEntry& g, int size /*128*/);
void games_free_textures(std::vector<GameEntry>& games);
```

### folders
```cpp
constexpr const char* kUnassigned = "Chưa phân loại";
struct FolderStore { std::map<std::string, std::vector<u64>> folders; };
bool folders_load(FolderStore& s);   // thiếu hoặc hỏng file -> store rỗng, trả false nhưng KHÔNG crash
bool folders_save(const FolderStore& s);
std::vector<std::string> folders_names(const FolderStore& s, const std::vector<GameEntry>& games); // gồm kUnassigned nếu còn game chưa gán
std::vector<GameEntry*> folders_resolve(const FolderStore& s, const std::string& folder, std::vector<GameEntry>& games);
void folders_assign(FolderStore& s, u64 title_id, const std::string& folder);
```
Quy tắc: title ID của game đã xóa vẫn giữ trong JSON (chỉ bị ẩn khi hiển thị) để cài lại thì về đúng folder cũ.
Định dạng JSON: title ID là chuỗi hex 16 ký tự.
```json
{ "RPG": ["0100000000010000", "01007EF00011E000"], "Co-op": [] }
```

### wheel
```cpp
class CaseWheel {
public:
    void set_items(std::vector<GameEntry*> items);
    bool spin();                      // false nếu < 1 game; chọn winner trước bằng randomGet64
    void update(double dt);           // easing-out 6-8 giây
    void render(SDL_Renderer* r, TTF_Font* font);
    bool finished() const;
    GameEntry* winner() const;
};
```
Thiết kế: dải = danh sách lặp 30-60 lần (giới hạn 60-110 thẻ, xem STATUS.md), thẻ trúng đặt gần cuối, cộng độ lệch ngẫu nhiên trong thẻ. Chỉ vẽ thẻ nằm trong màn hình. Trường hợp 1 game: vẫn quay (lặp một game). Trường hợp 0 game: hiện thông báo.

### launcher
```cpp
enum class LaunchResult { Ok, NotInstalled, Unsupported, Failed };
LaunchResult launcher_launch(u64 title_id);
const char* launcher_error_text(LaunchResult r);
bool launcher_is_applet_with_suspended_app();  // thêm ở task 4: tắt âm thanh khi true
```
Không treo khi thất bại: trả mã lỗi để UI hiện thông báo. Ok = hệ thống đã nhận lệnh (`appletRequestLaunchApplication`); app không tự thoát, hệ thống tự đóng app rồi mở game.

### rumble
```cpp
bool rumble_init();   // sau padConfigureInput; lỗi thì app vẫn chạy, chỉ không rung
void rumble_exit();   // dừng rung + gỡ hook focus (khi thoát app)
void rumble_stop();   // chỉ dừng rung (trước khi mở game); rung dùng tiếp được sau đó
void rumble_update(const PadState* pad);  // mỗi khung: tắt rung khi hết thời lượng nhịp
void rumble_tick(double speed);           // speed 1 = nhanh nhất, 0 = sắp dừng
void rumble_win();
```
`rumble_stop` thêm khi sửa lỗi máy thật (lý do ở STATUS.md): trước đó màn Result gọi `rumble_exit` trước khi mở game,
nên mở game thất bại rồi bấm B quay tiếp thì không còn rung.

### backdrop
```cpp
class Backdrop {
public:
    void init(SDL_Renderer* r);   // sau romfsInit + IMG_Init; đọc theme.txt
    void shutdown();              // trước SDL_DestroyRenderer
    void cycle(int dir);          // ±1: đổi nền, ghi theme.txt (.tmp rồi rename, lỗi thì bỏ qua)
    void update(double dt);       // hạt ambient + hiệu ứng đổi nền
    void render(SDL_Renderer* r); // vẽ đầu tiên mỗi khung: ảnh (hoặc màu đặc nếu lỗi) + vignette + hạt
    const char* name() const;     // tên nền cho pill trên header
};
```

### home_groups
```cpp
// Chỉ đọc system save 0x8000000000001011 của qlaunch (group:/), chép mọi file + log.txt + games.txt
// ra sdmc:/switch/wheel/home_groups/. Không bao giờ ghi vào save hệ thống.
bool home_groups_dump(const std::vector<GameEntry>& games, std::string& message);
```
Thêm ngày 2026-12-08 (lý do ở STATUS.md): người dùng muốn lấy folder từ Nhóm của màn HOME, nhưng định dạng chưa
được công bố, nên bước đầu chỉ lấy file thật để giải mã.

## 4. Khởi tạo / giải phóng
`main.cpp`: `socketInitializeDefault()` + `nxlinkStdio()` (chỉ phục vụ log), rồi `App::init` / `run` / `shutdown`.

`App::init()` theo thứ tự: `padConfigureInput` + `padInitializeDefault` (nhập liệu bằng libnx pad, không dùng SDL joystick; lý do xem STATUS.md), `rumble_init`, `SDL_Init(VIDEO)`, `IMG_Init(JPG)`, `sound_init` (bỏ qua ở applet mode khi có game tạm dừng), `TTF_Init`, cửa sổ + renderer, `romfsInit` + font Be Vietnam Pro (lỗi thì `plInitialize` + font hệ thống), `Backdrop::init` (ảnh nền romfs), `folders_load`, `games_init` (`nsInitialize`, `ncmInitialize`), quét game lần đầu. `games_init` lỗi thì app vẫn chạy và báo trên header.

`App::shutdown()` giải phóng theo thứ tự ngược lại: mọi texture (tên thẻ, chữ, icon, ảnh nền) trước khi đóng font, `TTF_CloseFont` trước `romfsExit`, renderer trước `SDL_Quit`, `games_exit` sau cùng.

## 5. Ràng buộc
- Màn hình 1280x720 (docked 1920x1080 vẫn dùng logic 1280x720 rồi scale).
- Chạy qua album (applet mode) bị giới hạn RAM: chỉ giữ texture cho thẻ cần thiết, icon thu nhỏ 128x128.
- Cache icon trên SD, nạp lại khi `version` đổi.
- Ảnh nền: chỉ 1 texture nền tồn tại tại một thời điểm (hủy cái cũ trước khi nạp cái mới).

## 6. Rủi ro API libnx
Xem STATUS.md mục "Rủi ro / chưa xác minh". Điểm rủi ro cao nhất là `launcher_launch` và hàm kiểm tra game thực sự đang cài (loại game archived).
