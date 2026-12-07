#include "ui.h"
#include "launcher.h"
#include "sound.h"

#include <SDL2/SDL_image.h>
#include <algorithm>
#include <cinttypes>
#include <cmath>
#include <cstdio>

// Task 1: khởi tạo SDL + font hệ thống, màn hình lưới tạm để kiểm tra dữ liệu game.
// Màn hình FolderSelect / Wheel / Result / Assign làm ở task 2-3, làm đẹp ở task 5.

namespace {

constexpr int kScreenW = 1280;
constexpr int kScreenH = 720;
constexpr int kIconSize = 128;
constexpr int kFontSize = 22;

// Lưới tạm
constexpr int kGridCols = 6;
constexpr int kCellW = 200;
constexpr int kCellH = 195;
constexpr int kGridTop = 70;
constexpr int kGridRows = 3;
constexpr int kGridLeft = (kScreenW - kGridCols * kCellW) / 2;
constexpr int kMaxTextureLoadsPerFrame = 4;  // tránh giật khi cuộn nhanh

constexpr SDL_Color kWhite{235, 238, 245, 255};
constexpr SDL_Color kDim{140, 148, 165, 255};
constexpr SDL_Color kAccent{0, 200, 230, 255};

}  // namespace

bool App::init() {
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    padInitializeDefault(&pad_);

    if (SDL_Init(SDL_INIT_VIDEO) < 0) {
        std::printf("[ui] SDL_Init loi: %s\n", SDL_GetError());
        return false;
    }
    if ((IMG_Init(IMG_INIT_JPG) & IMG_INIT_JPG) == 0) {
        std::printf("[ui] IMG_Init JPG loi: %s\n", IMG_GetError());
    }
    if (!sound_init()) std::printf("[ui] khong co am thanh, van chay tiep\n");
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
    clear_name_cache();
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
    sound_exit();
    TTF_Quit();
    IMG_Quit();
    SDL_Quit();
    if (games_ready_) {
        games_exit();
        games_ready_ = false;
    }
}

void App::refresh_games() {
    if (!games_ready_) return;

    // Quét lần đầu có thể lâu (đọc control data từng game): vẽ thông báo trước.
    if (renderer_ && font_) {
        SDL_SetRenderDrawColor(renderer_, 12, 16, 24, 255);
        SDL_RenderClear(renderer_);
        draw_text("Đang quét danh sách game...", 40, kScreenH / 2 - kFontSize, kWhite);
        SDL_RenderPresent(renderer_);
    }

    // Quét lại làm vector game đổi chỗ: mọi GameEntry* cũ (wheel, folder) phải lấy lại sau bước này.
    clear_name_cache();
    if (games_refresh(games_)) {
        char buf[64];
        std::snprintf(buf, sizeof(buf), "%zu game", games_.size());
        status_ = buf;
    } else {
        status_ = "Lỗi khi quét danh sách game";
    }
    if (games_.empty()) grid_sel_ = 0;
    else grid_sel_ = std::min(grid_sel_, static_cast<int>(games_.size()) - 1);
    reload_wheel_items();  // con trỏ GameEntry* cũ đã hỏng sau khi quét
}

void App::reload_wheel_items() {
    // TODO(task 3): chỉ lấy game của folder đang chọn qua folders_resolve.
    std::vector<GameEntry*> items;
    items.reserve(games_.size());
    for (auto& g : games_) items.push_back(&g);
    wheel_.set_items(std::move(items));
}

void App::enter_wheel() {
    refresh_games();  // ARCHITECTURE: quét lại mỗi lần vào màn quay
    result_error_.clear();
    spin_active_ = false;
    screen_ = Screen::Wheel;
}

void App::handle_input() {
    padUpdate(&pad_);
    const u64 down = padGetButtonsDown(&pad_);

    if (down & HidNpadButton_Plus) {
        running_ = false;
        return;
    }

    switch (screen_) {
    case Screen::Wheel:
        if (spin_active_) return;  // đang quay: bỏ qua mọi nút (trừ +)
        if (down & HidNpadButton_A) {
            spin_active_ = wheel_.spin();
        } else if (down & HidNpadButton_B) {
            screen_ = Screen::FolderSelect;
        } else if (down & HidNpadButton_X) {
            refresh_games();
        }
        return;

    case Screen::Result:
        if (down & HidNpadButton_A) {
            if (GameEntry* g = wheel_.winner()) {
                const LaunchResult lr = launcher_launch(g->title_id);
                if (lr == LaunchResult::Ok) running_ = false;  // TODO(task 4): xác nhận hành vi sau khi launch
                else result_error_ = launcher_error_text(lr);
            }
        } else if (down & HidNpadButton_B) {
            result_error_.clear();
            screen_ = Screen::Wheel;
        }
        return;

    case Screen::FolderSelect:
    case Screen::Assign:
        break;
    }

    // Lưới tạm (FolderSelect tạm thời)
    if (down & HidNpadButton_X) {
        refresh_games();
        return;
    }
    if (down & HidNpadButton_A) {
        enter_wheel();
        return;
    }

    const int n = static_cast<int>(games_.size());
    if (n == 0) return;
    if (down & HidNpadButton_AnyRight) grid_sel_ = std::min(grid_sel_ + 1, n - 1);
    if (down & HidNpadButton_AnyLeft) grid_sel_ = std::max(grid_sel_ - 1, 0);
    if (down & HidNpadButton_AnyDown) grid_sel_ = std::min(grid_sel_ + kGridCols, n - 1);
    if (down & HidNpadButton_AnyUp) grid_sel_ = std::max(grid_sel_ - kGridCols, 0);
}

void App::update(double dt) {
    if (screen_ == Screen::Wheel || screen_ == Screen::Result) {
        wheel_.update(dt);
        if (spin_active_ && wheel_.finished()) {
            spin_active_ = false;
            result_error_.clear();
            screen_ = Screen::Result;
        }
        return;
    }
    const int row = grid_sel_ / kGridCols;
    if (row < grid_scroll_row_) grid_scroll_row_ = row;
    if (row >= grid_scroll_row_ + kGridRows) grid_scroll_row_ = row - kGridRows + 1;
}

void App::render() {
    SDL_SetRenderDrawColor(renderer_, 12, 16, 24, 255);
    SDL_RenderClear(renderer_);
    switch (screen_) {
    case Screen::Wheel:
        draw_text("Vòng quay", 40, 20, kWhite);
        if (!status_.empty()) draw_text(status_, 900, 20, kDim);
        wheel_.render(renderer_, font_);
        draw_footer(spin_active_ ? "Đang quay..." : "A Quay    B Quay lại    X Làm mới    + Thoát");
        break;
    case Screen::Result:
        render_result();
        break;
    case Screen::FolderSelect:
    case Screen::Assign:
        render_debug_grid();
        break;
    }
    SDL_RenderPresent(renderer_);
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
    if (!result_error_.empty()) draw_text(result_error_, 40, card.y + ch + 90, SDL_Color{255, 120, 110, 255});

    draw_footer("A Mở game    B Quay lại    + Thoát");
}

void App::render_debug_grid() {
    draw_text("Game Wheel (lưới kiểm tra dữ liệu)", 40, 20, kWhite);
    if (!status_.empty()) draw_text(status_, 900, 20, kDim);

    if (games_.empty()) {
        draw_text("Không tìm thấy game nào", 40, kScreenH / 2 - kFontSize, kDim);
    }

    int loads = 0;
    const int first = grid_scroll_row_ * kGridCols;
    const int last = std::min(static_cast<int>(games_.size()), first + kGridRows * kGridCols);
    for (int i = first; i < last; ++i) {
        GameEntry& g = games_[i];
        const int col = (i - first) % kGridCols;
        const int row = (i - first) / kGridCols;
        const int cx = kGridLeft + col * kCellW;
        const int cy = kGridTop + row * kCellH;

        if (i == grid_sel_) {
            SDL_SetRenderDrawColor(renderer_, kAccent.r, kAccent.g, kAccent.b, 255);
            SDL_Rect sel{cx + 4, cy, kCellW - 8, kCellH - 6};
            SDL_RenderDrawRect(renderer_, &sel);
        }

        SDL_Rect icon{cx + (kCellW - kIconSize) / 2, cy + 8, kIconSize, kIconSize};
        if (!g.icon && loads < kMaxTextureLoadsPerFrame) {
            ++loads;
            games_ensure_texture(renderer_, g, kIconSize);
        }
        if (g.icon) {
            SDL_RenderCopy(renderer_, g.icon, nullptr, &icon);
        } else {
            SDL_SetRenderDrawColor(renderer_, 40, 46, 60, 255);
            SDL_RenderFillRect(renderer_, &icon);
        }

        if (SDL_Texture* t = name_texture(g, kCellW - 16)) {
            int w = 0, h = 0;
            SDL_QueryTexture(t, nullptr, nullptr, &w, &h);
            const int max_h = TTF_FontLineSkip(font_) * 2;  // tối đa 2 dòng
            SDL_Rect src{0, 0, w, std::min(h, max_h)};
            SDL_Rect dst{cx + (kCellW - w) / 2, icon.y + kIconSize + 4, w, src.h};
            SDL_RenderCopy(renderer_, t, &src, &dst);
        }
    }

    if (!games_.empty() && grid_sel_ < static_cast<int>(games_.size())) {
        const GameEntry& g = games_[grid_sel_];
        char buf[96];
        std::snprintf(buf, sizeof(buf), "ID %016" PRIX64 "  v%u", g.title_id, g.version);
        draw_text(buf, 40, kGridTop + kGridRows * kCellH + 2, kDim);
    }

    draw_footer("A Vòng quay    X Làm mới    + Thoát");
}

void App::draw_text(const std::string& text, int x, int y, SDL_Color color) {
    if (!font_ || text.empty()) return;
    SDL_Surface* s = TTF_RenderUTF8_Blended(font_, text.c_str(), color);
    if (!s) return;
    SDL_Texture* t = SDL_CreateTextureFromSurface(renderer_, s);
    SDL_Rect dst{x, y, s->w, s->h};
    SDL_FreeSurface(s);
    if (!t) return;
    SDL_RenderCopy(renderer_, t, nullptr, &dst);
    SDL_DestroyTexture(t);
}

void App::draw_footer(const char* hints) {
    SDL_SetRenderDrawColor(renderer_, 20, 26, 38, 255);
    SDL_Rect bar{0, kScreenH - 50, kScreenW, 50};
    SDL_RenderFillRect(renderer_, &bar);
    draw_text(hints, 40, kScreenH - 50 + (50 - kFontSize) / 2 - 2, kDim);
}

SDL_Texture* App::name_texture(const GameEntry& g, int wrap_width) {
    auto it = name_cache_.find(g.title_id);
    if (it != name_cache_.end()) return it->second;
    SDL_Texture* t = nullptr;
    if (font_ && !g.name.empty()) {
        if (SDL_Surface* s = TTF_RenderUTF8_Blended_Wrapped(font_, g.name.c_str(), kWhite,
                                                            static_cast<Uint32>(wrap_width))) {
            t = SDL_CreateTextureFromSurface(renderer_, s);
            SDL_FreeSurface(s);
        }
    }
    name_cache_[g.title_id] = t;  // lưu cả nullptr để không thử lại mỗi khung hình
    return t;
}

void App::clear_name_cache() {
    for (auto& kv : name_cache_) {
        if (kv.second) SDL_DestroyTexture(kv.second);
    }
    name_cache_.clear();
}
