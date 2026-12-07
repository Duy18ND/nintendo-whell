# TESTING: Checklist kiểm thử trên Nintendo Switch thật

Tài liệu này liệt kê đầy đủ các kịch bản cần test trực tiếp trên Nintendo Switch chạy Atmosphere. Khi chạy qua `nxlink -s wheel.nro`, hãy ghi lại log console nếu phát sinh lỗi (đặc biệt là các dòng `[games]`, `[folders]`, `[launcher]`, `[ui]`).

> **Khuyến nghị chuẩn bị trước khi test**:
> - Test cả hai chế độ khởi chạy: **Title Takeover** (giữ `R` khi mở một game -> hbmenu) và **Applet Mode** (Album -> hbmenu).
> - Kiểm tra cả màn hình cầm tay (`1280x720`) và cắm dock xuất TV (`1920x1080` scale từ `1280x720`).

---

## 1. Giao diện, Font tiếng Việt & Điều khiển cơ bản

- [ ] **Icon trong hbmenu**: `Game Wheel` hiện đúng icon `wheel.jpg`, tác giả `Duy18ND`, phiên bản `0.1.0`.

- [ ] **Font tiếng Việt có dấu**: chữ có dấu phức tạp (*"Chưa phân loại"*, *"Làm mới"*, *"Đang quét danh sách game..."*, *"Gán game vào folder"*, *"Quay lại quay tiếp"*) hiển thị sắc nét, không bị ô vuông (`□`) hay rớt dấu.
- [ ] **Hiển thị cầm tay & Docked**: chữ dễ đọc khi cầm tay; cắm/rút dock không bị lệch bố cục hay cắt thanh gợi ý ở chân màn hình.
- [ ] **Thanh gợi ý nút cố định**: thanh chân màn hình luôn cố định ở đáy ở cả 4 màn hình; các huy hiệu nút (`A`, `B`, `X`, `Y`, `-`, `+`, `L/R`) rõ ràng, dễ phân biệt.
- [ ] **Chuyển cảnh mượt**: chuyển qua lại giữa `FolderSelect`, `Wheel`, `Result`, `Assign` diễn ra nhanh (~160–180 ms), không giật khung hình.
- [ ] **Tiếng tách & rung HD Rumble**: khi thẻ đi qua vạch giữa có tiếng tách khớp nhịp và rung nhẹ; khi dải chậm dần thì nhịp thưa dần; khi dừng ở game trúng có tiếng trúng 2 nốt và nhịp rung rõ hơn. Thử bấm `HOME` ngay lúc đang quay để xác nhận tay cầm không bị kẹt rung.

---

## 2. Trường hợp không có game (0 game / folder rỗng)

- [ ] **Folder rỗng**: tạo một folder mới (chưa gán game nào) -> vào màn hình `Wheel`.
  - Hiển thị thông báo chính giữa màn hình: **"Folder này chưa có game"**.
  - Bấm `A` không crash, không bắt đầu quay, không chuyển sang `Result`.
  - Bấm `B` quay về `FolderSelect` bình thường.
- [ ] **Máy không có game nào** (nếu có máy/emuNAND trống để test):
  - Màn hình `FolderSelect` hiện thông báo **"Không tìm thấy game nào"**, không crash.
  - Bấm `Y` sang `Assign`: cột trái hiện **"Không tìm thấy game nào"**, bấm `A` không crash.

---

## 3. Trường hợp 1 game

- [ ] Tạo folder chỉ chứa đúng **1 game** -> bấm `A` vào màn `Wheel`.
- [ ] Bấm `A` để quay:
  - Dải thẻ vẫn lặp game đó và chạy mượt 6–8 giây (không đứng yên, không chia cho 0).
  - Tiếng tách và rung vẫn chạy đúng theo từng thẻ đi qua vạch giữa.
  - Dừng lại đúng ở game duy nhất đó -> chuyển sang màn `Result` phóng to ~1.3x, viền sáng nhấp nháy.
- [ ] Bấm `B` về `Wheel`, bấm `A` quay lại lần 2, lần 3 liên tiếp: hoạt động ổn định, không treo.

---

## 4. Trường hợp nhiều game

- [ ] Thư viện có nhiều game (10–50+ game), bao gồm game tên rất dài và game có ký tự đặc biệt:
  - Lần quét đầu tiên hiện thông báo **"Đang quét danh sách game..."**, sau đó tạo cache tại `sdmc:/switch/wheel/cache/<TID>.bin`.
  - Bấm `X` để quét lại: tốc độ quét nhanh rõ rệt nhờ cache.
  - Trên màn `Wheel`: chỉ thẻ trong màn hình được vẽ, icon 128x128 hiển thị đúng, tên game dài tự xuống tối đa **2 dòng** và cắt bằng **`...`** (không tràn khung thẻ).
  - Hai mép trái/phải mờ dần mượt vào nền; thẻ gần vạch chỉ giữa sáng hơn thẻ ở xa; viền khung thẻ bo góc có màu theo folder.
  - Thẻ nằm dưới vạch chỉ lúc dải dừng **trùng khớp 100%** với game hiện ở màn `Result`.
- [ ] **Cuộn danh sách dài**:
  - Ở `FolderSelect` (khi có > 7 folder): cuộn lên/xuống mượt, mục chọn luôn nằm trong khung, thanh cuộn bên phải di chuyển đúng.
  - Ở `Assign`: dùng `L` / `R` lật trang nhanh 8 dòng, icon nạp dần không gây giật.
- [ ] **Bộ nhớ với thư viện lớn (200+ game, chạy qua Album)**: vào lần lượt nhiều folder, cuộn hết màn `Assign`
      rồi quay vài lần. App không bị đóng vì hết bộ nhớ. Icon của folder cũ được giải phóng và nạp lại khi quay về.
- [ ] **Icon hỏng**: dùng hex editor ghi dữ liệu rác lên nửa sau của một file `sdmc:/switch/wheel/cache/<TID>.bin`
      (phần JPEG), giữ nguyên 20 byte đầu (header). Thẻ của game đó hiện ô giữ chỗ và dải **không giật** khi quay.
      Xóa file `.bin` đó rồi bấm `X`: icon được tạo lại từ hệ thống.
- [ ] **Tạo & xóa folder**:
  - Ở `Assign`, chọn **"+ Tạo folder mới"**: bàn phím ảo (`swkbd`) mở lên ở Title Takeover; nhập tên có dấu tiếng Việt -> tạo thành công, ghi vào `sdmc:/switch/wheel/folders.json`.
  - Gán nhiều game liên tiếp -> con trỏ tự chuyển về cột game và nhảy xuống game kế tiếp; thoát app (`+`) rồi mở lại -> dữ liệu vẫn giữ nguyên.
  - Ở `FolderSelect`, bấm `-` 1 lần hiện cảnh báo đỏ xác nhận xóa; bấm `-` lần 2 xóa folder và game trong đó quay về **"Chưa phân loại"**. Bấm `-` trên *"Chưa phân loại"* không có tác dụng.

---

## 5. Trường hợp `folders.json` hỏng

- [ ] Sửa tay `folders.json` hợp lệ bằng **Notepad trên Windows** (lưu kiểu "UTF-8 with BOM", xuống dòng CRLF),
      tên folder có dấu tiếng Việt và emoji: app đọc bình thường, **không** báo hỏng, không tạo `.bak`.
      Emoji hiện thành ô vuông vì font Be Vietnam Pro không có glyph emoji; đây là điều đã biết, không phải lỗi.
- [ ] Sửa tay `sdmc:/switch/wheel/folders.json` thành dữ liệu hỏng (thử lần lượt: cắt cụt file, thiếu dấu `}`, đổi mảng thành số, ghi chuỗi title ID không đủ 16 ký tự hex, file rỗng).
- [ ] Mở app:
  - App **không crash**, khởi động bình thường với danh sách folder trống (tất cả game nằm ở *"Chưa phân loại"*).
  - Thanh trạng thái hiển thị cảnh báo `folders.json` bị hỏng.
  - Không ghi đè file hỏng khi người dùng chưa thực hiện thao tác lưu nào.
- [ ] Vào `Assign`, tạo folder hoặc gán 1 game để kích hoạt lưu:
  - Kiểm tra trên thẻ SD thấy file hỏng cũ đã được sao lưu thành `sdmc:/switch/wheel/folders.json.bak`.
  - File `sdmc:/switch/wheel/folders.json` mới hợp lệ và đọc lại bình thường ở lần mở sau.

---

## 6. Trường hợp game mới cài

- [ ] Khi app đang mở (hoặc mở lại app sau khi cài mới 1 game / cắm thêm 1 thẻ game mới):
  - Bấm `X` (hoặc vào lại màn hình `Wheel`): game mới tự xuất hiện.
  - Game mới chưa có trong `folders.json` nên tự nằm trong **"Chưa phân loại"**.
  - Icon và tên của game mới hiển thị đúng và được ghi cache vào `sdmc:/switch/wheel/cache/`.
- [ ] **Game thẻ (Game Card)**:
  - Cắm thẻ game (kể cả thẻ có bản update cài trên SD) -> bấm `X` -> game thẻ hiển thị đầy đủ trong danh sách.

---

## 7. Trường hợp game đã xóa / archived / rút thẻ

- [ ] Gán một game (hoặc game thẻ) vào một folder cụ thể (ví dụ `RPG`), xác nhận title ID đã nằm trong `sdmc:/switch/wheel/folders.json`.
- [ ] Xóa hoặc archive game đó từ Home Menu (hoặc rút thẻ game ra).
- [ ] Mở lại app (hoặc bấm `X` làm mới):
  - Game đã xóa / archived / thẻ đã rút **không còn hiển thị** trong danh sách game và trong folder `RPG`.
  - Mở file `sdmc:/switch/wheel/folders.json` kiểm tra: title ID của game đó **vẫn được giữ nguyên** trong folder `RPG` (không bị xóa mất).
- [ ] Cài lại game đó (hoặc cắm lại thẻ game) -> bấm `X`:
  - Game tự động xuất hiện trở lại đúng trong folder `RPG` cũ mà không cần gán lại.
- [ ] (Nếu có) Game đã xóa base nhưng vẫn còn file update/DLC trên SD: xác nhận game **không** bị hiện nhầm như game chơi được.

---

## 8. Trường hợp mở game & mở game thất bại

- [ ] **Mở game thành công (Title Takeover)**:
  - Giữ `R` khi mở một game -> vào hbmenu -> chạy `wheel.nro` -> quay trúng 1 game khác -> ở màn `Result` bấm `A`.
  - App hiện **"Đang mở game..."**, khóa nút, dừng rung, sau đó hệ thống tự đóng app và khởi chạy đúng game trúng.
  - Test thêm trường hợp game trúng **chính là game đang bị chiếm** bởi Title Takeover (ghi nhận hành vi thực tế).
- [ ] **Mở game ở Applet Mode (Album -> hbmenu) khi KHÔNG có game tạm dừng**:
  - Quay trúng game -> bấm `A` -> kiểm tra hệ thống mở game bình thường.
- [ ] **Mở game ở Applet Mode khi CÓ game đang tạm dừng ở nền**:
  - Khi mở app: không bị fatal crash âm thanh (audren); kiểm tra app chạy ổn định (tắt âm thanh tự động).
  - Bấm `A` mở game trúng: ghi nhận hệ thống báo lỗi, hỏi đóng game cũ, hay mở luôn (kèm log `[launcher]` qua `nxlink`).
- [ ] **Mở game không còn chơi được (`NotInstalled`)**:
  - Quay trúng một **game thẻ**, để yên ở màn `Result`, sau đó **rút thẻ game ra** rồi mới bấm `A`.
  - App **không treo**, ở lại màn `Result` và hiện khung lỗi màu đỏ: *"Game không còn chơi được (đã xóa, đã archive hoặc chưa cắm thẻ). Bấm B để làm mới."*
  - Bấm `B` quay về `Wheel`: danh sách game tự động quét lại và loại bỏ game thẻ đã rút.
- [ ] **Cơ chế chống treo (timeout 8 giây)**:
  - Nếu lệnh `appletRequestLaunchApplication` trả `Ok` nhưng sau 8 giây hệ thống vẫn chưa đóng app: hiện hướng dẫn bấm `HOME` và mở lại quyền bấm `B` để quay về `Wheel` (hoặc `+` để thoát).
