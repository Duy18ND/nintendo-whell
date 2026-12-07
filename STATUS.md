# STATUS

Cập nhật lần cuối: task 5 (giao diện theo DESIGN-UI.md, font OFL romfs, README.md, TESTING.md). Chưa test trên máy thật.
Cách chia task và model: xem AGENT-PROMPTS.md.

## Cách build
- devkitPro nằm ở `C:\devkitPro` (MSYS2 riêng ở `C:\devkitPro\msys2`, `/opt/devkitpro` được mount
  tới `C:\devkitPro` qua `/etc/fstab`). Gói: `switch-dev`, `switch-sdl2`, `switch-sdl2_image`,
  `switch-sdl2_ttf`, `make`, `devkit-env`, `pkgconf` (bắt buộc: `aarch64-none-elf-pkg-config`
  gọi `pkg-config` của host). Phiên bản lúc cài: libnx 4.12.0, devkita64-gcc 16.1.0.
- Bộ cài GUI `devkitProUpdater` không chạy được ở chế độ im lặng, nên MSYS2 được dựng tay từ
  `msys2-base` + kho `dkp-libs` / `dkp-windows` của pkg.devkitpro.org.
- Build: `powershell -ExecutionPolicy Bypass -File build.ps1` (thêm `clean` để xóa build).
- Không dùng `-Wextra`: header libnx sinh hàng loạt cảnh báo `missing-field-initializers`.
- Docker Desktop trên máy này không khởi động được, không dùng.
- Ví dụ chính thức có sẵn ở `C:\devkitPro\examples\switch` (đáng đọc: `app_controldata`, `graphics/sdl2`).

## Đã làm
### Lượt 1 (kiến trúc)
- [x] AGENTS.md, ARCHITECTURE.md, DESIGN-UI.md
- [x] Khung `include/*.h` và `source/*.cpp`, thân hàm là stub
### Task 0 (môi trường)
- [x] `git init`, `.gitignore`
- [x] Chuyển `.h` vào `include/`, `.cpp` vào `source/` (trước đó nằm ở thư mục gốc)
- [x] Makefile theo mẫu switch của devkitPro: TARGET = wheel, link SDL2 + SDL2_image + SDL2_ttf qua pkg-config
- [x] AGENT-PROMPTS.md chia lại thành task 0-6, kèm model + effort đề xuất
### Task 1 (danh sách game)
- [x] `games.cpp`: liệt kê bằng `nsListApplicationRecord` (phân trang đến khi trả 0), lọc game đang cài,
      lấy tên/tác giả/icon bằng `nsGetApplicationControlData` (thử `CacheOnly` trước, rồi `Storage`)
      + `nsGetApplicationDesiredLanguage` (dự phòng `nacpGetLanguageEntry`, rồi ngôn ngữ đầu tiên có tên),
      sắp xếp theo tên.
- [x] Review bởi Opus 5.5 (đối chiếu Sphaira `ui/menus/game_menu.cpp`), sửa lỗi: bản đầu bắt buộc
      `nsIsAnyApplicationEntityInstalled` = true nên **ẩn mọi game thẻ** (ns không tính nội dung trên thẻ
      là installed). Nay game thẻ được xét riêng; danh sách game trên thẻ đọc bằng
      `fsDeviceOperatorIsGameCardInserted` + CSDL ncm của thẻ (`ncmContentMetaDatabaseListApplication`),
      giống Sphaira. `games_init` thêm `ncmInitialize` (lỗi thì chỉ mất game thẻ).
- [x] Logic "đang cài" (`query_installed`): `on_card || (installed_ns && (không đọc được meta || base Application
      nằm ngoài GameCard))`. Content meta lấy bằng `nsCountApplicationContentMeta` rồi
      `nsListApplicationContentMetaStatus` một lần.
- [x] Version = bản cao nhất của content meta loại Application/Patch (`nsListApplicationContentMetaStatus`).
- [x] Giữ tên + texture cũ khi title_id + version không đổi; texture game đã xóa/đổi version được giải phóng.
- [x] Cache trên SD: `sdmc:/switch/wheel/cache/<TID 16 hex>.bin` = header (magic `WHC1`, version,
      độ dài) + tên + tác giả + JPEG. Sai magic/version thì đọc lại từ ns và ghi đè. Ghi qua file `.tmp`
      rồi rename để không để lại file hỏng.
- [x] RAM: lúc quét không nạp JPEG nếu đã có cache. `games_ensure_texture` đọc JPEG từ cache, thu nhỏ
      128x128 (`SDL_SoftStretchLinear`), tạo texture rồi bỏ JPEG thô. JPEG chỉ nằm lại trong RAM khi
      không ghi được cache.
- [x] `ui.cpp` mức tối thiểu: SDL2 video + renderer vsync, font hệ thống (`pl`), màn hình lưới tạm
      6x3 (icon + tên 2 dòng + title ID/version), D-pad chọn, `X` quét lại, `+` thoát.
      Mỗi khung hình tạo tối đa 4 texture icon để không giật khi cuộn.

### Task 2 (dải thẻ case-opening + âm thanh)
- [x] `wheel.cpp`: winner chọn trước bằng `randomGet64`, thẻ trúng ở vị trí `độ dài - 5`, dừng lệch
      ngẫu nhiên 10-90% trong thẻ, easing-out quart, thời gian ngẫu nhiên 6-8 giây. Chỉ vẽ thẻ trong
      màn hình, mép trái/phải mờ dần, thẻ xa vạch tối hơn, vạch giữa có tam giác trên/dưới.
      1 game vẫn quay; 0 game hiện "Folder này chưa có game". Gọi `spin()` lại sau Finished là quay được.
- [x] **Độ dài dải = clamp(số game x 40, 60, 110) thẻ**, không lặp nguyên danh sách 30-60 lần khi danh
      sách dài. Lý do: 200 game x 40 = 8000 thẻ trong 7 giây thì chạy quá nhanh, không nhìn thấy gì.
      Danh sách ngắn: lặp danh sách, mỗi vòng xáo lại. Danh sách dài: mỗi thẻ là game ngẫu nhiên.
- [x] **Âm thanh (người dùng yêu cầu, đổi quy tắc "Không có âm thanh")**: `sound.h/.cpp` mới.
      Tiếng "tách" tổng hợp bằng code (sin tắt nhanh + nhiễu ngắn, 3 cao độ theo tốc độ dải), phát mỗi lần
      thẻ qua vạch, tối đa ~33 tiếng/giây; tiếng trúng 2 nốt khi dừng. Không dùng file âm thanh nào,
      không lấy âm thanh CS:GO/CS2 (asset của Valve). SDL audio (`SDL_QueueAudio`); mở thiết bị lỗi thì
      app vẫn chạy, chỉ không có tiếng. AGENTS.md, ARCHITECTURE.md, DESIGN-UI.md, AGENT-PROMPTS.md đã sửa theo.
- [x] `wheel.h`: chỉ thêm thành viên private (dải, cache texture tên). Interface public giữ nguyên.
- [x] `ui.cpp`: lưới tạm bấm `A` vào màn quay (tạm quay trên toàn bộ game, task 3 đổi sang folder).
      Wheel: `A` quay, `B` quay lại, `X` làm mới, mọi nút bị khóa khi đang quay (trừ `+`).
      Result: thẻ trúng phóng to 1.3x, viền nhấp nháy, `A` gọi `launcher_launch` (stub, sẽ hiện lỗi
      "Chua ho tro mo game" đến task 4), `B` về màn quay.
- [x] Vào màn quay và bấm `X` đều quét lại game rồi `set_items` lại (con trỏ cũ hỏng sau khi quét).

### Task 3 (folder)
- [x] `folders.cpp`: parser JSON tự viết (chỉ nhận object -> mảng chuỗi hex 16 ký tự, hỗ trợ escape và
      `\uXXXX` kể cả surrogate). Sai cấu trúc ở đâu cũng = hỏng: store rỗng, `folders_load` trả false.
      File hỏng không bị ghi đè âm thầm: lần ghi đầu đổi tên nó thành `folders.json.bak`. Ghi qua `.tmp`
      rồi rename. Không dùng `switch-libjson-c` để khỏi thêm thư viện.
- [x] Đã test trên PC (g++ của MSYS2 devkitPro, header giả cho libnx/SDL): dữ liệu hợp lệ, tên có dấu,
      emoji, 14 kiểu file hỏng, round-trip escape, gán / gỡ / resolve, game đã xóa vẫn giữ ID. Tất cả qua.
      Test nằm ngoài repo, chưa đưa vào project.
- [x] **`kUnassigned` chốt là `"Chưa phân loại"` (có dấu), khớp ARCHITECTURE.md.** Đây là folder ảo,
      không bao giờ ghi vào JSON (khóa trùng tên trong file bị bỏ qua), nên không ảnh hưởng dữ liệu đã lưu.
- [x] FolderSelect: danh sách folder + số game, `A` vào màn quay, `Y` sang Assign, `-` bấm 2 lần để xóa
      folder (game trong đó về Chưa phân loại), `X` làm mới. "Chưa phân loại" chỉ hiện khi còn game chưa gán.
- [x] Assign: trái = game (icon 48 + tên + folder hiện tại), phải = folder + "Chưa phân loại (bỏ khỏi
      folder)" + "Tạo folder mới" (bàn phím ảo swkbd, tối đa 32 ký tự). `L`/`R` lật trang. Gán xong tự lưu
      và nhảy xuống game tiếp theo.
- [x] Làm mới: khi mở app, khi vào màn quay, khi bấm `X` (mọi màn trừ Result, không khi đang quay).
      Sau mỗi lần quét: dựng lại danh sách folder và `set_items` lại cho dải.
- [x] Bỏ lưới tạm của task 1. `draw_text` có cache texture (quá 300 thì xóa hết).

### Rung theo nhịp (người dùng yêu cầu)
- [x] `rumble.h/.cpp` mới: mỗi thẻ qua vạch rung một nhịp 28 ms (cùng lúc tiếng tách), tối đa ~22 nhịp/giây;
      dừng ở game trúng rung 160 ms mạnh hơn. Chạy nhanh rung nhẹ, chậm lại rung rõ hơn.
- [x] Theo ví dụ chính thức `examples/switch/hid/vibration`: `hidInitializeVibrationDevices` cho cầm tay,
      Joy-Con đôi (No1), Pro Controller (No1); `hidSendVibrationValues` để rung, gửi amp = 0 để dừng.
      Tay cầm đang dùng chọn mỗi khung hình bằng `padIsHandheld` / `padGetStyleSet`.
      Joy-Con cầm đơn (1 handle) chưa hỗ trợ. Lỗi khởi tạo thì app vẫn chạy, chỉ không rung.

### Task 4 (mở game, Opus 5.5)
- [x] `launcher_launch`: (1) kiểm tra lại game còn chơi được ngay lúc bấm (`games_is_launchable`: archived,
      thẻ đã rút) -> `NotInstalled`; (2) kiểm tra loại applet -> `Unsupported`; (3)
      `appletRequestLaunchApplication(title_id, nullptr)` -> lỗi thì `Failed` (log module/desc qua nxlink).
      Giống hệt Sphaira `ui/menus/game_menu.cpp` LaunchEntry.
- [x] **Applet mode và title takeover** (theo header applet.h: "Only available with AppletType_*Application,
      or AppletType_LibraryApplet on [5.0.0+]"):
      - Title takeover (giữ R khi mở game -> hbmenu): app là Application -> mở được.
      - Applet mode (Album -> hbmenu): app là LibraryApplet -> mở được từ firmware 5.0.0.
      - Loại khác -> `Unsupported`, thông báo hướng dẫn mở bằng title takeover.
- [x] **Sau khi gửi lệnh thành công app KHÔNG tự thoát** (Sphaira cũng không): hệ thống tự đóng app rồi mở game.
      Tự thoát ở title takeover sẽ quay về hbloader/hbmenu, có thể tranh chấp với lệnh mở game. UI hiện
      "Đang mở game...", khóa nút; sau 8 giây mà app vẫn chạy thì gợi ý bấm HOME, cho `B` quay lại.
      Dừng rung trước khi gửi lệnh.
- [x] `NotInstalled` ở màn Result: không quét lại ngay (sẽ xóa winner đang hiển thị), quét khi bấm `B`.
- [x] **Sửa rủi ro fatal âm thanh**: SDL2 của devkitPro phát âm thanh qua audren (đã kiểm tra bằng `nm` trên
      `libSDL2.a`). Sphaira issue #92: audren ở applet mode khi có game tạm dừng gây fatal. Nay không gọi
      `sound_init` trong trường hợp đó (`launcher_is_applet_with_suspended_app`: applet type khác Application
      và `pmdmntGetApplicationProcessId` thành công, giống Sphaira `IsAppletWithSuspendedApp`).
- [x] **Thêm interface (không đổi cái cũ)**: `games_is_launchable(u64)` trong games.h (launcher cần kiểm tra
      lại bằng đúng logic lọc của games.cpp, không chép lại code thẻ/ncm); `launcher_is_applet_with_suspended_app()`
      trong launcher.h (UI cần để quyết định bật âm thanh). ARCHITECTURE.md đã thêm hai hàm này.
- [x] Thông báo lỗi tiếng Việt có dấu, có hướng dẫn cách xử lý cho từng mã.
### Task 5 (giao diện, font romfs, tài liệu)
- [x] `romfs/fonts/`: nhúng bộ font **Be Vietnam Pro** (`BeVietnamPro-Regular.ttf` ~133 KB, `BeVietnamPro-Bold.ttf` ~140 KB)
      cùng `OFL.txt` (SIL Open Font License 1.1). Đã kiểm tra bảng `cmap` của cả hai file: đủ 100% glyph tiếng Việt
      có dấu và mọi ký tự hiển thị trong UI (`missing = []`). Lưu ý: nếu game có tiêu đề tiếng Nhật/Trung/Hàn (CJK)
      thì Be Vietnam Pro không có glyph CJK (chưa ghép fallback theo ký tự; fallback font hệ thống chỉ dùng khi không mở được romfs).
- [x] `ui.cpp`: hoàn thiện giao diện 1280x720 logic (`SDL_RenderSetLogicalSize`) nền xanh đen + 1 màu nhấn Cyan (`#00D4FF`),
      không dùng asset Valve/CS2 hay bên thứ ba, giữ nguyên logic `games` / `folders` / `launcher` / `sound` / `rumble`:
      - Gọi `romfsInit()` / `romfsExit()` trong `App::init()` / `App::shutdown()`, mở nhiều cỡ chữ (title, bold, card, winner 34pt, regular, hint, badge), dự phòng font hệ thống `pl` nếu romfs lỗi.
      - Header có thanh nhấn dọc + pill trạng thái; thanh gợi ý nút cố định ở chân màn hình với huy hiệu Joy-Con (`A`, `B`, `X`, `Y`, `-`, `+`, `L/R`, `<`).
      - `FolderSelect`: danh sách dọc ở giữa, mục chọn phóng to nhẹ + viền sáng Cyan + quầng nhẹ, vạch màu theo folder + pill số game, thanh cuộn dọc.
      - `Wheel`: nhãn ngữ cảnh folder ở trên, dải thẻ ở giữa (~1/3 chiều cao), gợi ý trạng thái bên dưới.
      - `Result`: nền mờ tối, hiệu ứng mở ~180 ms, thẻ trúng phóng to ~1.3x + viền Cyan nhấp nháy nhẹ, tên game cỡ lớn 34pt căn giữa (cache texture), banner lỗi/đang mở game rõ ràng.
      - `Assign`: 2 cột có khung viền báo cột đang focus, icon nhỏ + tên + tag màu folder, nút "+ Tạo folder mới" nổi bật.
      - Chuyển cảnh mượt ~160 ms (fade nhẹ, không cấp phát render target để tiết kiệm RAM applet mode).
- [x] `wheel.cpp` + `wheel.h`: chỉ sửa phần vẽ theo DESIGN-UI.md, giữ nguyên toàn bộ logic quay/random/easing/âm thanh/rung:
      - Khung thẻ bo góc tự vẽ bằng `SDL_RenderFillRect`, có dải màu & viền màu theo folder; thẻ gần vạch chỉ sáng hơn thẻ xa; 2 mép mờ dần 30 bước; vạch chỉ giữa Cyan có quầng nhẹ và 2 tam giác trên/dưới vẽ bằng scanline (không còn phụ thuộc `SDL_RenderGeometry`).
      - Tên game trên thẻ tự xuống tối đa 2 dòng theo từ và cắt UTF-8 an toàn bằng `"..."`.
      - **Bổ sung interface không phá vỡ tương thích trong `wheel.h`**: thêm `void set_folder_color(SDL_Color color)` (mặc định Cyan) để `ui.cpp` truyền màu viền thẻ theo folder đúng yêu cầu DESIGN-UI.md.
- [x] `docs/ui-preview.html`: bản preview tương tác `1280x720` trên trình duyệt (dùng trực tiếp font trong `romfs/fonts/`) để xem UI/UX cả 4 màn hình trước khi test trên máy.
- [x] `README.md` (cách build Windows/Linux/macOS, cài đặt SD/nxlink, điều khiển, đường dẫn SD, giấy phép font OFL) và `TESTING.md` (checklist test máy thật đủ 8 nhóm ca, gồm 0/1/nhiều game, JSON hỏng, game mới cài, game đã xóa/rút thẻ, mở game thất bại).

## Lệch giữa tài liệu và code (đã biết)
- **Nhập liệu dùng `pad` của libnx (`padUpdate` / `padGetButtonsDown`), không dùng SDL joystick.**
  Lý do: hằng số nút có trong header libnx (`HidNpadButton_*`), còn số nút SDL trên Switch chỉ có
  trong ví dụ, không có định nghĩa chính thức. Vì vậy `SDL_Init` chỉ bật `SDL_INIT_VIDEO`.
  ARCHITECTURE.md mục 4 đã sửa theo.
- `games_init()` được gọi trong `App::init()` (sau SDL), không phải trong `main.cpp`.
  `games_init` thất bại thì app vẫn chạy và hiện thông báo.
- `romfsInit()` / `romfsExit()` được gọi trong `App::init()` / `App::shutdown()` (cùng chỗ với `games_init()` và `plInitialize()`), không phải trong `main.cpp`. Nếu mở romfs lỗi, app tự dự phòng sang font hệ thống `pl`.
- **Ảnh nền `romfs/backgrounds/` và icon `wheel.jpg` có nhân vật của bên thứ ba** (Nintendo, Pokémon,
  Hollow Knight, Celeste...), trái quy tắc "không dùng asset bên thứ ba" trong AGENTS.md.
  Người dùng quyết định ngày 2026-12-07: **dự án chỉ dùng cá nhân, không chia sẻ `.nro`**, nên được phép
  đóng các ảnh này vào romfs. Nếu sau này muốn chia sẻ thì phải thay bằng nền tự vẽ trước.

## Lưu ý cho task sau
- **`games_refresh` gán lại cả vector `games_`: mọi `GameEntry*` cũ (wheel, folders_resolve) đều
  hỏng sau khi quét lại.** Task 2/3 phải gọi lại `folders_resolve` + `wheel_.set_items` sau mỗi lần quét,
  và không quét lại khi đang quay.
- Game không đọc được control data bị bỏ khỏi danh sách (log qua nxlink).
- Quét lần đầu (chưa có cache) có thể mất vài giây với nhiều game: hiện chữ "Đang quét..." trong lúc chờ.
- Đổi ngôn ngữ hệ thống không làm mới tên đã cache (chỉ làm mới khi version đổi). Xóa thư mục cache để làm mới.
- JSON (task 3): kho devkitPro có `switch-libjson-c` 0.16. Không có nlohmann/cJSON. Cấu trúc dữ liệu
  đơn giản nên tự viết parser tối giản cũng được; nếu dùng libjson-c thì thêm vào Makefile.

### Task 6 (review cuối, 2026-12-07)
Đọc lại toàn bộ code như người ngoài. Đối chiếu lại với header trong `C:\devkitPro`: libnx 4.12.0,
SDL 2.28.5, SDL_ttf 2.22.0. Thứ tự tham số và kiểu của mọi hàm đang dùng đều khớp
(`nsListApplicationContentMetaStatus`, `ncmContentMetaDatabaseListApplication`, `hidInitializeVibrationDevices`,
`swkbdShow`, `appletRequestLaunchApplication`, `TTF_SetFontWrappedAlign`, `SDL_SoftStretchLinear` cần 2 surface
cùng định dạng 32bpp: đúng, cả hai là ABGR8888). Không tìm thấy lỗi crash hay rò rỉ thật sự.

**Lỗi mức trung bình (đã sửa):**
- [x] **Icon lỗi bị thử lại ở mỗi khung hình.** Game có icon không giải mã được (cache thiếu icon, JPEG hỏng,
      `IMG_Init` lỗi) làm `games_ensure_texture` mở file trên SD và giải mã lại 60 lần/giây cho mỗi thẻ đang hiện.
      Dải sẽ giật khi quay. Sửa: thêm `bool icon_failed` vào `GameEntry`. Lần lỗi đầu đặt cờ; `games_refresh`
      tạo entry mới nên bấm `X` là thử lại. **Đổi interface**: thêm một trường vào `GameEntry` (không đổi hàm nào).
      Lý do: không có trường này thì không có chỗ nào nhớ trạng thái lỗi theo từng game. ARCHITECTURE.md đã cập nhật.
- [x] **VRAM icon tăng dần không giới hạn.** Texture icon (128x128 RGBA = 64 KB) chỉ được giải phóng khi quét lại
      mà game đổi version, hoặc khi thoát app. Lần lượt mở nhiều folder, hoặc cuộn hết màn Assign, sẽ giữ icon của
      mọi game: 300 game ~ 19 MB. Điều này đáng lo ở applet mode. Sửa: `reload_wheel_items` chỉ giữ icon của game
      trong folder đang quay. Rời màn Assign bằng `B` cũng gọi hàm này. Icon khác nạp lại từ cache SD khi cần.
- [x] **Giật khi quay folder lớn.** Trước đây mỗi khung nạp tối đa 3 icon JPEG, kể cả lúc dải chạy nhanh.
      Sửa: khi đang quay chỉ nạp 1 icon thẻ đang hiện mỗi khung, cộng 1 icon trong nhóm `target ± 4`.
      Nhờ vậy khi dải chậm lại thì các thẻ quanh vị trí dừng đã có hình.
- [x] **Tạo/hủy texture chữ ở mỗi khung hình.** Banner lỗi mở game nhiều dòng ở màn Result, và chữ
      "Folder này chưa có game" trong `CaseWheel::render`, tạo rồi hủy texture 60 lần/giây. Không rò rỉ,
      nhưng tốn CPU/GPU và gây phân mảnh bộ nhớ. Sửa: cache lại (`g_ui.error_tex`, `CaseWheel::empty_tex_`) và
      giải phóng chúng trước khi hủy renderer.

**Lỗi nhẹ (đã sửa):**
- [x] `games_init` rò rỉ `g_control` (~144 KB) khi `nsInitialize` lỗi, vì khi đó `games_exit` không được gọi.
- [x] `.gitignore` thêm `assets/bg_raw/`: 40 MB ảnh PNG gốc chưa được track, rất dễ bị commit nhầm.

**Đã kiểm tra, không có lỗi:**
- Thứ tự thoát app: cache winner/lỗi -> texture tên của dải (`set_items({})`) -> `text_cache_` -> icon game ->
  `TTF_CloseFont` (mọi cỡ chữ) -> `romfsExit` (sau khi đã đóng font mở từ romfs) -> `plExit` -> renderer -> window
  -> rung -> âm thanh -> `TTF_Quit`/`IMG_Quit`/`SDL_Quit` -> `ns`/`ncm`. Mọi bước đều kiểm tra null, nên an toàn
  cả khi `init` lỗi giữa chừng.
- `text_cache_` có giới hạn 320 mục và bị xóa sau `SDL_RenderPresent`. Cache tên trên dải giới hạn theo số game
  trong folder (dải tối đa 110 thẻ) và bị xóa ở mỗi lần `set_items`.
- Tính năng nền ảnh đổi bằng L/R **chưa có trong C++**: mới có ở `docs/ui-preview.html`. Khi port phải giữ
  tối đa 2 texture nền (cũ + mới để crossfade), hủy texture cũ sau khi crossfade xong, và nạp 1280x720 từ romfs
  (mỗi texture ~3,5 MB VRAM).
- **Dung lượng**: `wheel.nro` ~10,4 MB. Phần code là text+data+bss ~9,3 MB, chủ yếu do link tĩnh SDL2.
  romfs 1,3 MB, gồm font 280 KB và 6 ảnh nền JPEG 1280x720 (130-210 KB mỗi ảnh). romfs được đọc từ file khi cần,
  không nạp hết vào RAM. Không có ảnh nặng lạc trong romfs: ảnh PNG gốc nằm ở `assets/bg_raw/`, ngoài romfs.
  Icon `wheel.jpg` 256x256 đúng chuẩn NRO.
- Edge case:
  - 0 game: màn chính báo "Không tìm thấy game nào". Folder rỗng: dải hiện thông báo, `A` không quay.
  - 1 game: dải lặp game đó, winner luôn là nó.
  - Từ 3 game trở lên (n*40 > 110): mỗi thẻ là một game ngẫu nhiên, dải dài 110 thẻ.
  - `folders.json` hỏng: dùng store rỗng, báo trên header, bản hỏng đổi tên thành `.bak` ở lần ghi đầu.
  - Icon null: vẽ ô giữ chỗ.
  - Bấm phím khi đang quay: chỉ `+` có tác dụng. Thoát giữa chừng vẫn dừng rung và đóng âm thanh.
  - Rút thẻ ở màn Result: `launcher_launch` kiểm tra lại, trả `NotInstalled`, và chỉ quét lại khi bấm `B`,
    nên con trỏ winner không bị hỏng.
  - Mở game thất bại: hiện banner lỗi, vẫn ở màn Result, `A` thử lại được.

### Task 6, lượt 2 (kiểm tra A–Z trước khi lên máy thật, 2026-12-07)
**Lỗi mức trung bình (đã sửa):**
- [x] **`folders.json` có BOM UTF-8 bị coi là hỏng.** Notepad trên Windows hay lưu kiểu "UTF-8 with BOM". Người dùng
      sửa tay xong thì lần mở sau app báo hỏng, và ở lần lưu đầu đổi file thành `.bak`, làm mất hết folder.
      Sửa: `folders_load` bỏ 3 byte BOM ở đầu file trước khi parse.
- [x] **Cắt chữ "..." chạy lại ở mỗi khung hình.** `render_text` gọi `truncate_ellipsis`: bỏ từng ký tự rồi gọi
      `TTF_SizeUTF8` lại. Một tên game dài tốn hàng chục lần gọi mỗi dòng, mỗi khung, nên màn Assign có thể tới
      vài trăm lần gọi mỗi khung. Sửa: cache kết quả theo (cỡ chữ, độ rộng, chuỗi) trong `g_ui.trunc_cache`.
      Cache này bị xóa cùng `text_cache_`, và cũng tự xóa khi vượt 640 mục.

**Kiểm thử trên PC (chạy tạm trong scratchpad, không để file trong repo):**
- `folders.cpp` biên dịch bằng g++ 16.2 (MSYS2 devkitPro) với `-Wall -Wextra`, đường dẫn `sdmc:/` đổi sang thư mục
  tạm. Kết quả **59/59 kiểm tra đạt**. Các ca đã chạy:
  - Thiếu file; JSON hợp lệ có tiếng Việt, `\u` escape, emoji (UTF-8 thô và cặp surrogate); khóa trùng thì gộp,
    ID trùng thì bỏ; khóa "Chưa phân loại" bị bỏ qua.
  - 18 ca hỏng: rỗng, cắt cụt, ID ngắn hoặc sai hex, dấu phẩy thừa, rác sau `}`, escape sai, surrogate lẻ, ký tự
    điều khiển, `null`, chỉ có BOM... Tất cả cho store rỗng, không crash.
  - BOM + CRLF đọc được.
  - File hỏng không bị đụng tới khi chưa ghi; lần ghi đầu tạo `.bak` đúng nội dung cũ; lần ghi sau không ghi đè `.bak`.
  - Đọc/ghi lại tên có `"`, `\`, tab, emoji vẫn khớp.
  - Assign/resolve/names: chuyển folder, gỡ về "Chưa phân loại", giữ ID game đã xóa, cài lại thì tự về folder cũ;
    0 game thì không có "Chưa phân loại".
  - Không bao giờ ghi folder ảo hoặc tên rỗng; store rỗng ghi ra `{}`; 200 game / 50 folder ghi rồi đọc lại khớp.
- Glyph: script Python + fontTools lấy mọi chuỗi literal hiển thị trong `ui.cpp`, `wheel.cpp`, `launcher.cpp`,
  `folders.h` (bỏ comment và log `printf`). Có 113 ký tự khác nhau; **thiếu 0** ở cả `BeVietnamPro-Regular.ttf`
  lẫn `BeVietnamPro-Bold.ttf`.

**Build và đóng gói:** `build.ps1 clean` rồi `build.ps1`: 0 lỗi, 0 cảnh báo. Đã đọc phần ASET bên trong `wheel.nro`
(10 411 377 byte) để xác nhận:
- icon trùng byte với `wheel.jpg` (256x256); NACP tên "Game Wheel";
- romfs 1 238 796 byte chứa đủ 6 JPEG nền, 2 font và `OFL.txt`; phần code 9 129 984 byte.

**Chưa có trong C++ (không phải lỗi):** đổi 6 ảnh nền bằng `L`/`R`. Ảnh đã nằm trong romfs nhưng chưa có code nạp:
đây là phần port giao diện từ `docs/ui-preview.html`, đang chờ người dùng duyệt. Yêu cầu khi port:
- tối đa 1 texture nền thường trực, 2 texture trong 220 ms crossfade;
- hủy texture cũ trước khi nạp texture mới;
- giải phóng trong `App::shutdown()` trước khi hủy renderer;
- nếu nạp ảnh nền lỗi thì dùng nền màu `kBg`.

## Việc cần làm
- [x] Task 5: giao diện, font romfs có dấu tiếng Việt, README.md, TESTING.md
- [x] Task 6: review cuối (chi tiết ở 2 mục Task 6 phía trên)
- [ ] Port giao diện mới từ `docs/ui-preview.html` sang C++ (chờ người dùng duyệt)
- [ ] Test trên máy thật theo TESTING.md

## Rủi ro / chưa xác minh
Các tên hàm dưới đây đã đối chiếu với header libnx 4.12.0. Phần "chưa xác minh" là **hành vi trên máy thật**.

| Mục | API | Trạng thái | Ghi chú |
|---|---|---|---|
| Khởi tạo ns | `nsInitialize` / `nsExit` | Header OK | TODO(verify): quyền truy cập ns từ .nro ở applet mode và title takeover |
| Liệt kê bản ghi | `nsListApplicationRecord` | Header OK | Bản ghi gồm cả game archived, nên phải lọc |
| Lọc game archived | `nsIsAnyApplicationEntityInstalled` + `nsCountApplicationContentMeta` + `nsListApplicationContentMetaStatus` | **TODO(verify)** | Phần archived giống Sphaira. Phần "chỉ còn update thì ẩn" là của mình, Sphaira không làm. Cần test: game archived, game chỉ còn update, game thẻ có update trên SD |
| Game trên thẻ | `fsOpenDeviceOperator` + `fsDeviceOperatorIsGameCardInserted` + `ncmOpenContentMetaDatabase(GameCard)` + `ncmContentMetaDatabaseListApplication` | Giống Sphaira | TODO(verify): thẻ mới cắm lần đầu có bản ghi ns chưa (code đã gộp ID trên thẻ vào danh sách quét để phòng) |
| Switch 2 | `nsGetApplicationControlData2` | Chưa làm | Sphaira dùng hàm này trên Switch 2 để lấy icon. Atmosphere hiện chỉ chạy Switch 1 nên bỏ qua |
| Tên + icon | `nsGetApplicationControlData` (Source_Storage) | Header OK | Icon size = `actual_size - sizeof(NacpStruct)`, theo ví dụ `app_controldata` |
| Ngôn ngữ tên | `nsGetApplicationDesiredLanguage`, dự phòng `nacpGetLanguageEntry` | Header OK | |
| Font | `romfsInit()` + `TTF_OpenFont("romfs:/fonts/BeVietnamPro-*.ttf")` (dự phòng `plGetSharedFontByType`) | Header OK, đã đóng gói vào `.nro` | TODO(verify): kiểm tra hiển thị thực tế cầm tay 720p & docked 1080p; lưu ý Be Vietnam Pro không có glyph CJK |
| Rung | `hidInitializeVibrationDevices` / `hidSendVibrationValues` | **TODO(verify)** | Cảm giác của biên độ/tần số trên Joy-Con và Pro; rung có bị kẹt nếu bấm HOME đúng lúc đang rung không |
| VRAM ở applet mode | icon 64 KB/game (chỉ folder đang quay), tên thẻ ≤110 texture, `text_cache_` ≤320 | **TODO(verify)** | Đo bộ nhớ thật khi mở folder 200+ game ở applet mode (Album). Code đã giới hạn ở task 6, nhưng chưa đo trên máy |
| Tốc độ giải mã icon | `IMG_Load_RW` + `SDL_SoftStretchLinear` | **TODO(verify)** | Mỗi icon mất bao nhiêu ms trên máy; khi quay đã giới hạn 1+1 icon/khung |
| Bàn phím ảo | `swkbdCreate` / `swkbdShow` | **TODO(verify)** | Library applet: có thể không mở được khi app chạy ở applet mode (album). Lỗi thì chỉ không tạo được folder |
| Mở game | `appletRequestLaunchApplication` | Header OK, giống Sphaira | **TODO(verify)**: (a) app có bị hệ thống đóng ngay sau khi gửi lệnh ở cả 2 chế độ không; (b) applet mode khi đang có game khác tạm dừng: lỗi, hỏi đóng game, hay mở luôn; (c) title takeover khi game trúng chính là game đang bị chiếm |
| Kiểm tra game tạm dừng | `pmdmntInitialize` / `pmdmntGetApplicationProcessId` | Header OK, giống Sphaira | Dùng để tắt âm thanh ở applet mode |
| Số ngẫu nhiên | `randomGet64` | Header OK, đã dùng | `switch/kernel/random.h` |
| Âm thanh | SDL2 audio (`SDL_OpenAudioDevice`, `SDL_QueueAudio`) | **TODO(verify)** | Độ trễ tiếng tách so với hình, âm lượng trên loa máy/TV. Có cần `SDL_HINT_AUDIO_*` riêng cho Switch không |
| Vẽ bo góc & tam giác | Scanline `SDL_RenderFillRect` (bỏ `SDL_RenderGeometry`) | Đã giải quyết | Đổi sang vẽ bằng `SDL_RenderFillRect`, không còn phụ thuộc `SDL_RenderGeometry` trên driver Switch |

## Cách test task 1 trên máy (nxlink)
1. Bật Switch vào hbmenu, bấm `Y` (chờ nxlink). Nên mở hbmenu bằng cách giữ `R` khi mở một game
   (title takeover) để có đủ RAM.
2. Trên PC: `C:\devkitPro\tools\bin\nxlink.exe -s wheel.nro` (`-s` để xem log).
3. Kiểm tra: số game đúng, tên + icon đúng, game archived không hiện, `X` quét lại nhanh (dùng cache),
   cài/xóa một game rồi bấm `X` thì danh sách cập nhật, thư mục `sdmc:/switch/wheel/cache/` có file `.bin`.

## Cách test task 2
1. Lưới game -> `A` vào màn quay -> `A` quay. Kiểm tra: dải chạy mượt, chậm dần 6-8 giây, dừng ở thẻ
   có viền sáng, thẻ dưới vạch đúng là game hiện ở màn Result.
2. Tiếng tách khớp lúc thẻ qua vạch, thưa dần khi chậm lại, có tiếng trúng lúc dừng.
3. Thử folder 1 game, folder nhiều game, quay nhiều lần liên tiếp.

## Cách test task 3
1. Lần đầu chỉ có "Chưa phân loại". `Y` -> Phải -> "Tạo folder mới" -> nhập tên -> gán vài game.
2. Thoát, mở lại: folder còn nguyên, `sdmc:/switch/wheel/folders.json` đúng dạng.
3. Sửa tay folders.json cho hỏng -> mở app: có thông báo, không crash; gán 1 game -> có `folders.json.bak`.
4. Xóa 1 game đã gán -> `X`: game biến khỏi folder, ID vẫn trong JSON; cài lại -> về đúng folder.
5. Cài game mới -> `X`: game hiện ở "Chưa phân loại".
6. Folder rỗng -> `A`: màn quay hiện "Folder này chưa có game".
7. `-` hai lần để xóa folder.

## Cách test task 4
1. Title takeover (giữ R khi mở một game -> hbmenu -> wheel.nro): quay, `A` mở game -> game trúng mở ra.
2. Applet mode (Album -> hbmenu) khi KHÔNG có game nào đang mở: như trên.
3. Applet mode khi CÓ game đang tạm dừng: app hiện "Tắt âm thanh vì đang có game tạm dừng", không crash.
   Bấm mở game: ghi lại hệ thống làm gì (lỗi / hỏi đóng game / mở luôn) và mã lỗi trong log nxlink.
4. Game thẻ: quay trúng game thẻ, rút thẻ, bấm `A` -> báo "Game không còn chơi được", `B` -> danh sách quét lại.
5. Nếu sau 8 giây game chưa mở: ghi lại log `[launcher]` gửi cho agent.

## Câu hỏi mở cho người dùng
- (Đã chốt mặc định) Mở game thất bại: ở lại màn Result, hiện lỗi + hướng dẫn, `B` quay lại màn quay.
