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
- [ ] **Thanh gợi ý nút cố định**: thanh chân màn hình luôn cố định ở đáy ở cả 4 màn hình; các huy hiệu nút (`A`, `B`, `X`, `Y`, `-`, `+`, `L/R`, `ZR`) rõ ràng, nút nhiều chữ tự rộng ra, dễ phân biệt.
- [ ] **Chuyển cảnh mượt**: chuyển qua lại giữa `FolderSelect`, `Wheel`, `Result`, `Assign` diễn ra nhanh (~160–180 ms), không giật khung hình.
- [ ] **Tiếng tách & rung HD Rumble**: khi thẻ đi qua vạch giữa có tiếng tách khớp nhịp và rung nhẹ; khi dải chậm dần thì nhịp thưa dần; khi dừng ở game trúng có tiếng trúng 2 nốt và nhịp rung rõ hơn. Chi tiết rung theo từng tay cầm: mục 9.

---

## 2. Trường hợp không có game (0 game / folder rỗng)

- [ ] **Folder rỗng**: tạo một folder mới (chưa gán game nào) -> vào màn hình `Wheel`.
  - Hiển thị thông báo chính giữa màn hình: **"Folder này chưa có game"**.
  - Bấm `A` không crash, không bắt đầu quay, không chuyển sang `Result`.
  - Bấm `B` quay về `FolderSelect` bình thường.
- [ ] **Máy không có game nào** (nếu có máy/emuNAND trống để test):
  - Màn hình `FolderSelect` chỉ có hàng **"+ Tạo folder mới"** và dòng nhắc **"Không tìm thấy game nào..."**, không crash.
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

---

## 9. Rung HD Rumble (sửa ngày 2026-12-08)

Mỗi mục test với **từng kiểu tay cầm**: Switch OLED cầm tay (Joy-Con gắn máy), Joy-Con đôi tháo rời (cầm 2 tay hoặc gắn grip), Pro Controller, và (nếu có) 1 Joy-Con cầm ngang.

- [ ] **Luôn có rung**: quay 1 vòng, tay cầm rung theo từng thẻ qua vạch. Không có kiểu tay cầm nào im lặng hoàn toàn.
- [ ] **Nhịp tách**: đầu vòng quay rung **mạnh**, là các nhịp ngắn rời nhau, **không** thành tiếng ù liên tục. Dải càng chậm thì nhịp càng thưa và càng **nhẹ** dần.
- [ ] **Nhịp trúng**: khi dải dừng ở game trúng có thêm **một nhịp mạnh**, gọn (~0,2 giây), tách rõ khỏi nhịp tách cuối, rồi tắt hẳn.
- [ ] **Đổi tay cầm giữa chừng**: tháo Joy-Con khỏi máy (hoặc gắn vào) giữa hai lần quay. Lần quay sau rung ở tay cầm đang cầm, tay cầm vừa tháo không bị rung kẹt.
- [ ] **Dừng khi bấm HOME**: bấm `HOME` lúc dải đang quay nhanh, và một lần nữa đúng lúc nhịp trúng. Tay cầm tắt rung ngay, không kẹt rung ở menu HOME. Quay lại app vẫn chạy bình thường.
- [ ] **Dừng khi thoát**: bấm `+` khi đang quay, tay cầm không còn rung sau khi về hbmenu.
- [ ] **Dừng khi mở game**: ở màn `Result` bấm `A`, tay cầm không rung trong lúc hệ thống chuyển sang game.
- [ ] **Mở game thất bại rồi quay tiếp vẫn rung**: làm ca `NotInstalled` ở mục 8 (rút thẻ game rồi bấm `A`), bấm `B` về `Wheel`, quay tiếp. Xác nhận vẫn rung theo nhịp và khi trúng.
- [ ] **Rung bị tắt trong System Settings**: tắt "Controller Vibration" trong cài đặt hệ thống, app vẫn chạy bình thường, chỉ không rung (log `[rumble] rung dang bi tat` qua `nxlink`).

---

## 10. Ảnh nền, kính trong mờ & hạt (sửa ngày 2026-12-08)

- [ ] **Nền mặc định**: lần đầu mở app (chưa có `sdmc:/switch/wheel/theme.txt`), nền là **All-Stars Ngày**; pill góc phải header ghi đúng tên.
- [ ] **Đổi nền bằng `L`/`R`** ở `FolderSelect`: `R` lần lượt qua Indie Đêm Cực Quang → Kirby × Pikachu Đêm → Mario World → Pokémon × Yoshi Xuân → Animal Crossing × Kirby → quay về All-Stars Ngày; `L` đi ngược lại. Mỗi lần đổi có hiệu ứng tối rồi sáng lại ngắn, không màn đen lâu. Ghi lại nếu bị khựng rõ khi bấm.
- [ ] **`L`/`R` ở `Wheel`**: đổi nền được khi chưa quay; đang quay thì không đổi. Ở `Assign`, `L`/`R` vẫn là lật trang 8 dòng, không đổi nền.
- [ ] **Lưu lựa chọn**: chọn nền thứ 4, bấm `+` thoát, mở lại app: vẫn là nền đó. Mở `theme.txt` trên SD thấy số `3`.
- [ ] **File hỏng**: sửa `theme.txt` thành chữ linh tinh hoặc `99`, mở app: dùng nền mặc định, không crash. Xóa file cũng vậy.
- [ ] **Bấm nhanh liên tục**: giữ nhịp bấm `R` khoảng 20 lần liên tiếp. App không crash, không chậm dần (chỉ giữ 1 texture nền). Nên test cả ở **Applet Mode** (Album) vì giới hạn RAM.
- [ ] **Hạt theo cảnh**: nền ngày có đốm nắng trôi chậm; nền đêm có đom đóm lập lòe; Pokémon × Yoshi Xuân có cánh hoa rơi. Khung hình vẫn mượt 60 fps.
- [ ] **Kính trong mờ & vignette**: thanh header/footer, các hàng folder, panel `Assign` và băng dải thẻ đều thấy mờ ảnh nền phía sau, chữ vẫn dễ đọc. Nhân vật hai bên ảnh nền không bị che bởi khối màu đặc.
- [ ] **Danh sách folder ở giữa**: `FolderSelect` hiện danh sách giữa màn hình (~640 px), thanh cuộn nằm bên phải danh sách khi có nhiều folder; khung báo xóa folder (`-`) nằm đúng dưới danh sách.
- [ ] **Mép dải thẻ**: thẻ mờ dần về hai đầu và tan vào băng kính, không còn khối nền đặc che hai bên.
- [ ] **Chớp vạch**: mỗi thẻ qua vạch giữa, vạch Cyan chớp sáng ngắn; lúc dải đứng yên vạch không chớp.
- [ ] **Header dài**: tên folder rất dài ở màn `Wheel` bị cắt `...`, không đè lên pill trạng thái hay pill tên nền.
- [ ] **Thiếu ảnh nền** (chỉ test khi build thử bằng romfs bỏ bớt ảnh): nền chuyển sang màu xanh đen đặc, app vẫn chạy, log `[backdrop] khong nap duoc ...`.

---

## 11. Thêm / sửa / xóa folder (2026-12-08)

Cùng phím ở `FolderSelect` và cột folder của `Assign`: `A` trên **"+ Tạo folder mới"** = tạo, `ZR` = đổi tên, `-` bấm 2 lần = xóa.

- [ ] **Tạo ở `FolderSelect`**: xuống hàng cuối **"+ Tạo folder mới"**, bấm `A`, nhập tên có dấu: folder mới hiện trong danh sách (0 game), con trỏ nằm ở folder đó, header báo *"Đã tạo folder ..."*.
- [ ] **Tạo trùng tên**: nhập tên đã có: không tạo thêm, con trỏ chuyển tới folder sẵn có, header báo *"Đã có folder ..."*.
- [ ] **Đổi tên ở `FolderSelect`**: chọn một folder, bấm `ZR`: bàn phím ảo hiện sẵn tên cũ; sửa rồi bấm Lưu. Tên mới hiện ngay, số game giữ nguyên, vào `Wheel` vẫn đủ game.
- [ ] **Đổi tên trùng / tên dành riêng**: đổi thành tên của folder khác hoặc *"Chưa phân loại"*: không đổi, header báo lỗi. Bấm hủy trên bàn phím: không đổi gì.
- [ ] **Xóa ở `FolderSelect`**: bấm `-` hiện khung đỏ xác nhận, bấm `-` lần nữa: folder biến mất, game bên trong về *"Chưa phân loại"*, con trỏ ở hàng kế bên (không nhảy lên đầu).
- [ ] **Folder ảo**: ở *"Chưa phân loại"*, `ZR` và `-` không làm gì, thanh gợi ý không hiện 2 nút này.
- [ ] **Cột folder của `Assign`**: làm lại 4 thao tác trên (tạo, đổi tên, xóa 2 lần, trùng tên) ở cột phải. Khung xác nhận xóa hiện ở đáy cột phải, không che hàng đang chọn. Di chuyển lên/xuống thì khung xác nhận tự tắt.
- [ ] **Đồng nhất**: sau mỗi thao tác ở `Assign`, bấm `B` về `FolderSelect`: danh sách và số game khớp. Ngược lại cũng vậy. Thoát app rồi mở lại: mọi thay đổi còn nguyên (đã ghi `folders.json`).
- [ ] **Game đã gỡ**: đổi tên folder có chứa game đã gỡ, cài lại game đó: game về đúng folder đã đổi tên.
- [ ] **Applet Mode**: thử `ZR` / tạo folder khi mở app từ Album. Nếu bàn phím ảo không mở được, header báo *"Không mở được bàn phím ảo"* và app vẫn chạy.

---

## 12. Đọc Nhóm từ màn HOME (thử nghiệm, chỉ đọc)

- [ ] Ở `FolderSelect`, xuống hàng cuối **"Đọc Nhóm từ màn HOME"** (dưới "+ Tạo folder mới"), bấm `A`. Header báo kết quả.
- [ ] Thử ở **Title Takeover** (giữ `R` khi mở game). Nếu báo lỗi, thử thêm ở **Applet Mode** (Album) và ghi lại kết quả cả hai.
- [ ] Mở thẻ SD trên máy tính, thư mục `switch/wheel/home_groups/`: có `log.txt`, `games.txt` và (nếu đọc được) `savedata.dat`.
- [ ] Gửi cả thư mục `home_groups/` kèm ảnh chụp màn HOME > Nhóm (tên từng nhóm và game trong nhóm) để giải mã định dạng.
- [ ] Sau khi đọc, mở màn HOME > Nhóm: mọi nhóm vẫn nguyên vẹn (app chỉ đọc, không ghi).

