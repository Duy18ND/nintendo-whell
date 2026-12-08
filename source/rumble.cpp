#include "rumble.h"

#include <SDL2/SDL.h>
#include <cstdio>

// Đối chiếu header libnx 4.12.0 (switch/services/hid.h) và ví dụ chính thức
// C:\devkitPro\examples\switch\hid\vibration:
//   - hidInitializeVibrationDevices(handles, total, id, style): total = 1 hoặc 2. Chỉ FullKey (Pro Controller),
//     Handheld, JoyDual (và vài kiểu hệ thống) hỗ trợ 2 handle. Joy-Con đơn (JoyLeft/JoyRight) chỉ có 1 handle.
//   - hidSendVibrationValues(handles, values, count): values[i] gửi tới handles[i].
//   - Rung giữ nguyên cho tới khi gửi giá trị mới; giá trị dừng = amp 0, tần số mặc định 160/320 Hz.
//
// Chọn tay cầm: không dựa vào PadState.style_set (gộp nhiều tay cầm) mà hỏi trực tiếp
// hidGetNpadStyleSet(Handheld) và hidGetNpadStyleSet(No1) mỗi lần bắt đầu một nhịp rung, rồi rung MỌI tay cầm
// đang cắm: cầm tay (Switch OLED), Joy-Con đôi tháo rời, Pro Controller, Joy-Con đơn. Đổi giữa cầm tay và tháo
// rời giữa chừng tự đúng ở nhịp kế tiếp.
//
// Bấm HOME / mở applet khác: hook AppletHookType_OnFocusState gửi lệnh dừng ngay khi app mất focus.
// TODO(verify): cảm giác thực tế của biên độ / thời lượng dưới đây trên Switch OLED, Joy-Con rời và Pro Controller.

namespace {

enum Target { kHandheld = 0, kJoyDual, kFullKey, kJoyLeft, kJoyRight, kTargetCount };

struct Device {
    HidNpadIdType id;
    HidNpadStyleTag style;
    s32 count;                          // số handle (1 hoặc 2)
    HidVibrationDeviceHandle handles[2];
    bool ready;
};

Device g_dev[kTargetCount] = {
    {HidNpadIdType_Handheld, HidNpadStyleTag_NpadHandheld, 2, {}, false},
    {HidNpadIdType_No1, HidNpadStyleTag_NpadJoyDual, 2, {}, false},
    {HidNpadIdType_No1, HidNpadStyleTag_NpadFullKey, 2, {}, false},
    {HidNpadIdType_No1, HidNpadStyleTag_NpadJoyLeft, 1, {}, false},
    {HidNpadIdType_No1, HidNpadStyleTag_NpadJoyRight, 1, {}, false},
};

bool g_any_ready = false;
u32 g_active_mask = 0;     // bit = tay cầm đang rung (để tắt đúng cái)
u32 g_stop_at_ms = 0;      // 0 = không rung
u32 g_next_tick_ms = 0;    // nhịp tách tiếp theo sớm nhất được phép bắt đầu
AppletHookCookie g_focus_cookie;
bool g_hooked = false;

const HidVibrationValue kStop{0.0f, 160.0f, 0.0f, 320.0f};

void send(int t, const HidVibrationValue& v) {
    Device& d = g_dev[t];
    if (!d.ready) return;
    const HidVibrationValue vals[2] = {v, v};
    hidSendVibrationValues(d.handles, vals, d.count);  // lỗi (tay cầm vừa rút) thì bỏ qua
}

// Tay cầm đang cắm, theo kiểu tay cầm thật của từng ID.
u32 connected_mask() {
    u32 mask = 0;
    if (hidGetNpadStyleSet(HidNpadIdType_Handheld) & HidNpadStyleTag_NpadHandheld) mask |= 1u << kHandheld;
    const u32 no1 = hidGetNpadStyleSet(HidNpadIdType_No1);
    if (no1 & HidNpadStyleTag_NpadFullKey) mask |= 1u << kFullKey;
    if (no1 & HidNpadStyleTag_NpadJoyDual) mask |= 1u << kJoyDual;
    if (no1 & HidNpadStyleTag_NpadJoyLeft) mask |= 1u << kJoyLeft;
    if (no1 & HidNpadStyleTag_NpadJoyRight) mask |= 1u << kJoyRight;
    return mask;
}

void stop_all() {
    for (int t = 0; t < kTargetCount; ++t) send(t, kStop);
    g_active_mask = 0;
    g_stop_at_ms = 0;
}

void pulse(const HidVibrationValue& v, u32 duration_ms) {
    if (!g_any_ready) return;
    const u32 mask = connected_mask();
    // Tay cầm vừa rút / đổi kiểu: tắt cái cũ trước.
    for (int t = 0; t < kTargetCount; ++t) {
        if ((g_active_mask & (1u << t)) && !(mask & (1u << t))) send(t, kStop);
    }
    for (int t = 0; t < kTargetCount; ++t) {
        if (mask & (1u << t)) send(t, v);
    }
    g_active_mask = mask;
    g_stop_at_ms = SDL_GetTicks() + duration_ms;
    if (g_stop_at_ms == 0) g_stop_at_ms = 1;
}

void on_applet_hook(AppletHookType hook, void*) {
    if (hook == AppletHookType_OnFocusState && appletGetFocusState() != AppletFocusState_InFocus) stop_all();
}

}  // namespace

bool rumble_init() {
    g_any_ready = false;
    for (int t = 0; t < kTargetCount; ++t) {
        Device& d = g_dev[t];
        const Result rc = hidInitializeVibrationDevices(d.handles, d.count, d.id, d.style);
        d.ready = R_SUCCEEDED(rc);
        if (!d.ready) std::printf("[rumble] init kieu %d loi 0x%x\n", t, rc);
        g_any_ready = g_any_ready || d.ready;
    }
    bool permitted = true;
    if (R_SUCCEEDED(hidIsVibrationPermitted(&permitted)) && !permitted) {
        std::printf("[rumble] rung dang bi tat trong System Settings\n");
    }
    if (g_any_ready && !g_hooked) {
        appletHook(&g_focus_cookie, on_applet_hook, nullptr);
        g_hooked = true;
    }
    return g_any_ready;
}

void rumble_stop() {
    stop_all();
}

void rumble_exit() {
    stop_all();
    if (g_hooked) {
        appletUnhook(&g_focus_cookie);
        g_hooked = false;
    }
}

void rumble_update(const PadState*) {
    // Hết giờ thì tắt (so sánh có dấu để an toàn khi SDL_GetTicks quay vòng).
    if (g_stop_at_ms != 0 && static_cast<int32_t>(SDL_GetTicks() - g_stop_at_ms) >= 0) stop_all();
}

void rumble_tick(double speed) {
    if (speed < 0.0) speed = 0.0;
    if (speed > 1.0) speed = 1.0;
    const double slow = 1.0 - speed;
    // Nhịp 40 ms (dải nhanh) -> 50 ms (dải chậm); biên độ 0.40 -> 0.80: càng chậm càng "chắc tay".
    const u32 dur = static_cast<u32>(40.0 + 10.0 * slow);
    // Giữa hai nhịp luôn có ít nhất 30 ms nghỉ, nên lúc dải chạy nhanh nhất không thành tiếng ù liên tục
    // (tối đa ~14 nhịp/giây). Khi dải chậm, mỗi thẻ qua vạch đều có một nhịp riêng.
    const u32 now = SDL_GetTicks();
    if (static_cast<int32_t>(now - g_next_tick_ms) < 0) return;
    g_next_tick_ms = now + dur + 30;
    const float amp = static_cast<float>(0.40 + 0.40 * slow);
    // Dải thấp (160 Hz) cảm nhận rõ hơn trên tay; dải cao giữ nhỏ hơn để tiếng "tách" gọn, không rè.
    const HidVibrationValue v{amp, 160.0f, amp * 0.7f, 320.0f};
    pulse(v, dur);
}

void rumble_win() {
    const HidVibrationValue v{0.90f, 150.0f, 0.75f, 300.0f};
    pulse(v, 220);
    g_next_tick_ms = SDL_GetTicks() + 220;  // không để nhịp tách cuối cắt ngang nhịp trúng
}
