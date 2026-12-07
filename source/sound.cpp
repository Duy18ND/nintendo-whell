#include "sound.h"

#include <SDL2/SDL.h>
#include <switch.h>

#include <cmath>
#include <cstdio>
#include <vector>

// Tổng hợp PCM mono 48 kHz, int16. Không file asset.
//  - tick: tiếng gõ khô, ngắn (~30 ms): sóng sin tần số cao tắt rất nhanh + chút nhiễu ở đầu
//    để có "cạnh" như vật cứng chạm nhau. Ba biến thể cao độ cho tự nhiên hơn.
//  - win: hai nốt ngắn đi lên, báo trúng.
// Phát bằng SDL_QueueAudio. Tiếng mới cắt đuôi tiếng cũ (ClearQueued) để tiếng gõ luôn gọn khi
// dải chạy nhanh, không dồn hàng đợi trễ dần.
// TODO(verify): độ trễ và âm lượng thực tế trên máy (loa máy và TV).

namespace {

constexpr int kRate = 48000;
constexpr double kPi = 3.14159265358979323846;

SDL_AudioDeviceID g_dev = 0;
std::vector<Sint16> g_ticks[3];  // 3 cao độ
std::vector<Sint16> g_win;
u32 g_last_tick_ms = 0;

// Nhiễu trắng rẻ, xác định (không cần random thật cho âm thanh).
u32 g_noise = 0x12345678u;
double noise() {
    g_noise = g_noise * 1664525u + 1013904223u;
    return static_cast<double>(g_noise >> 8) / 8388608.0 - 1.0;  // -1..1
}

Sint16 to_s16(double v) {
    if (v > 1.0) v = 1.0;
    if (v < -1.0) v = -1.0;
    return static_cast<Sint16>(v * 32000.0);
}

std::vector<Sint16> make_tick(double freq) {
    const int n = kRate * 30 / 1000;
    std::vector<Sint16> out(static_cast<size_t>(n));
    for (int i = 0; i < n; ++i) {
        const double t = static_cast<double>(i) / kRate;
        const double body = std::sin(2 * kPi * freq * t) * std::exp(-t * 180.0);
        const double body2 = std::sin(2 * kPi * freq * 1.47 * t) * std::exp(-t * 260.0) * 0.5;
        const double click = noise() * std::exp(-t * 1400.0) * 0.6;
        out[static_cast<size_t>(i)] = to_s16((body + body2 + click) * 0.45);
    }
    return out;
}

std::vector<Sint16> make_win() {
    const int n = kRate * 320 / 1000;
    std::vector<Sint16> out(static_cast<size_t>(n));
    for (int i = 0; i < n; ++i) {
        const double t = static_cast<double>(i) / kRate;
        const bool second = t >= 0.09;
        const double f = second ? 1318.5 : 987.8;  // B5 rồi E6
        const double lt = second ? t - 0.09 : t;
        const double env = std::exp(-lt * (second ? 9.0 : 30.0));
        const double v = (std::sin(2 * kPi * f * lt) + 0.3 * std::sin(2 * kPi * f * 2 * lt)) * env;
        out[static_cast<size_t>(i)] = to_s16(v * 0.35);
    }
    return out;
}

void play(const std::vector<Sint16>& pcm, bool cut_previous) {
    if (!g_dev || pcm.empty()) return;
    if (cut_previous) SDL_ClearQueuedAudio(g_dev);
    SDL_QueueAudio(g_dev, pcm.data(), static_cast<Uint32>(pcm.size() * sizeof(Sint16)));
}

}  // namespace

bool sound_init() {
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) < 0) {
        std::printf("[sound] SDL audio init loi: %s\n", SDL_GetError());
        return false;
    }
    SDL_AudioSpec want{};
    want.freq = kRate;
    want.format = AUDIO_S16SYS;
    want.channels = 1;
    want.samples = 512;  // bộ đệm nhỏ: tiếng gõ khớp hình hơn
    want.callback = nullptr;  // dùng SDL_QueueAudio
    SDL_AudioSpec have{};
    g_dev = SDL_OpenAudioDevice(nullptr, 0, &want, &have, 0);  // 0: SDL tự chuyển đổi định dạng nếu cần
    if (!g_dev) {
        std::printf("[sound] mo thiet bi am thanh loi: %s\n", SDL_GetError());
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
        return false;
    }
    g_ticks[0] = make_tick(2350.0);
    g_ticks[1] = make_tick(2500.0);
    g_ticks[2] = make_tick(2650.0);
    g_win = make_win();
    SDL_PauseAudioDevice(g_dev, 0);
    return true;
}

void sound_exit() {
    if (g_dev) {
        SDL_CloseAudioDevice(g_dev);
        g_dev = 0;
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
    }
}

void sound_tick(double speed) {
    if (!g_dev) return;
    // Giới hạn ~33 tiếng/giây: lúc đầu dải chạy rất nhanh, gõ dày hơn nghe thành tiếng rè.
    const u32 now = SDL_GetTicks();
    if (now - g_last_tick_ms < 30) return;
    g_last_tick_ms = now;
    const int variant = speed > 0.6 ? 2 : (speed > 0.25 ? 1 : 0);
    play(g_ticks[variant], true);
}

void sound_win() {
    play(g_win, true);
}
