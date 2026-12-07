#pragma once

// Tiếng "tách" khi thẻ chạy qua vạch giữa. Âm thanh tự tổng hợp bằng code lúc khởi động,
// KHÔNG dùng file âm thanh của Valve/CS2 hay bên thứ ba nào.
// Lỗi âm thanh không bao giờ làm app dừng: mọi hàm im lặng bỏ qua nếu chưa init được.

bool sound_init();   // gọi sau SDL_Init; mở thiết bị âm thanh, tạo sẵn mẫu tiếng tách
void sound_exit();

// Phát một tiếng tách. speed 0..1 (1 = dải đang chạy nhanh nhất): nhanh thì cao và nhỏ hơn một chút.
void sound_tick(double speed);
// Tiếng chốt khi dải dừng ở game trúng.
void sound_win();
