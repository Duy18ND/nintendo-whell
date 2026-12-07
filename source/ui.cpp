#include "ui.h"
#include "launcher.h"
#include "rumble.h"
#include "sound.h"

#include <SDL2/SDL_image.h>
#include <algorithm>
#include <cinttypes>
#include <cmath>
#include <cstdio>
#include <sys/stat.h>

// Điều phối màn hình (mức chức năng). Làm đẹp theo DESIGN-UI.md ở task 5.
//   FolderSelect --A--> Wheel --(dừng)--> Result --A--> mở game
//        | Y              | B                | B -> Wheel
//        v                v
//      Assign        FolderSelect
// X: quét lại game (trừ lúc đang quay). +: thoát.

namespace {

constexpr int kScreenW = 1280;
constexpr int kScreenH = 720;
constexpr int kIconSize = 128;
constexpr int kFontSize = 22;
constexpr int kHeaderH = 64;
constexpr int kFooterH = 50;
constexpr size_t kTextCacheMax = 300;
constexpr Uint64 kLaunchWaitMs = 8000;  // chờ hệ thống mở game trước khi gợi ý cách khác

constexpr SDL_Color kBg{12, 16, 24, 255};
constexpr SDL_Color kWhite{235, 238, 245, 255};
constexpr SDL_Color kDim{140, 148, 165, 255};
constexpr SDL_Color kAccent{0, 200, 230, 255};
constexpr SDL_Color kError{255, 120, 110, 255};

// Hàng đầu tiên hiển thị để mục đang chọn luôn nằm trong khung (cuộn giữa).
int first_visible(int sel, int count, int rows) {
    if (count <= rows) return 0;
    return std::clamp(sel - rows / 2, 0, count - rows);
}

std::string trim(const std::string& s) {
    const char* ws = " \t\r\n";
    const size_t a = s.find_first_not_of(ws);
    if (a == std::string::npos) return {};
    const size_t b = s.find_last_not_of(ws);
    return s.substr(a, b - a + 1);
}

bool file_exists(const char* path) {
    struct stat st;
    return stat(path, &st) == 0;
}

}  // namespace

// ---------------------------------------------------------------------------
// Khởi tạo / vòng lặp / giải phóng

bool App::init() {
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    padInitializeDefault(&pad_);
    if (!rumble_init()) std::printf("[ui] khong co rung, van chay tiep\n");

    if (SDL_Init(SDL_INIT_VIDEO) < 0) {
        std::printf("[ui] SDL_Init loi: %s\n", SDL_GetError());
        return false;
    }
    if ((IMG_Init(IMG_INIT_JPG) & IMG_INIT_JPG) == 0) {
        std::printf("[ui] IMG_Init JPG loi: %s\n", IMG_GetError());
    }
    // Applet mode + có game tạm dừng: audren (SDL audio dùng audren) có thể gây fatal. Sphaira issue #92.
    if (launcher_is_applet_with_suspended_app()) {
        status_ = "Tắt âm thanh vì đang có game tạm dừng";
    } else if (!sound_init()) {
        std::printf("[ui] khong co am thanh, van chay tiep\n");
    }
    if (TTF_Init() < 0) {
        std::printf("[ui] TTF_Init loi: %s\n", TTF_GetError());
        return false;
    }

    window_ = SDL_CreateWindow("Game Wheel", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, kScreenW, kScreenH,
                               SDL_WINDOW_SHOWN);
    if (!window_) return false;
    renderer_ = SDL_CreateRenderer(window_, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!renderer_) return false;
    SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);

    // Font hệ thống (shared font). Task 5 sẽ thay bằng font trong romfs có đủ glyph tiếng Việt.
    // TODO(verify): PlSharedFontType_Standard có đủ dấu tiếng Việt hay không.
    if (R_SUCCEEDED(plInitialize(PlServiceType_User))) {
        pl_ready_ = true;
        PlFontData fd{};
        if (R_SUCCEEDED(plGetSharedFontByType(&fd, PlSharedFontType_Standard)) && fd.address) {
            SDL_RWops* rw = SDL_RWFromConstMem(fd.address, static_cast<int>(fd.size));
            if (rw) font_ = TTF_OpenFontRW(rw, 1, kFontSize);
        }
    }
    if (!font_) {
        std::printf("[ui] khong nap duoc font he thong\n");
        return false;
    }

    if (!folders_load(store_) && file_exists("sdmc:/switch/wheel/folders.json")) {
        status_ = "folders.json bị hỏng: dùng danh sách trống (bản cũ lưu thành .bak khi ghi)";
    }

    games_ready_ = games_init();
    if (!games_ready_) status_ = "Không khởi tạo được dịch vụ ns";
    refresh_games();
    return true;
}

void App::run() {
    Uint64 last = SDL_GetTicks64();
    while (running_ && appletMainLoop()) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_QUIT) running_ = false;
        }
        Uint64 now = SDL_GetTicks64();
        double dt = static_cast<double>(now - last) / 1000.0;
        last = now;

        handle_input();
        update(dt);
        render();
    }
}

void App::shutdown() {
    wheel_.set_items({});  // giải phóng texture tên của dải trước khi hủy renderer
    clear_text_cache();
    games_free_textures(games_);
    if (font_) {
        TTF_CloseFont(font_);
        font_ = nullptr;
    }
    if (pl_ready_) {
        plExit();
        pl_ready_ = false;
    }
    if (renderer_) {
        SDL_DestroyRenderer(renderer_);
        renderer_ = nullptr;
    }
    if (window_) {
        SDL_DestroyWindow(window_);
        window_ = nullptr;
    }
    rumble_exit();
    sound_exit();
    TTF_Quit();
    IMG_Quit();
    SDL_Quit();
    if (games_ready_) {
        games_exit();
        games_ready_ = false;
    }
}

// ---------------------------------------------------------------------------
// Dữ liệu

void App::refresh_games() {
    if (!games_ready_) {
        rebuild_folder_list();
        return;
    }

    // Quét lần đầu có thể lâu (đọc control data từng game): vẽ thông báo trước.
    if (renderer_ && font_) {
        SDL_SetRenderDrawColor(renderer_, kBg.r, kBg.g, kBg.b, 255);
        SDL_RenderClear(renderer_);
        draw_text("Đang quét danh sách game...", 40, kScreenH / 2 - kFontSize, kWhite);
        SDL_RenderPresent(renderer_);
    }

    if (games_refresh(games_)) {
        char buf[64];
        std::snprintf(buf, sizeof(buf), "%zu game", games_.size());
        status_ = buf;
    } else {
        status_ = "Lỗi khi quét danh sách game";
    }
    // games_refresh gán lại vector: mọi GameEntry* cũ đã hỏng, phải lấy lại.
    rebuild_folder_list();
    reload_wheel_items();
    const int n = static_cast<int>(games_.size());
    assign_game_sel_ = n == 0 ? 0 : std::min(assign_game_sel_, n - 1);
}

void App::rebuild_folder_list() {
    const std::string keep = folder_sel_ < static_cast<int>(folder_names_.size()) ? folder_names_[folder_sel_] : "";
    folder_names_ = folders_names(store_, games_);
    folder_counts_.clear();
    for (const auto& name : folder_names_) folder_counts_.push_back(folders_resolve(store_, name, games_).size());

    folder_sel_ = 0;
    for (size_t i = 0; i < folder_names_.size(); ++i) {
        if (folder_names_[i] == keep) folder_sel_ = static_cast<int>(i);
    }

    folder_of_.clear();
    for (const auto& kv : store_.folders) {
        for (u64 id : kv.second) folder_of_[id] = kv.first;
    }
}

void App::reload_wheel_items() {
    if (spin_active_) return;  // không bao giờ đổi dải khi đang quay
    wheel_.set_items(current_folder_.empty() ? std::vector<GameEntry*>{}
                                             : folders_resolve(store_, current_folder_, games_));
}

void App::save_store() {
    if (!folders_save(store_)) status_ = "Không ghi được folders.json";
}

void App::enter_wheel(const std::string& folder) {
    current_folder_ = folder;
    result_error_.clear();
    spin_active_ = false;
    refresh_games();  // ARCHITECTURE: quét lại mỗi lần vào màn quay (gọi reload_wheel_items)
    screen_ = Screen::Wheel;
}

void App::enter_assign() {
    assign_focus_folders_ = false;
    assign_folder_sel_ = 0;
    pending_delete_.clear();
    screen_ = Screen::Assign;
}

bool App::ask_folder_name(std::string& out) {
    // TODO(verify): swkbd là library applet; khi app chạy ở applet mode (album) có thể không mở được.
    SwkbdConfig kbd;
    Result rc = swkbdCreate(&kbd, 0);
    if (R_FAILED(rc)) {
        std::printf("[ui] swkbdCreate loi 0x%x\n", rc);
        return false;
    }
    swkbdConfigMakePresetDefault(&kbd);
    swkbdConfigSetGuideText(&kbd, "Tên folder mới");
    swkbdConfigSetOkButtonText(&kbd, "Tạo");
    swkbdConfigSetStringLenMax(&kbd, 32);
    char buf[256] = {0};
    rc = swkbdShow(&kbd, buf, sizeof(buf));
    swkbdClose(&kbd);
    if (R_FAILED(rc)) return false;  // người dùng hủy cũng trả lỗi
    out = trim(buf);
    return !out.empty();
}

// ---------------------------------------------------------------------------
// Input

void App::handle_input() {
    padUpdate(&pad_);
    rumble_update(&pad_);
    const u64 down = padGetButtonsDown(&pad_);

    if (down & HidNpadButton_Plus) {
        running_ = false;
        return;
    }
    if (spin_active_) return;  // đang quay: khóa mọi nút (trừ +)
    if (launching_) {
        // Đã gửi lệnh mở game: khóa nút. Sau kLaunchWaitMs mà app vẫn chạy thì cho B quay lại.
        if (SDL_GetTicks64() - launch_started_ms_ >= kLaunchWaitMs && (down & HidNpadButton_B)) {
            launching_ = false;
            result_error_.clear();
            screen_ = Screen::Wheel;
        }
        return;
    }

    if ((down & HidNpadButton_X) && screen_ != Screen::Result) {
        refresh_games();
        return;
    }

    switch (screen_) {
    case Screen::FolderSelect: input_folder_select(down); break;
    case Screen::Wheel: input_wheel(down); break;
    case Screen::Result: input_result(down); break;
    case Screen::Assign: input_assign(down); break;
    }
}

void App::input_folder_select(u64 down) {
    const int n = static_cast<int>(folder_names_.size());
    if (down & HidNpadButton_AnyDown) {
        folder_sel_ = std::min(folder_sel_ + 1, std::max(n - 1, 0));
        pending_delete_.clear();
    }
    if (down & HidNpadButton_AnyUp) {
        folder_sel_ = std::max(folder_sel_ - 1, 0);
        pending_delete_.clear();
    }
    if (down & HidNpadButton_Y) {
        enter_assign();
        return;
    }
    if (n == 0) return;
    const std::string& name = folder_names_[folder_sel_];

    if (down & HidNpadButton_A) {
        pending_delete_.clear();
        enter_wheel(name);
    } else if ((down & HidNpadButton_Minus) && name != kUnassigned) {
        if (pending_delete_ == name) {
            store_.folders.erase(name);  // game trong đó về "Chưa phân loại"
            save_store();
            pending_delete_.clear();
            status_ = "Đã xóa folder " + name;
            rebuild_folder_list();
        } else {
            pending_delete_ = name;
        }
    }
}

void App::input_wheel(u64 down) {
    if (down & HidNpadButton_A) {
        spin_active_ = wheel_.spin();
    } else if (down & HidNpadButton_B) {
        rebuild_folder_list();
        screen_ = Screen::FolderSelect;
    }
}

void App::input_result(u64 down) {
    if (down & HidNpadButton_A) {
        if (GameEntry* g = wheel_.winner()) {
            rumble_exit();  // không để tay cầm rung dở khi hệ thống chuyển sang game
            const LaunchResult lr = launcher_launch(g->title_id);
            result_error_ = launcher_error_text(lr);
            if (lr == LaunchResult::Ok) {
                // Không tự thoát (giống Sphaira): hệ thống sẽ đóng app rồi mở game.
                // Thoát tự ý ở title takeover sẽ quay về hbloader/hbmenu, có thể tranh chấp với lệnh mở game.
                launching_ = true;
                launch_started_ms_ = SDL_GetTicks64();
            } else if (lr == LaunchResult::NotInstalled) {
                // Danh sách đã cũ. Không quét ở đây (set_items sẽ xóa winner đang hiển thị): quét khi bấm B.
                needs_refresh_ = true;
            }
        }
    } else if (down & HidNpadButton_B) {
        result_error_.clear();
        screen_ = Screen::Wheel;
        if (needs_refresh_) {
            needs_refresh_ = false;
            refresh_games();
        }
    }
}

void App::input_assign(u64 down) {
    const int games_n = static_cast<int>(games_.size());
    const int folders_n = static_cast<int>(store_.folders.size());
    const int options_n = folders_n + 2;  // folder thật + "Chưa phân loại" + "Tạo folder mới"

    if (down & HidNpadButton_B) {
        rebuild_folder_list();
        screen_ = Screen::FolderSelect;
        return;
    }
    if (down & HidNpadButton_AnyRight) assign_focus_folders_ = true;
    if (down & HidNpadButton_AnyLeft) assign_focus_folders_ = false;

    int& sel = assign_focus_folders_ ? assign_folder_sel_ : assign_game_sel_;
    const int count = assign_focus_folders_ ? options_n : games_n;
    if (down & HidNpadButton_AnyDown) sel = std::min(sel + 1, std::max(count - 1, 0));
    if (down & HidNpadButton_AnyUp) sel = std::max(sel - 1, 0);
    if (down & HidNpadButton_R) sel = std::min(sel + 8, std::max(count - 1, 0));  // trang
    if (down & HidNpadButton_L) sel = std::max(sel - 8, 0);

    if (!(down & HidNpadButton_A)) return;
    if (!assign_focus_folders_) {
        assign_focus_folders_ = true;  // chọn game xong thì sang cột folder
        return;
    }

    if (assign_folder_sel_ == folders_n + 1) {  // Tạo folder mới
        std::string name;
        if (!ask_folder_name(name)) return;
        if (name == kUnassigned) {
            status_ = "Tên này dành cho folder ảo, chọn tên khác";
            return;
        }
        store_.folders[name];  // tạo folder rỗng nếu chưa có
        save_store();
        rebuild_folder_list();
        int i = 0;
        for (const auto& kv : store_.folders) {
            if (kv.first == name) assign_folder_sel_ = i;
            ++i;
        }
        status_ = "Đã tạo folder " + name;
        return;
    }

    if (games_n == 0) return;
    GameEntry& g = games_[assign_game_sel_];
    std::string target = kUnassigned;
    if (assign_folder_sel_ < folders_n) {
        auto it = store_.folders.begin();
        std::advance(it, assign_folder_sel_);
        target = it->first;
    }
    folders_assign(store_, g.title_id, target);
    save_store();
    rebuild_folder_list();
    status_ = "Đã chuyển " + g.name + " vào " + target;
    // Gán xong quay lại cột game, xuống game tiếp theo cho nhanh khi gán nhiều game.
    assign_focus_folders_ = false;
    assign_game_sel_ = std::min(assign_game_sel_ + 1, games_n - 1);
}

// ---------------------------------------------------------------------------
// Update / render

void App::update(double dt) {
    if (screen_ == Screen::Wheel || screen_ == Screen::Result) {
        wheel_.update(dt);
        if (spin_active_ && wheel_.finished()) {
            spin_active_ = false;
            result_error_.clear();
            screen_ = Screen::Result;
        }
    }
}

void App::render() {
    SDL_SetRenderDrawColor(renderer_, kBg.r, kBg.g, kBg.b, 255);
    SDL_RenderClear(renderer_);
    switch (screen_) {
    case Screen::FolderSelect: render_folder_select(); break;
    case Screen::Wheel: render_wheel(); break;
    case Screen::Result: render_result(); break;
    case Screen::Assign: render_assign(); break;
    }
    SDL_RenderPresent(renderer_);
    if (text_cache_.size() > kTextCacheMax) clear_text_cache();
}

void App::render_folder_select() {
    draw_header("Chọn folder");

    if (folder_names_.empty()) {
        draw_text(games_.empty() ? "Không tìm thấy game nào" : "Chưa có folder nào. Bấm Y để tạo và gán game.",
                  80, kScreenH / 2 - kFontSize, kDim);
    }

    constexpr int kRowH = 56;
    constexpr int kTop = kHeaderH + 20;
    const int rows = (kScreenH - kFooterH - kTop - 10) / kRowH;
    const int n = static_cast<int>(folder_names_.size());
    const int first = first_visible(folder_sel_, n, rows);
    for (int i = first; i < std::min(n, first + rows); ++i) {
        const int y = kTop + (i - first) * kRowH;
        const bool sel = i == folder_sel_;
        SDL_Rect row{300, y, 680, kRowH - 8};
        SDL_SetRenderDrawColor(renderer_, sel ? 34 : 22, sel ? 44 : 28, sel ? 62 : 40, 255);
        SDL_RenderFillRect(renderer_, &row);
        if (sel) {
            SDL_SetRenderDrawColor(renderer_, kAccent.r, kAccent.g, kAccent.b, 255);
            SDL_RenderDrawRect(renderer_, &row);
        }
        draw_text(folder_names_[i], row.x + 20, y + 10, sel ? kWhite : kDim, 480);
        char buf[32];
        std::snprintf(buf, sizeof(buf), "%zu game", folder_counts_[i]);
        draw_text(buf, row.x + row.w - 130, y + 10, kDim);
    }

    if (!pending_delete_.empty()) {
        draw_text("Bấm - lần nữa để xóa \"" + pending_delete_ + "\" (game sẽ về Chưa phân loại)", 40,
                  kScreenH - kFooterH - 34, kError);
    }
    draw_footer("A Chọn    Y Gán game    - Xóa folder    X Làm mới    + Thoát");
}

void App::render_wheel() {
    draw_header(current_folder_);
    wheel_.render(renderer_, font_);
    draw_footer(spin_active_ ? "Đang quay..." : "A Quay    B Quay lại    X Làm mới    + Thoát");
}

void App::render_result() {
    wheel_.render(renderer_, font_);

    // Nền mờ phía sau thẻ trúng.
    SDL_SetRenderDrawColor(renderer_, 0, 0, 0, 170);
    SDL_Rect full{0, 0, kScreenW, kScreenH};
    SDL_RenderFillRect(renderer_, &full);

    GameEntry* g = wheel_.winner();
    if (!g) return;

    // Thẻ trúng phóng to ~1.3x, viền sáng nhấp nháy nhẹ.
    const int cw = 260, ch = 300;
    SDL_Rect card{(kScreenW - cw) / 2, 150, cw, ch};
    SDL_SetRenderDrawColor(renderer_, 30, 36, 50, 255);
    SDL_RenderFillRect(renderer_, &card);
    const double pulse = 0.65 + 0.35 * std::sin(static_cast<double>(SDL_GetTicks64()) / 1000.0 * 4.0);
    SDL_SetRenderDrawColor(renderer_, kAccent.r, kAccent.g, kAccent.b, static_cast<Uint8>(255 * pulse));
    for (int i = 0; i < 3; ++i) {
        SDL_Rect b{card.x - i, card.y - i, card.w + 2 * i, card.h + 2 * i};
        SDL_RenderDrawRect(renderer_, &b);
    }
    const int is = 166;  // 128 * 1.3
    SDL_Rect icon{card.x + (cw - is) / 2, card.y + 24, is, is};
    games_ensure_texture(renderer_, *g, kIconSize);
    if (g->icon) {
        SDL_RenderCopy(renderer_, g->icon, nullptr, &icon);
    } else {
        SDL_SetRenderDrawColor(renderer_, 44, 52, 70, 255);
        SDL_RenderFillRect(renderer_, &icon);
    }

    // Tên game lớn bên dưới (task 5 đổi sang font cỡ lớn).
    if (font_ && !g->name.empty()) {
        if (SDL_Surface* s = TTF_RenderUTF8_Blended_Wrapped(font_, g->name.c_str(), kWhite, 900)) {
            SDL_Texture* t = SDL_CreateTextureFromSurface(renderer_, s);
            SDL_Rect dst{(kScreenW - s->w) / 2, card.y + ch + 24, s->w, s->h};
            SDL_FreeSurface(s);
            if (t) {
                SDL_RenderCopy(renderer_, t, nullptr, &dst);
                SDL_DestroyTexture(t);
            }
        }
    }
    if (!result_error_.empty()) draw_text(result_error_, 40, card.y + ch + 90, launching_ ? kAccent : kError, 1200);

    if (launching_) {
        const bool waited = SDL_GetTicks64() - launch_started_ms_ >= kLaunchWaitMs;
        if (waited) {
            draw_text("Game chưa mở? Bấm HOME rồi mở game từ màn hình chính, hoặc B để quay lại.", 40,
                      card.y + ch + 130, kDim);
        }
        draw_footer(waited ? "B Quay lại    + Thoát" : "Đang mở game...");
    } else {
        draw_footer("A Mở game    B Quay lại    + Thoát");
    }
}

void App::render_assign() {
    draw_header("Gán game vào folder");

    constexpr int kTop = kHeaderH + 16;
    constexpr int kRowH = 60;
    const int rows = (kScreenH - kFooterH - kTop - 10) / kRowH;

    // Cột trái: game (icon nhỏ + tên + folder hiện tại)
    const int gn = static_cast<int>(games_.size());
    if (gn == 0) draw_text("Không tìm thấy game nào", 40, kTop + 10, kDim);
    const int gfirst = first_visible(assign_game_sel_, gn, rows);
    int loads = 0;
    for (int i = gfirst; i < std::min(gn, gfirst + rows); ++i) {
        GameEntry& g = games_[i];
        const int y = kTop + (i - gfirst) * kRowH;
        const bool sel = i == assign_game_sel_;
        SDL_Rect row{30, y, 720, kRowH - 6};
        SDL_SetRenderDrawColor(renderer_, sel ? 34 : 18, sel ? 44 : 23, sel ? 62 : 34, 255);
        SDL_RenderFillRect(renderer_, &row);
        if (sel) {
            const SDL_Color c = assign_focus_folders_ ? kDim : kAccent;
            SDL_SetRenderDrawColor(renderer_, c.r, c.g, c.b, 255);
            SDL_RenderDrawRect(renderer_, &row);
        }
        SDL_Rect icon{row.x + 4, y + 3, 48, 48};
        if (!g.icon && loads < 3) {
            ++loads;
            games_ensure_texture(renderer_, g, kIconSize);
        }
        if (g.icon) {
            SDL_RenderCopy(renderer_, g.icon, nullptr, &icon);
        } else {
            SDL_SetRenderDrawColor(renderer_, 44, 52, 70, 255);
            SDL_RenderFillRect(renderer_, &icon);
        }
        draw_text(g.name, icon.x + 60, y + 4, sel ? kWhite : kDim, 420);
        auto it = folder_of_.find(g.title_id);
        draw_text(it != folder_of_.end() ? it->second : std::string(kUnassigned), row.x + 500, y + 4, kDim, 210);
    }

    // Cột phải: folder đích
    std::vector<std::string> options;
    for (const auto& kv : store_.folders) options.push_back(kv.first);
    options.push_back(std::string(kUnassigned) + " (bỏ khỏi folder)");
    options.push_back("+ Tạo folder mới");
    const int on = static_cast<int>(options.size());
    const int ofirst = first_visible(assign_folder_sel_, on, rows);
    for (int i = ofirst; i < std::min(on, ofirst + rows); ++i) {
        const int y = kTop + (i - ofirst) * kRowH;
        const bool sel = i == assign_folder_sel_;
        SDL_Rect row{780, y, 470, kRowH - 6};
        SDL_SetRenderDrawColor(renderer_, sel ? 34 : 18, sel ? 44 : 23, sel ? 62 : 34, 255);
        SDL_RenderFillRect(renderer_, &row);
        if (sel) {
            const SDL_Color c = assign_focus_folders_ ? kAccent : kDim;
            SDL_SetRenderDrawColor(renderer_, c.r, c.g, c.b, 255);
            SDL_RenderDrawRect(renderer_, &row);
        }
        draw_text(options[i], row.x + 16, y + 14, sel && assign_focus_folders_ ? kWhite : kDim, 440);
    }

    draw_footer(assign_focus_folders_ ? "A Gán vào folder    Trái: danh sách game    B Quay lại    X Làm mới"
                                      : "A hoặc Phải: chọn folder    L/R Trang    B Quay lại    X Làm mới");
}

// ---------------------------------------------------------------------------
// Vẽ chung

void App::draw_text(const std::string& text, int x, int y, SDL_Color color, int max_w) {
    if (!font_ || text.empty()) return;
    std::string key = text;
    key += '\x01';
    key += static_cast<char>(color.r);
    key += static_cast<char>(color.g);
    key += static_cast<char>(color.b);
    SDL_Texture* t = nullptr;
    auto it = text_cache_.find(key);
    if (it != text_cache_.end()) {
        t = it->second;
    } else {
        if (SDL_Surface* s = TTF_RenderUTF8_Blended(font_, text.c_str(), color)) {
            t = SDL_CreateTextureFromSurface(renderer_, s);
            SDL_FreeSurface(s);
        }
        text_cache_[key] = t;
    }
    if (!t) return;
    int w = 0, h = 0;
    SDL_QueryTexture(t, nullptr, nullptr, &w, &h);
    const int dw = max_w > 0 ? std::min(w, max_w) : w;  // cắt chữ dài
    SDL_Rect src{0, 0, dw, h};
    SDL_Rect dst{x, y, dw, h};
    SDL_RenderCopy(renderer_, t, &src, &dst);
}

void App::draw_header(const std::string& title) {
    draw_text(title, 40, 20, kWhite, 800);
    if (!status_.empty()) draw_text(status_, 860, 24, kDim, 400);
}

void App::draw_footer(const char* hints) {
    SDL_SetRenderDrawColor(renderer_, 20, 26, 38, 255);
    SDL_Rect bar{0, kScreenH - kFooterH, kScreenW, kFooterH};
    SDL_RenderFillRect(renderer_, &bar);
    draw_text(hints, 40, kScreenH - kFooterH + (kFooterH - kFontSize) / 2 - 2, kDim);
}

void App::clear_text_cache() {
    for (auto& kv : text_cache_) {
        if (kv.second) SDL_DestroyTexture(kv.second);
    }
    text_cache_.clear();
}
