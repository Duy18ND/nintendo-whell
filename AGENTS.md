# Dự án: Switch Game Wheel (homebrew .nro)

Launcher homebrew cho Nintendo Switch chạy Atmosphere. Hiển thị dải thẻ ngang kiểu
"case opening" (icon + tên game, có tiếng tách khi thẻ qua vạch), quay ngẫu nhiên rồi mở game trúng. Game được chia
folder tự quản lý bằng JSON.

## Quy tắc bắt buộc cho agent
- Ngôn ngữ: C++17, toolchain devkitPro, libnx, SDL2 (SDL2_image, SDL2_ttf).
- Header libnx nằm ở `C:\devkitPro\libnx\include` (Linux/macOS: `/opt/devkitpro/libnx/include`).
  Luôn đọc header trước khi gọi API. KHÔNG đoán tên hàm hay chữ ký hàm.
- Sau mỗi thay đổi phải chạy `make` và sửa đến khi build sạch.
- Không có cách chạy thử trên Switch trong IDE. Chỗ nào chưa chắc phải ghi `TODO(verify)`
  và nêu trong STATUS.md, tuyệt đối không bịa.
- Không đổi interface trong ARCHITECTURE.md mà không ghi lý do vào STATUS.md.
- Không dùng asset của Valve/CS2 hay bất kỳ bên thứ ba nào. Khung thẻ tự thiết kế.
  Ngoại lệ do người dùng quyết định: `wheel.jpg` và `romfs/backgrounds/` (dùng cá nhân, xem STATUS.md). Không tự xóa/thay các ảnh này.
- Âm thanh: chỉ tiếng "tách" và tiếng trúng tự tổng hợp bằng code (`sound.cpp`). Không dùng file âm thanh của Valve/CS2 hay bên thứ ba.
- Mỗi lúc chỉ một agent sửa code. Commit Git sau mỗi lượt.

## Đường dẫn trên SD
- Dữ liệu folder: `sdmc:/switch/wheel/folders.json`
- Cache icon: `sdmc:/switch/wheel/cache/`
- Ảnh nền đang chọn: `sdmc:/switch/wheel/theme.txt`
- Bản sao dữ liệu Nhóm màn HOME (chỉ đọc, thử nghiệm): `sdmc:/switch/wheel/home_groups/`.
  KHÔNG ghi vào system save của qlaunch khi chưa có định dạng đã kiểm chứng + bản sao lưu + người dùng đồng ý.
- Đích build: `wheel.nro`

## Tài liệu
- Thiết kế: ARCHITECTURE.md
- Tiến độ và rủi ro: STATUS.md
