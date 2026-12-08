# DESIGN-UI: bản thiết kế giao diện

Màn hình logic 1280x720. Thiết kế cho chơi cầm tay (chữ đủ lớn) và docked.

## Phong cách
- Nền tối, gần như đen xanh, một màu nhấn duy nhất: Cyan `#00D4FF` (đã chọn ở task 5).
- 6 ảnh nền romfs đổi bằng `L`/`R` (`backdrop.cpp`, mẫu ở `docs/ui-preview.html`): vignette dọc nhẹ, hạt ambient theo cảnh.
  Header/footer, panel, hàng là kính tối trong mờ (alpha ~195-225) để ảnh nền lộ ra; pill tên nền ở góc phải header.
- Khung thẻ tự vẽ: hình chữ nhật bo góc, viền màu theo folder. KHÔNG dùng asset của Valve/CS2.
- Font sans-serif đậm cho tên game, nhạt cho gợi ý nút. Hỗ trợ tiếng Việt có dấu (kiểm tra font có glyph).
- Âm thanh: tiếng "tách" tự tổng hợp khi thẻ qua vạch, tiếng trúng khi dừng (sound.cpp). Kèm rung Joy-Con cùng nhịp (rumble.cpp). Không dùng asset âm thanh bên thứ ba.

## Màn hình 1: FolderSelect
- Danh sách folder dọc ở giữa (rộng 640 px, trên một tấm kính), mục đang chọn phóng to nhẹ và có viền sáng.
- Mỗi dòng: tên folder + số game.
- Hàng cuối danh sách: `+ Tạo folder mới` (cùng kiểu với màn Assign).
- Chân màn hình: `A` Chọn (hoặc Tạo folder) · `Y` Gán game · `ZR` Đổi tên · `-` Xóa · `L/R` Đổi nền · `X` Làm mới · `+` Thoát.
  `ZR` và `-` chỉ hiện với folder thật (không hiện ở "Chưa phân loại" và hàng tạo mới).

## Màn hình 2: Wheel (case opening)
- Dải thẻ ngang chiếm khoảng 1/3 chiều cao màn hình, đặt giữa.
- Mỗi thẻ rộng ~200 px: icon 128x128 ở trên, tên game bên dưới (tối đa 2 dòng, cắt "...").
- Vạch chỉ dọc cố định ở giữa màn hình (màu nhấn), có tam giác nhỏ ở trên và dưới.
- Băng kính trong mờ sau dải; hai mép trái/phải mờ dần bằng alpha của từng thẻ (không phủ khối màu đặc lên ảnh nền).
- Vạch giữa chớp sáng ngắn mỗi khi một thẻ qua vạch.
- Khi dải chạy, thẻ gần vạch hơi sáng hơn thẻ xa.
- Chân màn hình: `A` Quay · `B` Quay lại · `L/R` Đổi nền · `X` Làm mới · `+` Thoát.
- Nếu không có game: thông báo giữa màn hình "Folder này chưa có game".

## Màn hình 3: Result
- Khi dải dừng: thẻ trúng phóng to ~1.3x, nền mờ phía sau, viền sáng nhấp nháy nhẹ.
- Tên game lớn bên dưới.
- `A` Mở game · `B` Quay lại quay tiếp.
- Nếu mở thất bại: hiện thông báo lỗi ngắn (dùng launcher_error_text).

## Màn hình 4: Assign
- Hai cột: trái = danh sách game (icon nhỏ + tên), phải = danh sách folder.
- `A` Gán game đang chọn vào folder đang chọn · `B` Quay lại.
- Cột folder dùng đúng phím quản lý folder của FolderSelect: `ZR` Đổi tên · `-` Xóa (bấm 2 lần) · `A` trên `+ Tạo folder mới`.

## Quy tắc
- Thanh gợi ý nút luôn nằm cố định ở chân màn hình.
- Chuyển cảnh nhanh, tối đa ~200 ms. Không hiệu ứng nặng.
- Chỉ vẽ thẻ nằm trong màn hình để tiết kiệm RAM/GPU.
- Khi làm giao diện chỉ sửa: `ui.cpp`, `draw.cpp`, `backdrop.cpp`, phần vẽ trong `wheel.cpp`, thư mục `romfs/`. Không đổi logic game/folder/launcher.
