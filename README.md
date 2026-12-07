# Switch Game Wheel

Homebrew launcher (`.nro`) cho Nintendo Switch chạy Atmosphere. Ứng dụng đọc danh sách game đang cài trên máy (kể cả game thẻ đang cắm), cho phép tự phân chia folder bằng JSON, quay ngẫu nhiên kiểu **case opening** với dải thẻ ngang (icon + tên game, tiếng tách tổng hợp và rung Joy-Con theo nhịp), rồi mở trực tiếp game trúng.

---

## Tính năng chính

- **Tự động quét game đang cài**: đọc icon và tên game từ hệ thống (`ns` + kiểm tra game thẻ qua `ncm`/`fs`), bỏ qua game đã archive, lưu cache icon trên thẻ SD để lần mở sau nhanh hơn.
- **Quản lý folder bằng JSON**: tự tạo/xóa folder, gán game vào folder, nhóm ảo **"Chưa phân loại"** cho game mới cài. Game đã xóa bị ẩn khỏi danh sách nhưng vẫn giữ title ID trong JSON để khi cài lại sẽ tự về đúng folder cũ.
- **Quay case opening mượt mà**: dải thẻ ngang chạy chậm dần 6–8 giây (easing-out), chọn kết quả trước bằng `randomGet64`, vạch chỉ giữa màu Cyan, viền thẻ theo màu folder, tự tổng hợp tiếng "tách" / tiếng trúng bằng code (`sound.cpp`) và rung HD Rumble (`rumble.cpp`). Không sử dụng asset hay âm thanh của Valve/CS2 hoặc bên thứ ba.
- **Mở game trực tiếp**: gửi lệnh mở game qua `appletRequestLaunchApplication`, kiểm tra lại khả năng chơi trước khi mở và hiển thị thông báo lỗi tiếng Việt rõ ràng nếu thất bại.
- **Hỗ trợ đầy đủ tiếng Việt có dấu**: nhúng sẵn bộ font **Be Vietnam Pro** (Regular + Bold, giấy phép **SIL Open Font License 1.1**) trong `romfs/fonts/`.

---

## Đường dẫn dữ liệu trên thẻ SD

| Đường dẫn | Mục đích |
|---|---|
| `sdmc:/switch/wheel/wheel.nro` | File ứng dụng homebrew |
| `sdmc:/switch/wheel/folders.json` | Danh sách folder và title ID của game |
| `sdmc:/switch/wheel/folders.json.bak` | Bản sao lưu tự động nếu `folders.json` bị hỏng và app ghi lại |
| `sdmc:/switch/wheel/cache/` | Thư mục cache tên và icon JPEG theo `<title_id>.bin` |

Định dạng `folders.json` (title ID là chuỗi hex 16 ký tự):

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

Kết quả là file `wheel.nro` ở thư mục gốc của project (đã tự động đóng gói thư mục `romfs/` chứa font tiếng Việt).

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
| | `A` | Vào màn hình quay của folder đang chọn |
| | `Y` | Mở màn hình gán game vào folder (`Assign`) |
| | `-` (bấm 2 lần) | Xóa folder đang chọn (game bên trong về *"Chưa phân loại"*) |
| **Wheel** | `A` | Bắt đầu quay (khóa nút trong lúc đang quay, trừ `+`) |
| | `B` | Quay lại `FolderSelect` |
| **Result** | `A` | Mở game trúng |
| | `B` | Quay lại `Wheel` để quay tiếp |
| **Assign** | `↑` / `↓` | Chọn game (cột trái) hoặc folder (cột phải) |
| | `←` / `→` | Chuyển tiêu điểm giữa cột game và cột folder |
| | `L` / `R` | Lật nhanh 8 dòng |
| | `A` | Chuyển sang cột folder (nếu ở cột trái) hoặc gán game / tạo folder mới (nếu ở cột phải) |
| | `B` | Quay lại `FolderSelect` |

---

## Xem trước giao diện trên PC

Mở file [`docs/ui-preview.html`](docs/ui-preview.html) bằng trình duyệt bất kỳ để xem và thao tác thử cả 4 màn hình ở độ phân giải logic `1280x720` (hỗ trợ phím `↑↓←→`, `A`/`Enter`, `B`/`Esc`, `Y`, `X`, `-`).

---

## Giấy phép & Ghi công

- Font chữ: **Be Vietnam Pro** (`romfs/fonts/BeVietnamPro-Regular.ttf`, `romfs/fonts/BeVietnamPro-Bold.ttf`), phân phối theo giấy phép **SIL Open Font License 1.1** (xem toàn văn tại [`romfs/fonts/OFL.txt`](romfs/fonts/OFL.txt)).
- Khung thẻ, giao diện và âm thanh tách/trúng đều được tự vẽ và tự tổng hợp bằng mã nguồn, không sử dụng bất kỳ tài nguyên nào của bên thứ ba.
