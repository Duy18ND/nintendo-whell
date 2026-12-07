#include <switch.h>
#include "ui.h"

// Khung tối thiểu. Thứ tự khởi tạo/giải phóng xem ARCHITECTURE.md mục 4.
int main(int, char**) {
    socketInitializeDefault();
    nxlinkStdio();   // log qua nxlink -s (chỉ phục vụ phát triển)

    App app;
    if (app.init()) {
        app.run();
    }
    app.shutdown();

    socketExit();
    return 0;
}
