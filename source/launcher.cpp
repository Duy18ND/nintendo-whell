#include "launcher.h"
#include "games.h"

#include <cinttypes>
#include <cstdio>

// API đối chiếu với header libnx 4.12.0 (switch/services/applet.h, pm.h, runtime/hosversion.h)
// và với Sphaira (ui/menus/game_menu.cpp LaunchEntry, include/app.hpp IsAppletWithSuspendedApp).
//
// appletRequestLaunchApplication: theo header "Only available with AppletType_*Application,
// or AppletType_LibraryApplet on [5.0.0+]". Vậy:
//   - Title takeover (mở hbmenu bằng cách giữ R khi mở game): app là Application -> dùng được.
//   - Applet mode (mở hbmenu từ Album): app là LibraryApplet -> dùng được từ 5.0.0.
//   - Loại khác (overlay, system applet...) -> Unsupported.
// Sphaira gọi y hệt ở cả hai chế độ và KHÔNG tự thoát sau khi gọi: hệ thống tự đóng app hiện tại
// rồi mở game. UI của mình cũng làm vậy (không thoát, hiện "Đang mở game...").

namespace {

bool is_application(AppletType t) {
    return t == AppletType_Application || t == AppletType_SystemApplication;
}

}  // namespace

LaunchResult launcher_launch(u64 title_id) {
    // Kiểm tra lại ngay trước khi mở: game có thể vừa bị archive, hoặc thẻ vừa bị rút.
    if (!games_is_launchable(title_id)) {
        std::printf("[launcher] %016" PRIX64 " khong con choi duoc\n", title_id);
        return LaunchResult::NotInstalled;
    }

    const AppletType type = appletGetAppletType();
    const bool can = is_application(type) || (type == AppletType_LibraryApplet && hosversionAtLeast(5, 0, 0));
    if (!can) {
        std::printf("[launcher] applet type %d khong ho tro mo game\n", static_cast<int>(type));
        return LaunchResult::Unsupported;
    }

    // TODO(verify): applet mode khi đang có game khác tạm dừng: hệ thống báo lỗi, hỏi đóng game cũ,
    // hay mở luôn? Hiện tại cứ gọi; lỗi thì trả Failed kèm lời khuyên đóng game đang tạm dừng.
    // TODO(verify): title takeover khi title_id trùng game đang bị chiếm (game chứa hbmenu).
    const Result rc = appletRequestLaunchApplication(title_id, nullptr);
    if (R_FAILED(rc)) {
        std::printf("[launcher] appletRequestLaunchApplication %016" PRIX64 " loi 0x%x (module %u, desc %u)\n",
                    title_id, rc, R_MODULE(rc), R_DESCRIPTION(rc));
        return LaunchResult::Failed;
    }
    std::printf("[launcher] da gui yeu cau mo %016" PRIX64 "\n", title_id);
    return LaunchResult::Ok;
}

const char* launcher_error_text(LaunchResult r) {
    switch (r) {
    case LaunchResult::Ok: return "Đang mở game...";
    case LaunchResult::NotInstalled: return "Game không còn chơi được (đã xóa, đã archive hoặc chưa cắm thẻ). Bấm B để làm mới.";
    case LaunchResult::Unsupported: return "Chế độ chạy hiện tại không mở được game. Mở hbmenu bằng cách giữ R khi mở một game.";
    case LaunchResult::Failed: return "Mở game thất bại. Nếu đang có game tạm dừng, hãy đóng game đó rồi thử lại.";
    }
    return "";
}

bool launcher_is_applet_with_suspended_app() {
    if (is_application(appletGetAppletType())) return false;
    if (R_FAILED(pmdmntInitialize())) return false;
    u64 pid = 0;
    const bool suspended = R_SUCCEEDED(pmdmntGetApplicationProcessId(&pid));
    pmdmntExit();
    return suspended;
}
