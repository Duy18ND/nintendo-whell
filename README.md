# Switch Game Wheel

Homebrew launcher (`.nro`) cho Nintendo Switch chạy Atmosphere. Ứng dụng đọc danh sách game đang cài trên máy (kể cả game thẻ đang cắm), cho phép tự phân chia folder bằng JSON, quay ngẫu nhiên kiểu **case opening** với dải thẻ ngang (icon + tên game, tiếng tách tổng hợp và rung Joy-Con theo nhịp), rồi mở trực tiếp game trúng.

---

## Tính năng chính

- **Tự động quét game đang cài**: đọc icon và tên game từ hệ thống (`ns` + kiểm tra game thẻ qua `ncm`/`fs`), bỏ qua game đã archive, lưu cache icon trên thẻ SD để lần mở sau nhanh hơn.
- **Quản lý folder bằng JSON**: tự tạo/xóa folder, gán game vào folder, nhóm ảo **"Chưa phân loại"** cho game mới cài. Game đã xóa bị ẩn khỏi danh sách nhưng vẫn giữ title ID trong JSON để khi cài lại sẽ tự về đúng folder cũ.
- **Quay case opening mượt mà**: dải thẻ ngang chạy chậm dần 6–8 giây (easing-out), chọn kết quả trước bằng `randomGet64`, vạch chỉ giữa màu Cyan, viền thẻ theo màu folder, tự tổng hợp tiếng "tách" / tiếng trúng bằng code (`sound.cpp`) và rung HD Rumble (`rumble.cpp`). Không sử dụng asset hay âm thanh của Valve/CS2 hoặc bên thứ ba.
- **Mở game trực tiếp**: gửi lệnh mở game qua `appletRequestLaunchApplication`, kiểm tra lại khả năng chơi trước khi mở và hiển thị thông báo lỗi tiếng Việt rõ ràng nếu thất bại.
- **6 ảnh nền đổi bằng `L`/`R`**: nền ảnh trong romfs, thanh và panel kính tối trong mờ, hạt chuyển động theo cảnh (đốm nắng, đom đóm, cánh hoa), vạch giữa chớp sáng khi thẻ qua. Nền đã chọn được nhớ ở `theme.txt`.
- **Hỗ trợ đầy đủ tiếng Việt có dấu**: nhúng sẵn bộ font **Be Vietnam Pro** (Regular + Bold, giấy phép **SIL Open Font License 1.1**) trong `romfs/fonts/`.

---

## Đường dẫn dữ liệu trên thẻ SD

| Đường dẫn | Mục đích |
|---|---|
| `sdmc:/switch/wheel/wheel.nro` | File ứng dụng homebrew |
| `sdmc:/switch/wheel/folders.json` | Danh sách folder và title ID của game |
| `sdmc:/switch/wheel/folders.json.bak` | Bản sao lưu tự động nếu `folders.json` bị hỏng và app ghi lại |
| `sdmc:/switch/wheel/cache/` | Thư mục cache tên và icon JPEG theo `<title_id>.bin` |
| `sdmc:/switch/wheel/theme.txt` | Số thứ tự ảnh nền đang chọn (0–5). Thiếu hoặc hỏng thì dùng nền mặc định |
| `sdmc:/switch/wheel/home_groups/` | Chỉ tạo khi chọn **"Đọc Nhóm từ màn HOME"**: bản sao dữ liệu Nhóm của màn HOME, `log.txt`, `games.txt` |

Định dạng `folders.json` (title ID là chuỗi hex 16 ký tự). Có thể sửa tay bằng Notepad: file có BOM UTF-8 và
xuống dòng CRLF vẫn đọc được. File sai cú pháp không bị ghi đè âm thầm: app dùng danh sách trống, và ở lần lưu đầu
tiên đổi tên file cũ thành `folders.json.bak`.

```json
{
  "RPG": ["0100F2C0115B6000", "01007EF00011E000"],
  "Co-op": ["01006A800016E000"]
}
```

---

## Cách build từ mã nguồn

### Yêu cầu toolchain
Cài **devkitPro** với các gói Nintendo Switch:
- `switch-dev` (libnx + devkitA64)
- `switch-sdl2`
- `switch-sdl2_image`
- `switch-sdl2_ttf`
- `make`, `pkgconf`, `devkit-env`

### Build trên Windows (MSYS2 devkitPro tại `C:\devkitPro`)
Chạy trực tiếp bằng PowerShell tại thư mục gốc của project:

```powershell
powershell -ExecutionPolicy Bypass -File build.ps1
```

Xóa file build cũ và build lại sạch:

```powershell
powershell -ExecutionPolicy Bypass -File build.ps1 clean
powershell -ExecutionPolicy Bypass -File build.ps1
```

### Build trên Linux / macOS
Đảm bảo biến môi trường `DEVKITPRO` đã trỏ tới `/opt/devkitpro`, sau đó chạy:

```bash
make clean
make
```

Kết quả là file `wheel.nro` (~10,4 MB) ở thư mục gốc của project. File này đã tự đóng gói icon `wheel.jpg`
và thư mục `romfs/` (font tiếng Việt + 6 ảnh nền, ~1,2 MB). Phần lớn dung lượng là thư viện SDL2 được đóng gói kèm.
Ảnh PNG gốc trong `assets/bg_raw/` không được đóng gói và không có trên Git.

---

## Cách cài đặt lên Nintendo Switch

### Cách 1: Chép trực tiếp vào thẻ SD
1. Tắt máy hoặc kết nối SD qua Hekate UMS / FTP / MTP.
2. Tạo thư mục `sdmc:/switch/wheel/` và chép `wheel.nro` vào đó.
3. Mở **hbmenu** trên Switch và chọn **Game Wheel**.

### Cách 2: Chạy nhanh qua mạng bằng `nxlink` (phục vụ test)
1. Mở **hbmenu** trên Switch, bấm `Y` để chờ kết nối `nxlink`.
2. Trên PC, chạy:
   ```powershell
   C:\devkitPro\tools\bin\nxlink.exe -s wheel.nro
   ```
   Cờ `-s` giúp in log chẩn đoán từ Switch về cửa sổ dòng lệnh trên PC.

> **Khuyến nghị**: Nên mở `hbmenu` bằng chế độ **Title Takeover** (giữ nút `R` khi mở một game bất kỳ) thay vì mở qua Album (Applet Mode) để có đầy đủ RAM, mở được bàn phím ảo tạo folder và tránh giới hạn khi mở game khác hoặc khi có game đang tạm dừng ở nền.

---

## Cách sử dụng

### Luồng màn hình
```text
[FolderSelect] --(A)--> [Wheel] --(dừng)--> [Result] --(A)--> Mở game
      | (Y)                | (B)               | (B)
      v                    v                   v
  [Assign]          [FolderSelect]          [Wheel]
```

### Phím điều khiển Joy-Con / Pro Controller

| Màn hình | Phím | Chức năng |
|---|---|---|
| **Mọi màn hình** | `+` | Thoát ứng dụng |
| **Mọi màn hình** (trừ `Result` và khi đang quay) | `X` | Quét lại danh sách game đã cài |
| **FolderSelect** | `↑` / `↓` | Di chuyển chọn folder |
| | `A` | Vào màn hình quay của folder đang chọn. Trên hàng cuối **"+ Tạo folder mới"**: mở bàn phím ảo để tạo folder |
| | `Y` | Mở màn hình gán game vào folder (`Assign`) |
| | `ZR` | Đổi tên folder đang chọn (bàn phím ảo hiện sẵn tên cũ) |
| | `A` trên **"Đọc Nhóm từ màn HOME"** | Thử nghiệm, chỉ đọc: chép dữ liệu Nhóm của màn HOME ra `home_groups/` (chưa nhập thành folder, xem bên dưới) |
| | `-` (bấm 2 lần) | Xóa folder đang chọn (game bên trong về *"Chưa phân loại"*) |
| | `L` / `R` | Đổi ảnh nền (trước / sau), tự lưu vào `theme.txt` |
| **Wheel** | `A` | Bắt đầu quay (khóa nút trong lúc đang quay, trừ `+`) |
| | `B` | Quay lại `FolderSelect` |
| | `L` / `R` | Đổi ảnh nền khi chưa quay |
| **Result** | `A` | Mở game trúng |
| | `B` | Quay lại `Wheel` để quay tiếp |
| **Assign** | `↑` / `↓` | Chọn game (cột trái) hoặc folder (cột phải) |
| | `←` / `→` | Chuyển tiêu điểm giữa cột game và cột folder |
| | `L` / `R` | Lật nhanh 8 dòng |
| | `A` | Chuyển sang cột folder (nếu ở cột trái) hoặc gán game / tạo folder mới (nếu ở cột phải) |
| | `ZR` / `-` (bấm 2 lần) | Ở cột folder: đổi tên / xóa folder đang chọn, giống màn `FolderSelect` |
| | `B` | Quay lại `FolderSelect` |

### Nhóm (Groups) của màn HOME

Màn HOME của Switch (từ firmware 14.0.0) cho tạo Nhóm game. libnx không có API cho Nhóm, và định dạng dữ liệu
(system save `0x8000000000001011` của qlaunch, file `savedata.dat`) chưa được ai công bố. Vì vậy hiện tại:

1. Ở `FolderSelect`, xuống hàng **"Đọc Nhóm từ màn HOME"** và bấm `A`. App chỉ **đọc** và chép dữ liệu ra
   `sdmc:/switch/wheel/home_groups/`. App không ghi gì vào dữ liệu hệ thống.
2. Gửi thư mục `home_groups/` cho người phát triển để giải mã định dạng, rồi mới làm phần nhập Nhóm thành folder.

Sửa Nhóm của màn HOME từ app (đồng bộ 2 chiều) chưa được hỗ trợ. Ghi sai vào save hệ thống có thể làm hỏng dữ liệu
màn HOME (header libnx cảnh báo có thể brick máy).

---

## Xem trước giao diện trên PC

[`docs/ui-preview.html`](docs/ui-preview.html) là bản mẫu giao diện (ảnh nền thật, panel kính, hạt theo cảnh,
hiệu ứng 60 fps). Từ ngày 2026-12-08, `wheel.nro` đã có các phần này: 6 ảnh nền đổi bằng `L`/`R`, mặt kính
trong mờ, hạt ambient và chớp vạch. Chi tiết nhỏ (cỡ chữ, khoảng cách) có thể lệch đôi chút so với preview.

Mở bằng một web server cục bộ, vì Chrome chặn nạp font qua `file://`:

```powershell
python -m http.server 8000
# rồi mở http://localhost:8000/docs/ui-preview.html
```

Phím: `↑↓←→`, `A` = `Enter`/`Space`, `B` = `Esc`/`Backspace`, `X`, `Y`, `L` = `Q`, `R` = `E`, `-`, `+`.
Thanh công cụ phía trên cho chọn trạng thái (FolderSelect, Wheel, Result, Assign, 0 game, Lỗi), 6 ảnh nền và tỉ lệ
hiển thị. Có thể mở thẳng một trạng thái qua URL, ví dụ `ui-preview.html#Result&bg=2`.

---

## Giấy phép & Ghi công

- Font chữ: **Be Vietnam Pro** (`romfs/fonts/BeVietnamPro-Regular.ttf`, `romfs/fonts/BeVietnamPro-Bold.ttf`), phân phối theo giấy phép **SIL Open Font License 1.1** (xem toàn văn tại [`romfs/fonts/OFL.txt`](romfs/fonts/OFL.txt)).
- Khung thẻ, giao diện và âm thanh tách/trúng đều được tự vẽ và tự tổng hợp bằng mã nguồn.
- Icon ứng dụng [`wheel.jpg`](wheel.jpg) (256x256, Makefile tự nhúng vào `.nro`) và 6 ảnh nền trong
  `romfs/backgrounds/` (JPEG 1280x720) là **ảnh minh họa có nhân vật của bên thứ ba** (Nintendo, Pokémon,
  Hollow Knight, Celeste...). Dự án chỉ dùng cá nhân, không phát hành `.nro`. Nếu muốn chia sẻ bản build,
  hãy thay các ảnh này bằng ảnh tự vẽ trước.
