#pragma once
#include <switch.h>

enum class LaunchResult { Ok, NotInstalled, Unsupported, Failed };

// Mở game theo title ID. Không bao giờ treo: trả mã lỗi để UI thông báo.
// Ok nghĩa là hệ thống ĐÃ NHẬN yêu cầu; game mở sau khi hệ thống đóng app này.
// Cách làm giống Sphaira (ui/menus/game_menu.cpp LaunchEntry): kiểm tra lại game còn chơi được,
// rồi appletRequestLaunchApplication(title_id, nullptr). Chi tiết ở STATUS.md.
LaunchResult launcher_launch(u64 title_id);
const char* launcher_error_text(LaunchResult r);

// true nếu app đang chạy ở applet mode (mở từ Album) VÀ có game đang tạm dừng ở nền.
// Khi đó không được khởi tạo âm thanh (audren có thể gây fatal, Sphaira issue #92),
// và mở game khác có thể bị hệ thống từ chối.
bool launcher_is_applet_with_suspended_app();
