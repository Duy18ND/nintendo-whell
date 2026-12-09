# Switch Game Wheel

Ứng dụng homebrew (`.nro`) cho **Nintendo Switch (Atmosphere)** giúp bạn chia game vào từng folder và **quay ngẫu nhiên kiểu Case Opening** (có tiếng tách + rung Joy-Con), quay trúng bấm **A** là vào chơi luôn.

---

## 1. Tải về (Download)

- **File chạy sẵn (trên máy này):** [`wheel.nro`](wheel.nro) (~10,4 MB)
- **Kho mã nguồn & bản phát hành:** [GitHub — Duy18ND/nitendo-whell](https://github.com/Duy18ND/nitendo-whell) · [Trang Releases](https://github.com/Duy18ND/nitendo-whell/releases)

> **Lưu ý:** Mặc định file `wheel.nro` nằm trong `.gitignore` (chỉ dùng cá nhân). Nếu muốn tải trực tiếp trên GitHub hoặc chia sẻ cho máy khác, hãy đính kèm `wheel.nro` vào mục **Releases**, hoặc tự build lại từ mã nguồn:
> ```powershell
> powershell -ExecutionPolicy Bypass -File build.ps1
> ```

---

## 2. Cài lên Switch (3 bước)

1. Kết nối thẻ SD của Switch với PC (qua **DBI MTP**, **Hekate UMS**, **FTP** hoặc đầu đọc thẻ).
2. Tạo thư mục và chép file `wheel.nro` vào đúng đường dẫn:
   ```text
   sdmc:/switch/wheel/wheel.nro
   ```
3. Trên Switch, **giữ nút `R` rồi bấm mở một game bất kỳ** để vào **hbmenu (Title Takeover)** → chọn **Game Wheel**.

> **Mẹo:** Nên mở bằng cách **giữ `R` vào game** thay vì mở qua Album (Applet Mode) để app có đủ RAM, mở được bàn phím ảo tạo folder và khởi chạy game ổn định nhất.
>
> *(Nếu test nhanh qua Wi-Fi từ PC: mở hbmenu, bấm `Y`, rồi chạy `C:\devkitPro\tools\bin\nxlink.exe -s wheel.nro`.)*

---

## 3. Cách sử dụng qua 4 màn hình

### Bước 1 — Chọn folder & đổi ảnh nền

![Màn hình chọn folder](docs/screenshots/01-folder-select.png)

- `↑` / `↓` di chuyển chọn folder, bấm **`A`** để vào quay.
- Chọn dòng cuối **+ Tạo folder mới** rồi bấm **`A`** để mở bàn phím ảo tạo folder mới.
- Bấm **`L` / `R`** để đổi giữa **6 ảnh nền** (tự động lưu lại cho lần sau).
- Bấm **`Y`** để sang màn hình gán game vào folder.
- Bấm **`ZR`** để đổi tên folder, bấm **`-` hai lần** để xóa folder *(game bên trong không bị mất, sẽ chuyển về **Chưa phân loại**)*.

---

### Bước 2 — Quay ngẫu nhiên

![Màn hình quay Case Opening](docs/screenshots/02-wheel.png)

- Bấm **`A`** để bắt đầu quay (dải thẻ chạy chậm dần 6–8 giây kèm tiếng tách và rung Joy-Con).
- Có thể bấm **`L` / `R`** đổi ảnh nền khi chưa quay, hoặc **`B`** để quay lại chọn folder khác.

---

### Bước 3 — Xem kết quả & mở game

![Màn hình kết quả trúng game](docs/screenshots/03-result.png)

- Bấm **`A`** để **mở thẳng game vừa trúng**.
- Bấm **`B`** nếu muốn quay lại vòng quay để quay lượt khác.

---

### Bước 4 — Gán game vào folder

![Màn hình gán game vào folder](docs/screenshots/04-assign.png)

- Cột trái (**Game**): dùng `↑` / `↓` để chọn game (`L` / `R` lật nhanh 8 dòng), bấm **`A`** hoặc **`→`** để sang cột phải.
- Cột phải (**Folder đích**): chọn folder muốn gán rồi bấm **`A`** (tự lưu ngay và nhảy sang game tiếp theo).
- Ngay tại cột phải bạn cũng có thể tạo folder mới (**+ Tạo folder mới**), đổi tên (`ZR`) hoặc xóa (`-` bấm 2 lần).
- Bấm **`B`** để quay lại màn chọn folder.

---

## 4. Tóm tắt phím tắt nhanh

| Phím | Tác dụng |
|---|---|
| `↑` `↓` `←` `→` | Di chuyển chọn game / folder |
| `A` | Xác nhận · Quay · Mở game trúng |
| `B` | Quay lại màn trước |
| `Y` | Mở màn hình gán game vào folder (từ màn chọn folder) |
| `L` / `R` | Đổi ảnh nền (màn Folder / Quay) · Lật nhanh 8 dòng (màn Gán game) |
| `ZR` | Đổi tên folder đang chọn |
| `-` (bấm 2 lần) | Xóa folder đang chọn |
| `X` | Quét lại danh sách game (dùng khi mới cài game hoặc vừa cắm thẻ game) |
| `+` | Thoát ứng dụng |

---

## 5. Dữ liệu lưu trên thẻ SD

| Đường dẫn | Công dụng |
|---|---|
| `sdmc:/switch/wheel/wheel.nro` | File ứng dụng |
| `sdmc:/switch/wheel/folders.json` | Danh sách folder & game đã phân loại (có thể mở sửa bằng Notepad) |
| `sdmc:/switch/wheel/cache/` | Bộ nhớ đệm icon giúp mở app các lần sau nhanh hơn |
| `sdmc:/switch/wheel/theme.txt` | Ghi nhớ ảnh nền bạn đang chọn (0–5) |

> *(Ảnh chụp trong hướng dẫn này được chụp từ bản xem trước [`docs/ui-preview.html`](docs/ui-preview.html) với icon mẫu; trên Switch thật sẽ hiện đúng icon và tên game đã cài trên máy của bạn.)*
