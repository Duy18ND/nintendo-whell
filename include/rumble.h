#pragma once
#include <switch.h>

// Rung HD Rumble theo nhịp thẻ qua vạch (đi kèm tiếng tách trong sound.h).
// Lỗi rung không bao giờ làm app dừng: mọi hàm im lặng bỏ qua nếu không khởi tạo được.

bool rumble_init();   // gọi sau padConfigureInput
void rumble_exit();   // dừng rung + gỡ hook focus (khi thoát app)
void rumble_stop();   // chỉ dừng rung ngay (trước khi mở game); rung vẫn dùng tiếp được sau đó

// Gọi mỗi khung hình: tắt nhịp rung đã hết giờ.
void rumble_update(const PadState* pad);

void rumble_tick(double speed);  // nhịp khi thẻ qua vạch; speed 0..1 (1 = nhanh nhất = rung mạnh nhất)
void rumble_win();               // nhịp mạnh khi dừng ở game trúng (sau 70 ms lặng, phát trong rumble_update)
