#pragma once
#include <switch.h>

enum class LaunchResult { Ok, NotInstalled, Unsupported, Failed };

// Mở game theo title ID. Không được treo khi thất bại: trả mã lỗi để UI thông báo.
// TODO(verify): chưa biết API chính xác. Đọc Sphaira / nx-hbmenu trên GitHub trước khi làm.
LaunchResult launcher_launch(u64 title_id);
const char* launcher_error_text(LaunchResult r);
