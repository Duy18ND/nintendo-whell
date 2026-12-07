#include "rumble.h"

#include <SDL2/SDL.h>
#include <cstdio>

// Theo ví dụ chính thức C:\devkitPro\examples\switch\hid\vibration:
//   hidInitializeVibrationDevices(handles, 2, id, style) cho từng kiểu tay cầm,
//   hidSendVibrationValues(handles, values, 2) để rung, gửi giá trị amp = 0 để dừng
//   (rung giữ nguyên cho đến khi gửi giá trị mới).
// Hỗ trợ: cầm tay (Handheld), Joy-Con đôi (No1 + JoyDual), Pro Controller (No1 + FullKey).
// Joy-Con đơn (JoyLeft/JoyRight) chỉ có 1 handle: bỏ qua cho gọn.
// TODO(verify): cảm giác thực tế của biên độ / tần số dưới đây trên Joy-Con và Pro Controller.

namespace {

enum Target { kHandheld = 0, kJoyDual = 1, kFullKey = 2, kTargetCount = 3, kNone = -1 };

HidVibrationDeviceHandle g_handles[kTargetCount][2];
bool g_ready[kTargetCount] = {false, false, false};
int g_target = kNone;
int g_active_target = kNone;   // tay cầm đang rung (để tắt đúng cái)
u32 g_stop_at_ms = 0;          // 0 = không rung
u32 g_last_tick_ms = 0;

const HidVibrationValue kStop{0.0f, 160.0f, 0.0f, 320.0f};

void send(int target, const HidVibrationValue& v) {
    if (target < 0 || target >= kTargetCount || !g_ready[target]) return;
    HidVibrationValue vals[2] = {v, v};
    hidSendVibrationValues(g_handles[target], vals, 2);
}

void pulse(const HidVibrationValue& v, u32 duration_ms) {
    if (g_target == kNone || !g_ready[g_target]) return;
    if (g_active_target != kNone && g_active_target != g_target) send(g_active_target, kStop);
    send(g_target, v);
    g_active_target = g_target;
    g_stop_at_ms = SDL_GetTicks() + duration_ms;
    if (g_stop_at_ms == 0) g_stop_at_ms = 1;
}

}  // namespace

bool rumble_init() {
    struct { HidNpadIdType id; HidNpadStyleTag style; } cfg[kTargetCount] = {
        {HidNpadIdType_Handheld, HidNpadStyleTag_NpadHandheld},
        {HidNpadIdType_No1, HidNpadStyleTag_NpadJoyDual},
        {HidNpadIdType_No1, HidNpadStyleTag_NpadFullKey},
    };
    bool any = false;
    for (int i = 0; i < kTargetCount; ++i) {
        Result rc = hidInitializeVibrationDevices(g_handles[i], 2, cfg[i].id, cfg[i].style);
        g_ready[i] = R_SUCCEEDED(rc);
        if (!g_ready[i]) std::printf("[rumble] init kieu %d loi 0x%x\n", i, rc);
        any = any || g_ready[i];
    }
    return any;
}

void rumble_exit() {
    for (int i = 0; i < kTargetCount; ++i) send(i, kStop);
    g_stop_at_ms = 0;
    g_active_target = kNone;
}

void rumble_update(const PadState* pad) {
    if (pad) {
        if (padIsHandheld(pad)) {
            g_target = kHandheld;
        } else {
            const u32 style = padGetStyleSet(pad);
            if (style & HidNpadStyleTag_NpadJoyDual) g_target = kJoyDual;
            else if (style & HidNpadStyleTag_NpadFullKey) g_target = kFullKey;
            else g_target = kNone;
        }
    }
    // Hết giờ thì tắt (so sánh có dấu để an toàn khi SDL_GetTicks quay vòng).
    if (g_stop_at_ms != 0 && static_cast<int32_t>(SDL_GetTicks() - g_stop_at_ms) >= 0) {
        send(g_active_target, kStop);
        g_stop_at_ms = 0;
        g_active_target = kNone;
    }
}

void rumble_tick(double speed) {
    // Tối đa ~22 nhịp/giây: lúc dải chạy nhanh nhất, rung dày hơn sẽ thành một tiếng ù liên tục.
    const u32 now = SDL_GetTicks();
    if (now - g_last_tick_ms < 45) return;
    g_last_tick_ms = now;
    // Nhanh: nhẹ và cao; chậm: rõ và trầm hơn, như bánh cóc nhảy từng nấc.
    const float amp = static_cast<float>(0.45 - 0.2 * speed);
    const HidVibrationValue v{amp * 0.8f, 160.0f, amp, 320.0f};
    pulse(v, 28);
}

void rumble_win() {
    const HidVibrationValue v{0.6f, 140.0f, 0.5f, 280.0f};
    pulse(v, 160);
}
