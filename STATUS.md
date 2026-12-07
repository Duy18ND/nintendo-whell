# STATUS

Cập nhật lần cuối: task 0 (môi trường). Chưa có tính năng nào được triển khai.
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

## Đã làm
### Lượt 1 (kiến trúc)
- [x] AGENTS.md, ARCHITECTURE.md, DESIGN-UI.md
- [x] Khung `include/*.h` và `source/*.cpp`, thân hàm là stub
### Task 0 (môi trường)
- [x] `git init`, `.gitignore`
- [x] Chuyển `.h` vào `include/`, `.cpp` vào `source/` (trước đó nằm ở thư mục gốc)
- [x] Makefile theo mẫu switch của devkitPro: TARGET = wheel, link SDL2 + SDL2_image + SDL2_ttf qua pkg-config
- [x] AGENT-PROMPTS.md chia lại thành task 0-6, kèm model + effort đề xuất

## Lệch giữa tài liệu và code (đã biết)
- `kUnassigned` trong `include/folders.h` là `"Chua phan loai"` (không dấu), ARCHITECTURE.md ghi
  `"Chưa phân loại"`. Lý do có thể là để khóa JSON ổn định khi font thiếu glyph. Task 3 phải chốt
  một bản và sửa cho khớp.

## Việc cần làm theo giai đoạn
### Giai đoạn 1: khung và danh sách game (Sonnet)
- [ ] Thiết lập Makefile từ ví dụ `graphics/sdl2`, đổi TARGET = wheel, APP_TITLE
- [ ] games.cpp: quét game, lấy tên + icon, lọc game archived
- [ ] Màn hình lưới icon + tên (tạm thời, để kiểm tra dữ liệu)
### Giai đoạn 2: dải thẻ case-opening (Sonnet)
- [ ] wheel.cpp theo thiết kế ở ARCHITECTURE.md mục 3
### Giai đoạn 3: folder (Sonnet)
- [ ] folders.cpp + JSON, màn hình FolderSelect và Assign
- [ ] Làm mới danh sách (khi mở, khi vào màn hình quay, nút X)
- [ ] Cache icon trên SD
### Giai đoạn 4: mở game (Opus)
- [ ] launcher.cpp
### Giai đoạn 5: UI (Gemini) và review cuối (Opus)

## Rủi ro / chưa xác minh (đọc kỹ trước khi code)
Lượt 1 không đọc được header libnx thật (công cụ lỗi tạm thời), nên các tên dưới đây là
từ trí nhớ. **Agent phải xác minh từng cái trong header trước khi dùng.**

| Mục | Tên hàm dự kiến | Mức chắc chắn | Ghi chú |
|---|---|---|---|
| Khởi tạo ns | `nsInitialize` / `nsExit` | Cao | Header `switch/services/ns.h` |
| Liệt kê bản ghi game | `nsListApplicationRecord` | Cao | Xác minh chữ ký và kiểu `NsApplicationRecord` |
| Lấy tên + icon | `nsGetApplicationControlData` | Cao | Xác minh `NsApplicationControlSource` và kích thước icon trong `NsApplicationControlData` |
| Lấy tên từ NACP | `nacpGetLanguageEntry` | Trung bình | Xác minh trong `switch/nacp.h` |
| Lọc game archived / không đủ nội dung | Chưa biết hàm | **Thấp** | Tìm trong `ns.h` hàm kiểm tra nội dung đã cài (ví dụ nhóm hàm "IsAnyApplicationEntityInstalled", "GetApplicationView" hoặc tương đương) |
| Mở game | Chưa biết hàm | **Thấp** | Đọc mã nguồn Sphaira và nx-hbmenu (GitHub) xem họ launch từ .nro thế nào; có thể phụ thuộc applet mode vs title takeover |
| Số ngẫu nhiên | `randomGet64` | Cao | `switch/runtime/...` hoặc `switch/services/...`, xác minh header |
| JSON | thư viện | Chưa rõ | Kiểm tra `dkp-pacman -Ss json` xem có `switch-cjson` hay `switch-nlohmann-json`; không có thì tự viết parser tối giản vì cấu trúc dữ liệu đơn giản |

## Câu hỏi mở cho người dùng
- Khi game mở thất bại, app nên thoát hay quay lại màn hình quay? (mặc định: quay lại và hiện thông báo)
