# STATUS

Cập nhật lần cuối: 2026-12-08, sửa 2 lỗi thấy khi chạy trên Switch OLED thật (rung, ảnh nền).
App đã chạy trên Switch OLED thật; các mục mới cần test lại ở TESTING.md mục 9 và 10.
Checklist test trên máy: TESTING.md. Cách build và cài: README.md.

## Cách build
- devkitPro nằm ở `C:\devkitPro` (MSYS2 riêng ở `C:\devkitPro\msys2`, `/opt/devkitpro` được mount
  tới `C:\devkitPro` qua `/etc/fstab`). Gói: `switch-dev`, `switch-sdl2`, `switch-sdl2_image`,
  `switch-sdl2_ttf`, `make`, `devkit-env`, `pkgconf` (bắt buộc: `aarch64-none-elf-pkg-config`
  gọi `pkg-config` của host). Phiên bản lúc cài: libnx 4.12.0, devkita64-gcc 16.1.0.
- Bộ cài GUI `devkitProUpdater` không chạy được ở chế độ im lặng, nên MSYS2 được dựng tay từ
  `msys2-base` + kho `dkp-libs` / `dkp-windows` của pkg.devkitpro.org.
- Build: `powershell -ExecutionPolicy Bypass -File build.ps1` (thêm `clean` để xóa build).
- Không dùng `-Wextra`: header libnx sinh hàng loạt cảnh báo `missing-field-initializers`.
- Ví dụ chính thức có sẵn ở `C:\devkitPro\examples\switch` (đáng đọc: `app_controldata`, `graphics/sdl2`).

## Đã làm
### Lượt 1 (kiến trúc)
- [x] AGENTS.md, ARCHITECTURE.md, DESIGN-UI.md
- [x] Khung `include/*.h` và `source/*.cpp`, thân hàm là stub
### Task 0 (môi trường)
- [x] `git init`, `.gitignore`
- [x] Chuyển `.h` vào `include/`, `.cpp` vào `source/` (trước đó nằm ở thư mục gốc)
- [x] Makefile theo mẫu switch của devkitPro: TARGET = wheel, link SDL2 + SDL2_image + SDL2_ttf qua pkg-config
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
      app vẫn chạy, chỉ không có tiếng. AGENTS.md, ARCHITECTURE.md, DESIGN-UI.md đã sửa theo.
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

### Rung theo nhịp (người dùng yêu cầu; đã viết lại ở mục 2026-12-08)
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

**Chưa có trong C++ lúc đó (không phải lỗi):** đổi 6 ảnh nền bằng `L`/`R`. Đã làm ở mục 2026-12-08 bên dưới, chỉ giữ
1 texture nền (bỏ ý tưởng crossfade 2 texture để tiết kiệm VRAM ở applet mode).

### Dọn code và tài liệu (sau task 6)
- [x] **Module mới `draw.h/.cpp`** (hàm nội bộ, không đổi interface công khai nào). Trước đó `corner_dx`,
      `fill_rounded_rect`, `draw_rounded_rect`, `utf8_pop_back`, đo chữ và cắt "..." bị chép y hệt ở cả
      `ui.cpp` và `wheel.cpp` (~200 dòng). Nay cả hai dùng chung. ARCHITECTURE.md đã thêm dòng `draw`.
- [x] Xóa code chết: `App::draw_text`, `App::draw_footer` (không ai gọi), hằng `kDim` trong `wheel.cpp`,
      `#include <cinttypes>` thừa trong `ui.cpp`. Biên dịch thêm `-Wunused -Wunused-const-variable=2
      -Wunused-function -Wshadow -Wformat=2`: chỉ còn cảnh báo `Screen::Result` trùng tên kiểu `Result`
      của libnx. Vô hại vì là `enum class`, giữ nguyên.
- [x] Bảo mật: không có mật khẩu/token/khóa trong file hay lịch sử Git. Mọi chuỗi in log dùng `printf` với
      chuỗi định dạng cố định. Dữ liệu từ thẻ SD đều có giới hạn trước khi đọc: `folders.json` ≤ 1 MB, cache
      `.bin` kiểm tra magic, version và độ dài tên/tác giả/icon. Tên folder chỉ là khóa JSON (có escape),
      không bao giờ dùng làm đường dẫn file. Preview HTML escape mọi chuỗi trước khi chèn vào `innerHTML`.
- [x] Tài liệu: xóa `AGENT-PROMPTS.md` (prompt task 0–6 đã làm xong, còn hướng dẫn Docker đã bỏ; xem lại
      bằng `git show 5f101e3:AGENT-PROMPTS.md`). Bỏ 4 mục "Cách test task 1–4" trùng với TESTING.md
      và mục câu hỏi đã chốt. ARCHITECTURE.md mục 4 và DESIGN-UI.md đã sửa cho khớp code.

### Sửa lỗi sau khi chạy trên Switch OLED thật (2026-12-08)
**1. Rung (`rumble.h/.cpp` viết lại):**
- [x] Lỗi cũ: chọn đúng MỘT tay cầm từ `PadState` (`padIsHandheld` / `padGetStyleSet`). Kiểu không khớp (ví dụ Joy-Con
      đơn, hoặc tổ hợp style lạ) thì rơi về `kNone` và không rung gì. Nhịp 28 ms, biên độ 0.25–0.45 quá ngắn và nhẹ,
      khó cảm nhận trên HD Rumble.
- [x] Đã đọc lại `switch/services/hid.h` và `examples/switch/hid/vibration`: `hidInitializeVibrationDevices` nhận 1 hoặc
      2 handle; chỉ FullKey, Handheld, JoyDual (và kiểu hệ thống) có 2 handle, JoyLeft/JoyRight có 1.
- [x] Nay khởi tạo 5 thiết bị: Handheld (2 handle), No1 JoyDual (2), No1 FullKey (2), No1 JoyLeft (1), No1 JoyRight (1).
      Mỗi nhịp hỏi `hidGetNpadStyleSet(Handheld)` và `hidGetNpadStyleSet(No1)`, rồi rung **mọi** tay cầm đang cắm.
      Tay cầm vừa rút thì gửi lệnh dừng. Không còn trạng thái "không có tay cầm" khi vẫn có tay cầm cắm.
- [x] Nhịp tách 40 ms (dải nhanh) → 50 ms (dải chậm), 160/320 Hz. Giữa 2 nhịp luôn nghỉ ≥ 30 ms
      (tối đa ~14 nhịp/giây), nên lúc nhanh nhất không thành tiếng ù liên tục.
- [x] **Độ mạnh do người dùng chốt (2026-12-08, sau bản đầu):** đầu vòng rung mạnh, càng chậm càng nhẹ, trúng thì rung thêm
      một nhịp mạnh. Biên độ = `0.30 + 0.55 * cbrt(speed)`; `cbrt(speed) = 1 - t` nên độ mạnh giảm đều theo thời gian
      (`speed = (1-t)^3` tụt quá nhanh nếu dùng thẳng). Nhịp trúng 220 ms, biên độ 0.95/0.80 ở 150/300 Hz, luôn cách nhịp
      tách cuối ≥ 70 ms lặng (hẹn giờ, phát trong `rumble_update`; `rumble_stop`/HOME hủy nhịp đang chờ).
      Mô phỏng trên PC một vòng 7 giây: giây 0 có 12 nhịp mạnh 0.85 → giây 3 7 nhịp 0.6 → nhịp tách cuối ~0.44 ở giây 5,
      nhịp trúng 0.95 ở giây 7.
- [x] Luôn dừng rung: khi thoát (`rumble_exit`), trước khi mở game (`rumble_stop`), và khi bấm HOME / mất focus
      (hook `AppletHookType_OnFocusState` qua `appletHook`, kiểm tra `appletGetFocusState() != InFocus`).
- [x] **Đổi interface (ghi lý do theo AGENTS.md):** thêm `void rumble_stop()`. Trước đây màn Result gọi `rumble_exit()`
      trước khi mở game. Nay `rumble_exit` còn gỡ hook focus, nên dùng nó ở đó sẽ làm mất hook khi mở game thất bại.
      `rumble_stop` chỉ dừng rung: mở game lỗi → B → quay lại vẫn rung bình thường. ARCHITECTURE.md đã thêm mục rumble.
- [x] `hidIsVibrationPermitted` chỉ dùng để ghi log khi người dùng tắt rung trong System Settings.

**2. Ảnh nền (module mới `backdrop.h/.cpp`, sửa `ui.cpp`, `wheel.cpp`):**
- [x] 6 nền theo thứ tự: All-Stars Ngày (mặc định), Indie Đêm Cực Quang, Kirby × Pikachu Đêm, Mario World,
      Pokémon × Yoshi Xuân, Animal Crossing × Kirby. Nạp bằng `IMG_LoadTexture` sau `romfsInit` + `IMG_Init`.
- [x] **Chỉ 1 texture nền**: hủy texture cũ trước khi nạp cái mới, hủy trong `App::shutdown()` trước
      `SDL_DestroyRenderer`. Nạp lỗi thì vẽ màu đặc `{10, 15, 26}`. Đổi nền có hiệu ứng tối rồi sáng lại trong
      220 ms (phủ màu, không cần texture thứ 2).
- [x] `L`/`R` đổi nền ở FolderSelect và ở Wheel khi không quay (`L`/`R` ở Assign vẫn là lật trang). Bản đầu dùng thêm
      `ZL`/`ZR`; đã bỏ ở mục "Thêm / sửa / xóa folder" để dành `ZR` cho đổi tên. Chỉ số nền lưu ở `sdmc:/switch/wheel/theme.txt`: ghi `.tmp`, xóa file cũ, `rename`; lỗi thì bỏ qua.
      File thiếu, hỏng hoặc ngoài khoảng 0–5 thì dùng nền 0.
- [x] Header có pill tên nền ở góc phải, pill trạng thái nằm bên trái nó; tiêu đề tự cắt "..." theo chỗ còn lại.
      Footer FolderSelect và Wheel có gợi ý `L/R Đổi nền`. Nút gợi ý tự rộng theo chữ.
- [x] Vignette dọc nhẹ (texture 1×720): tối ở 150 px trên và 170 px dưới, giữa trong suốt, nên không che nhân vật hai bên.
- [x] Mặt kính tối trong mờ: thanh header/footer alpha 205, panel 212, hàng 200, hàng đang chọn 225, chip 205.
      Danh sách FolderSelect đặt giữa, rộng 640 px, trên một tấm kính vừa khít số hàng. Màn Result làm tối nền
      alpha 196 (trước là 212).
- [x] Dải thẻ: băng kính rộng 980 px (alpha tối đa 205), hai đầu tan dần (22% mỗi đầu, vẽ bằng cột 6 px).
      Bỏ khối màu đặc `kBg` phủ mép và lớp phủ tối trên thẻ. Thay bằng alpha từng thẻ
      `1 - smoothstep(0.55, 1, dx/470)`; icon/chữ dùng `SDL_SetTextureAlphaMod`/`ColorMod` rồi trả lại 255
      (icon dùng chung với Assign/Result).
- [x] Vạch giữa chớp sáng 120 ms mỗi khi một thẻ qua vạch (quầng rộng hơn, lõi trắng).
- [x] Hạt ambient 60 fps bằng `SDL_RenderFillRect` (qua `fill_rounded_rect`): đốm nắng 24 hạt (nền ngày), đom đóm
      26 hạt (nền đêm), cánh hoa 28 hạt (Pokémon × Yoshi Xuân).
- [x] Không đổi logic `games.cpp`, `folders.cpp`, `launcher.cpp`, `sound.cpp`.

**Build:** `build.ps1 clean` rồi `build.ps1`: 0 lỗi, 0 cảnh báo. `wheel.nro` 10 419 569 byte; đã đọc phần ASET:
icon trùng byte với `wheel.jpg`; romfs chứa đủ 6 JPEG nền (trùng byte với file trong `romfs/backgrounds/`) và 2 font.

### Thêm / sửa / xóa folder, nhóm của màn HOME (người dùng yêu cầu, 2026-12-08)
- [x] Cùng một bộ phím ở FolderSelect và cột folder của Assign:
  - Tạo: `A` trên hàng **"+ Tạo folder mới"** (FolderSelect có thêm hàng này ở cuối danh sách, như Assign).
  - Đổi tên: `ZR`. Bàn phím ảo hiện sẵn tên cũ (`swkbdConfigSetInitialText`, đã đọc `switch/applets/swkbd.h`).
  - Xóa: `-` bấm 2 lần.
- [x] Code dùng chung trong `ui.cpp`: `create_folder`, `rename_folder`, `delete_folder`. Hàm `ask_folder_name` nhận thêm
      tên ban đầu và chữ nút OK. Đây là hàm private của `App`, không có trong ARCHITECTURE.md.
  - Đổi tên dùng `std::map::extract`: giữ nguyên danh sách title ID, kể cả game đã gỡ.
  - Không cho tạo/đổi tên trùng, rỗng hoặc trùng "Chưa phân loại".
  - Folder ảo "Chưa phân loại" không đổi tên, không xóa được.
  - Không đổi `folders.cpp` (thao tác trực tiếp trên `FolderStore`, như phần tạo/xóa có sẵn).
- [x] Sửa lỗi nhỏ: trước đây báo "Đã xóa / Đã tạo folder" được gán SAU `save_store()`, nên che mất thông báo
      "Không ghi được folders.json". Nay gán trước.
- [x] Xóa xong con trỏ ở hàng kế bên thay vì nhảy lên đầu. Wheel đổi nền bằng `L`/`R` (bỏ `ZL`/`ZR`) để mọi màn cùng phím.
- [x] **Bước 1 (người dùng yêu cầu đọc từ Nhóm, gửi ảnh có 3 nhóm "2 Player", "Farm", "Cot Truyen"):** module mới
      `home_groups.h/.cpp` (**thêm interface**: `home_groups_dump`; lý do: định dạng chưa công bố, phải lấy file thật để
      giải mã). Hàng mới **"Đọc Nhóm từ màn HOME"** ở cuối FolderSelect.
  - Tìm save qua `fsOpenSaveDataInfoReader(System)` để biết uid.
  - Mở bằng `fsOpenReadOnlySaveDataFileSystem` (chỉ đọc). Nếu lỗi thì thử `fsOpen_SystemSaveData`, vẫn chỉ đọc file,
    không ghi, không commit.
  - Chép mọi file ra `sdmc:/switch/wheel/home_groups/`, kèm `log.txt` (mã lỗi từng bước) và `games.txt` (title ID + tên).
  - TODO(verify): qlaunch luôn giữ save này, chưa biết có mở được không, ở title takeover lẫn applet mode.
- [ ] **Bước 2: nhập Nhóm thành folder (một chiều):** chờ file `savedata.dat` thật từ máy người dùng để giải mã.
- [ ] **Bước 3: ghi ngược vào Nhóm HOME (2 chiều):** chưa hứa. Chỉ xem xét khi định dạng đã kiểm chứng, có sao lưu tự
      động và người dùng đồng ý rủi ro. `fs.h` cảnh báo: *"You can brick when writing to SystemSaveData"*.
- Đã kiểm tra trước khi làm:
  - libnx 4.12.0 không có hàm nào cho nhóm (grep `ns.h` và toàn bộ `include/`: không có).
  - Switchbrew (trang 14.0.0, NS services, SystemSaveData): nhóm có từ 14.0.0 (tối đa 100 nhóm, 200 game/nhóm).
    Không có lệnh IPC nào cho nhóm. qlaunch có system save `0x8000000000001011` mount tên `group:/`, chứa `savedata.dat`.
    Switchbrew không ghi save này là của nhóm (chỉ đoán theo tên mount) và **không công bố định dạng file**.
  - Hệ quả:
    - Đọc nhóm: phải mở system save của qlaunch (`fsOpen_SystemSaveData` có trong `fs.h`) rồi tự giải mã định dạng chưa
      ai công bố. Cần một file thật từ máy người dùng để phân tích. TODO(verify): qlaunch luôn chạy, nên có mở được save
      đang bị qlaunch giữ không.
    - Ghi ngược vào nhóm HOME (đồng bộ 2 chiều): **không làm.** Ghi sai định dạng có thể làm hỏng dữ liệu màn HOME.
      qlaunch giữ nhóm trong RAM nên có thể ghi đè thay đổi của app, hoặc chỉ thấy sau khi khởi động lại.

## Lệch giữa tài liệu và code (đã biết)
- **Nhập liệu dùng `pad` của libnx (`padUpdate` / `padGetButtonsDown`), không dùng SDL joystick.**
  Lý do: hằng số nút có trong header libnx (`HidNpadButton_*`), còn số nút SDL trên Switch chỉ có
  trong ví dụ, không có định nghĩa chính thức. Vì vậy `SDL_Init` chỉ bật `SDL_INIT_VIDEO`.
  ARCHITECTURE.md mục 4 đã sửa theo.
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

## Việc cần làm
- [x] Task 5: giao diện, font romfs có dấu tiếng Việt, README.md, TESTING.md
- [x] Task 6: review cuối (chi tiết ở 2 mục Task 6 phía trên)
- [x] Port giao diện mới từ `docs/ui-preview.html` sang C++ (ảnh nền, kính trong mờ, hạt, chớp vạch): 2026-12-08
- [x] Chạy thử trên Switch OLED thật (người dùng báo 2 lỗi: rung, ảnh nền; đã sửa 2026-12-08)
- [ ] Test lại trên máy thật theo TESTING.md, nhất là mục 9 (rung) và 10 (ảnh nền)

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
| Rung | `hidInitializeVibrationDevices` / `hidSendVibrationValues` / `hidGetNpadStyleSet` | **TODO(verify)** | Cảm giác nhịp 40–50 ms / trúng 220 ms trên Switch OLED cầm tay, Joy-Con đôi rời, Pro Controller, Joy-Con đơn; rung cả cầm tay lẫn No1 khi cùng cắm có khó chịu không |
| Dừng rung khi HOME | `appletHook` + `AppletHookType_OnFocusState` + `appletGetFocusState` | **TODO(verify)** | Hook chạy trong `appletMainLoop`. Cần thử bấm HOME đúng lúc đang rung (giữa vòng quay và lúc trúng) |
| Ảnh nền | `IMG_LoadTexture` (SDL_image 2.0.4) từ `romfs:/backgrounds/*.jpg` | **TODO(verify)** | Thời gian giải mã 1 JPEG 1280x720 khi bấm L/R (có thể khựng 1 khung); thêm ~3,7 MB VRAM cho 1 texture nền ở applet mode |
| VRAM ở applet mode | icon 64 KB/game (chỉ folder đang quay), tên thẻ ≤110 texture, `text_cache_` ≤320 | **TODO(verify)** | Đo bộ nhớ thật khi mở folder 200+ game ở applet mode (Album). Code đã giới hạn ở task 6, nhưng chưa đo trên máy |
| Tốc độ giải mã icon | `IMG_Load_RW` + `SDL_SoftStretchLinear` | **TODO(verify)** | Mỗi icon mất bao nhiêu ms trên máy; khi quay đã giới hạn 1+1 icon/khung |
| Bàn phím ảo | `swkbdCreate` / `swkbdShow` / `swkbdConfigSetInitialText` | **TODO(verify)** | Library applet: có thể không mở được khi app chạy ở applet mode (album). Lỗi thì chỉ không tạo/đổi tên được folder (header báo). Tên cũ dài hơn 32 ký tự (sửa tay trong JSON) hiện thế nào khi đổi tên |
| Nhóm màn HOME | `fsOpenSaveDataInfoReader`, `fsOpenReadOnlySaveDataFileSystem`, `fsOpen_SystemSaveData` (save qlaunch `0x8000000000001011`) | **TODO(verify)** | Bước 1 (chép chỉ đọc ra SD) đã làm. Chưa biết mở được khi qlaunch đang giữ không; định dạng chưa công bố. Nhập/ghi chưa làm |
| Mở game | `appletRequestLaunchApplication` | Header OK, giống Sphaira | **TODO(verify)**: (a) app có bị hệ thống đóng ngay sau khi gửi lệnh ở cả 2 chế độ không; (b) applet mode khi đang có game khác tạm dừng: lỗi, hỏi đóng game, hay mở luôn; (c) title takeover khi game trúng chính là game đang bị chiếm |
| Kiểm tra game tạm dừng | `pmdmntInitialize` / `pmdmntGetApplicationProcessId` | Header OK, giống Sphaira | Dùng để tắt âm thanh ở applet mode |
| Số ngẫu nhiên | `randomGet64` | Header OK, đã dùng | `switch/kernel/random.h` |
| Âm thanh | SDL2 audio (`SDL_OpenAudioDevice`, `SDL_QueueAudio`) | **TODO(verify)** | Độ trễ tiếng tách so với hình, âm lượng trên loa máy/TV. Có cần `SDL_HINT_AUDIO_*` riêng cho Switch không |
| Vẽ bo góc & tam giác | Scanline `SDL_RenderFillRect` (bỏ `SDL_RenderGeometry`) | Đã giải quyết | Đổi sang vẽ bằng `SDL_RenderFillRect`, không còn phụ thuộc `SDL_RenderGeometry` trên driver Switch |
