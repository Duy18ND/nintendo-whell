#include "backdrop.h"
#include "draw.h"

#include <SDL2/SDL_image.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <sys/stat.h>

// Thứ tự và kiểu hạt khớp docs/ui-preview.html (mục BACKGROUNDS). Nền 0 là mặc định.
// API: IMG_LoadTexture (SDL_image 2.0.4, SDL_image.h), SDL_SetTextureBlendMode / AlphaMod (SDL_render.h).

namespace {

constexpr int kScreenW = 1280;
constexpr int kScreenH = 720;
constexpr SDL_Color kFallbackBg{10, 15, 26, 255};
constexpr double kSwitchFadeSec = 0.22;

constexpr const char* kThemePath = "sdmc:/switch/wheel/theme.txt";
constexpr const char* kThemeTmp = "sdmc:/switch/wheel/theme.txt.tmp";

enum class FxKind { Sun, Firefly, Petal };

struct BgInfo {
    const char* file;
    const char* name;
    FxKind fx;
};

constexpr BgInfo kBackgrounds[] = {
    {"romfs:/backgrounds/bg_3_allstars_day.jpg", "All-Stars Ngày", FxKind::Sun},
    {"romfs:/backgrounds/bg_6_indie_night.jpg", "Indie Đêm Cực Quang", FxKind::Firefly},
    {"romfs:/backgrounds/bg_7_kirby_pikachu_night.jpg", "Kirby × Pikachu Đêm", FxKind::Firefly},
    {"romfs:/backgrounds/bg_4_mario_day.jpg", "Mario World", FxKind::Sun},
    {"romfs:/backgrounds/bg_1_pokemon_yoshi.jpg", "Pokémon × Yoshi Xuân", FxKind::Petal},
    {"romfs:/backgrounds/bg_2_ac_kirby.jpg", "Animal Crossing × Kirby", FxKind::Sun},
};
constexpr int kBgCount = static_cast<int>(sizeof(kBackgrounds) / sizeof(kBackgrounds[0]));

int read_theme() {
    FILE* f = std::fopen(kThemePath, "rb");
    if (!f) return 0;
    char buf[16] = {0};
    const size_t n = std::fread(buf, 1, sizeof(buf) - 1, f);
    std::fclose(f);
    buf[n] = '\0';
    const int v = std::atoi(buf);
    return (v >= 0 && v < kBgCount) ? v : 0;
}

void write_theme(int index) {
    mkdir("sdmc:/switch", 0777);  // "đã tồn tại" thì bỏ qua
    mkdir("sdmc:/switch/wheel", 0777);
    FILE* f = std::fopen(kThemeTmp, "wb");
    if (!f) return;
    const bool ok = std::fprintf(f, "%d\n", index) > 0;
    if (std::fclose(f) != 0 || !ok) {
        std::remove(kThemeTmp);
        return;
    }
    std::remove(kThemePath);  // rename trên FAT không ghi đè file có sẵn
    if (std::rename(kThemeTmp, kThemePath) != 0) std::remove(kThemeTmp);
}

float smooth01(float t) {
    t = t < 0.f ? 0.f : (t > 1.f ? 1.f : t);
    return t * t * (3.f - 2.f * t);
}

}  // namespace

float Backdrop::rnd() {
    seed_ = seed_ * 1664525u + 1013904223u;
    return static_cast<float>(seed_ >> 8) / 16777216.0f;  // [0, 1)
}

void Backdrop::init(SDL_Renderer* r) {
    renderer_ = r;
    seed_ = static_cast<u32>(randomGet64()) | 1u;

    // Vignette dọc: tối ở 150 px trên và 170 px dưới để chữ header/footer dễ đọc,
    // giữa màn hình trong suốt nên không che nhân vật hai bên.
    if (SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, 1, kScreenH, 32, SDL_PIXELFORMAT_ABGR8888)) {
        Uint32* px = static_cast<Uint32*>(s->pixels);
        const int pitch = s->pitch / 4;
        for (int y = 0; y < kScreenH; ++y) {
            float a = 0.f;
            if (y < 150) a = 0.62f * (1.f - smooth01(y / 150.f));
            else if (y > kScreenH - 170) a = 0.70f * smooth01((y - (kScreenH - 170)) / 170.f);
            px[y * pitch] = SDL_MapRGBA(s->format, 4, 9, 22, static_cast<Uint8>(a * 255.f));
        }
        vignette_ = SDL_CreateTextureFromSurface(r, s);
        SDL_FreeSurface(s);
        if (vignette_) SDL_SetTextureBlendMode(vignette_, SDL_BLENDMODE_BLEND);
    }

    load(read_theme());
    fade_ = 0.0;  // lần đầu không cần hiệu ứng đổi nền
}

void Backdrop::shutdown() {
    if (bg_) {
        SDL_DestroyTexture(bg_);
        bg_ = nullptr;
    }
    if (vignette_) {
        SDL_DestroyTexture(vignette_);
        vignette_ = nullptr;
    }
    renderer_ = nullptr;
}

void Backdrop::load(int index) {
    index_ = ((index % kBgCount) + kBgCount) % kBgCount;
    // Hủy texture cũ TRƯỚC khi nạp cái mới: không bao giờ có 2 texture nền cùng lúc.
    if (bg_) {
        SDL_DestroyTexture(bg_);
        bg_ = nullptr;
    }
    if (renderer_) {
        bg_ = IMG_LoadTexture(renderer_, kBackgrounds[index_].file);
        if (!bg_) std::printf("[backdrop] khong nap duoc %s: %s\n", kBackgrounds[index_].file, IMG_GetError());
    }
    reset_particles();
}

void Backdrop::cycle(int dir) {
    load(index_ + (dir < 0 ? -1 : 1));
    fade_ = 1.0;
    write_theme(index_);
}

const char* Backdrop::name() const {
    return kBackgrounds[index_].name;
}

void Backdrop::reset_particles() {
    const FxKind fx = kBackgrounds[index_].fx;
    part_count_ = fx == FxKind::Sun ? 24 : (fx == FxKind::Firefly ? 26 : 28);
    for (int i = 0; i < part_count_; ++i) {
        Particle& p = parts_[i];
        p.x = rnd() * kScreenW;
        p.y = rnd() * kScreenH;
        p.phase = rnd() * 6.2831853f;
        p.tint = static_cast<u8>(rnd() * 3.f);
        switch (fx) {
        case FxKind::Sun:      // đốm nắng to, rất mờ, trôi chậm lên trên
            p.size = 7.f + rnd() * 9.f;
            p.vx = 3.f + rnd() * 7.f;
            p.vy = -(5.f + rnd() * 9.f);
            break;
        case FxKind::Firefly:  // đom đóm nhỏ, đổi hướng chậm
            p.size = 2.f + rnd() * 1.5f;
            p.vx = (rnd() - 0.5f) * 30.f;
            p.vy = (rnd() - 0.5f) * 24.f;
            break;
        case FxKind::Petal:    // cánh hoa rơi chéo, lắc ngang
            p.size = 7.f + rnd() * 5.f;
            p.vx = -(8.f + rnd() * 14.f);
            p.vy = 24.f + rnd() * 20.f;
            break;
        }
    }
}

void Backdrop::update(double dt) {
    const float t = static_cast<float>(dt > 0.1 ? 0.1 : (dt < 0.0 ? 0.0 : dt));
    time_ += t;
    if (fade_ > 0.0) fade_ = fade_ - t / kSwitchFadeSec > 0.0 ? fade_ - t / kSwitchFadeSec : 0.0;

    const FxKind fx = kBackgrounds[index_].fx;
    for (int i = 0; i < part_count_; ++i) {
        Particle& p = parts_[i];
        if (fx == FxKind::Firefly) {
            // Lượn: xoay vector vận tốc một góc nhỏ ngẫu nhiên.
            const float a = (rnd() - 0.5f) * 2.4f * t;
            const float c = std::cos(a), s = std::sin(a);
            const float vx = p.vx * c - p.vy * s;
            p.vy = p.vx * s + p.vy * c;
            p.vx = vx;
        }
        p.x += p.vx * t;
        p.y += p.vy * t;
        const float m = 24.f;
        if (p.x < -m) p.x = kScreenW + m;
        if (p.x > kScreenW + m) p.x = -m;
        if (p.y < -m) { p.y = kScreenH + m; p.x = rnd() * kScreenW; }
        if (p.y > kScreenH + m) { p.y = -m; p.x = rnd() * kScreenW; }
    }
}

void Backdrop::render(SDL_Renderer* r) {
    // Luôn xóa khung trước (màu dự phòng), rồi phủ ảnh nền nếu nạp được.
    SDL_SetRenderDrawColor(r, kFallbackBg.r, kFallbackBg.g, kFallbackBg.b, 255);
    SDL_RenderClear(r);
    if (bg_) SDL_RenderCopy(r, bg_, nullptr, nullptr);
    if (vignette_) SDL_RenderCopy(r, vignette_, nullptr, nullptr);

    // Hạt ambient: chỉ SDL_RenderFillRect (qua fill_rounded_rect), ~24-28 hạt.
    const FxKind fx = kBackgrounds[index_].fx;
    const float tt = static_cast<float>(time_);
    for (int i = 0; i < part_count_; ++i) {
        const Particle& p = parts_[i];
        const float pulse = 0.5f + 0.5f * std::sin(tt * 2.2f + p.phase);
        if (fx == FxKind::Sun) {
            const int rad = static_cast<int>(p.size);
            const Uint8 a = static_cast<Uint8>(14.f + 22.f * pulse);
            const int x = static_cast<int>(p.x), y = static_cast<int>(p.y);
            fill_rounded_rect(r, {x - rad, y - rad, rad * 2, rad * 2}, rad, {255, 244, 214, a});
            const int in = rad / 2;
            fill_rounded_rect(r, {x - in, y - in, in * 2, in * 2}, in, {255, 248, 230, static_cast<Uint8>(a + 18)});
        } else if (fx == FxKind::Firefly) {
            const SDL_Color c = p.tint == 0 ? SDL_Color{130, 232, 255, 255} : SDL_Color{255, 214, 102, 255};
            const float glow = 0.25f + 0.75f * pulse;
            const int x = static_cast<int>(p.x), y = static_cast<int>(p.y);
            const int halo = static_cast<int>(p.size * 3.f);
            fill_rounded_rect(r, {x - halo, y - halo, halo * 2 + 1, halo * 2 + 1}, halo,
                              {c.r, c.g, c.b, static_cast<Uint8>(46.f * glow)});
            const int core = static_cast<int>(p.size);
            fill_rounded_rect(r, {x - core, y - core, core * 2 + 1, core * 2 + 1}, core,
                              {255, 252, 235, static_cast<Uint8>(235.f * glow)});
        } else {
            // Cánh hoa: lắc ngang theo sin, "lật" bằng cách co giãn chiều rộng.
            const float sway = 16.f * std::sin(tt * 1.3f + p.phase);
            const float flip = 0.4f + 0.6f * std::fabs(std::sin(tt * 2.0f + p.phase));
            const int w = static_cast<int>(p.size * flip) + 2;
            const int h = static_cast<int>(p.size * 0.6f) + 1;
            const SDL_Color c = p.tint == 0 ? SDL_Color{255, 210, 222, 215} : SDL_Color{255, 176, 196, 205};
            fill_rounded_rect(r, {static_cast<int>(p.x + sway) - w / 2, static_cast<int>(p.y) - h / 2, w, h}, h / 2, c);
        }
    }

    // Đổi nền: tối nhẹ rồi sáng dần (chỉ 1 texture nền nên không crossfade 2 ảnh).
    if (fade_ > 0.0) {
        SDL_SetRenderDrawColor(r, 4, 9, 22, static_cast<Uint8>(150.0 * fade_ * fade_));
        SDL_RenderFillRect(r, nullptr);
    }
}
