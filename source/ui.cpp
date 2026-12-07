#include "ui.h"
#include "launcher.h"

#include <SDL2/SDL_image.h>
#include <algorithm>
#include <cinttypes>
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
}

void App::handle_input() {
    padUpdate(&pad_);
    const u64 down = padGetButtonsDown(&pad_);

    if (down & HidNpadButton_Plus) {
        running_ = false;
        return;
    }
    if (down & HidNpadButton_X) {
        refresh_games();
        return;
    }

    const int n = static_cast<int>(games_.size());
    if (n == 0) return;
    if (down & HidNpadButton_AnyRight) grid_sel_ = std::min(grid_sel_ + 1, n - 1);
    if (down & HidNpadButton_AnyLeft) grid_sel_ = std::max(grid_sel_ - 1, 0);
    if (down & HidNpadButton_AnyDown) grid_sel_ = std::min(grid_sel_ + kGridCols, n - 1);
    if (down & HidNpadButton_AnyUp) grid_sel_ = std::max(grid_sel_ - kGridCols, 0);
}

void App::update(double) {
    const int row = grid_sel_ / kGridCols;
    if (row < grid_scroll_row_) grid_scroll_row_ = row;
    if (row >= grid_scroll_row_ + kGridRows) grid_scroll_row_ = row - kGridRows + 1;
}

void App::render() {
    SDL_SetRenderDrawColor(renderer_, 12, 16, 24, 255);
    SDL_RenderClear(renderer_);
    render_debug_grid();
    SDL_RenderPresent(renderer_);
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

    draw_footer("X Làm mới    + Thoát");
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
