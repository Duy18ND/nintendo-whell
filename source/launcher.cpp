#include "launcher.h"

// Stub (lượt 1). Triển khai ở giai đoạn 4 (Opus). KHÔNG đoán API.

LaunchResult launcher_launch(u64) { return LaunchResult::Unsupported; }

const char* launcher_error_text(LaunchResult r) {
    switch (r) {
        case LaunchResult::Ok: return "OK";
        case LaunchResult::NotInstalled: return "Game chua duoc cai dat";
        case LaunchResult::Unsupported: return "Chua ho tro mo game";
        case LaunchResult::Failed: return "Mo game that bai";
    }
    return "";
}
