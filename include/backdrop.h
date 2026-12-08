#pragma once
#include <SDL2/SDL.h>
#include <switch.h>

// Ảnh nền màn hình (romfs:/backgrounds/*.jpg) + vignette + hạt ambient theo cảnh.
// RAM applet mode: luôn giữ TỐI ĐA MỘT texture nền 1280x720 (~3,5 MB) trong VRAM. Khi đổi nền, texture cũ
// bị hủy trước khi nạp cái mới. Ảnh lỗi/thiếu thì vẽ nền màu tối, không crash.
// Nền đang chọn được nhớ ở sdmc:/switch/wheel/theme.txt (ghi .tmp rồi rename, lỗi thì bỏ qua).
class Backdrop {
public:
    void init(SDL_Renderer* r);   // sau romfsInit + IMG_Init: đọc theme.txt, nạp nền, tạo vignette
    void shutdown();              // hủy mọi texture, gọi trước SDL_DestroyRenderer
    void cycle(int dir);          // L/R: nền kế tiếp (+1) / trước đó (-1), ghi theme.txt
    void update(double dt);       // hạt + hiệu ứng mờ khi đổi nền
    void render(SDL_Renderer* r); // nền (hoặc màu) + vignette + hạt; vẽ trước mọi UI
    const char* name() const;     // tên nền đang chọn (hiện trên header)

private:
    struct Particle {
        float x, y, vx, vy, size, phase;
        u8 tint;  // biến thể màu
    };
    static constexpr int kMaxParticles = 28;

    void load(int index);
    void reset_particles();
    float rnd();

    SDL_Renderer* renderer_ = nullptr;
    SDL_Texture* bg_ = nullptr;        // nền đang hiện (duy nhất)
    SDL_Texture* vignette_ = nullptr;  // dải tối mờ trên/dưới (1x720, kéo giãn ngang)
    int index_ = 0;
    double fade_ = 0.0;                // 1 -> 0 trong 220 ms sau khi đổi nền
    double time_ = 0.0;
    Particle parts_[kMaxParticles] = {};
    int part_count_ = 0;
    u32 seed_ = 1;
};
