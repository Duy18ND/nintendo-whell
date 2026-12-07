#pragma once
#include <switch.h>

// Rung HD Rumble theo nhịp thẻ qua vạch (đi kèm tiếng tách trong sound.h).
// Lỗi rung không bao giờ làm app dừng: mọi hàm im lặng bỏ qua nếu không khởi tạo được.

bool rumble_init();   // gọi sau padConfigureInput
void rumble_exit();   // dừng rung

// Gọi mỗi khung hình: chọn tay cầm đang dùng (cầm tay / Joy-Con đôi / Pro) và tắt nhịp rung đã hết giờ.
void rumble_update(const PadState* pad);

void rumble_tick(double speed);  // nhịp ngắn khi thẻ qua vạch; speed 0..1
void rumble_win();               // nhịp dài hơn khi dừng ở game trúng
