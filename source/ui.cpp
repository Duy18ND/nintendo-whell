#include "ui.h"
#include "draw.h"
#include "home_groups.h"
#include "launcher.h"
#include "rumble.h"
#include "sound.h"

#include <SDL2/SDL_image.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <sys/stat.h>
#include <unordered_set>

// Giao diện theo DESIGN-UI.md (1280x720 logic, nền xanh đen, 1 màu nhấn Cyan, font OFL romfs).
//   FolderSelect --A--> Wheel --(dừng)--> Result --A--> mở game
//        | Y              | B                | B -> Wheel
//        v                v
//      Assign        FolderSelect
// X: quét lại game (trừ lúc đang quay). +: thoát.

namespace {

constexpr int kScreenW = 1280;
constexpr int kScreenH = 720;
constexpr int kIconSize = 128;
constexpr int kHeaderH = 74;
constexpr int kFooterH = 58;
constexpr size_t kTextCacheMax = 320;
constexpr Uint64 kLaunchWaitMs = 8000;  // chờ hệ thống mở game trước khi gợi ý cách khác
constexpr double kScreenFadeSec = 0.16;  // chuyển cảnh nhanh <= 200ms
constexpr double kResultPopSec = 0.18;
// Danh sách folder đặt giữa màn hình, rộng 640 px (hai bên để lộ nhân vật của ảnh nền).
constexpr int kListW = 640;
constexpr int kListX = (kScreenW - kListW) / 2;

// Bảng màu nền tối xanh đen + 1 màu nhấn Cyan (#00D4FF).
// Header/footer, panel và hàng là kính tối trong mờ (alpha ~195-225) đặt trên ảnh nền (backdrop.cpp).
constexpr SDL_Color kBg{10, 15, 26, 255};
constexpr SDL_Color kBarBg{13, 20, 36, 205};
constexpr SDL_Color kPanelBg{15, 23, 39, 212};
constexpr SDL_Color kRowBg{19, 28, 46, 200};
constexpr SDL_Color kRowSelBg{25, 39, 64, 225};
constexpr SDL_Color kChipBg{12, 19, 32, 205};
constexpr SDL_Color kBorder{34, 48, 76, 255};
constexpr SDL_Color kBorderSoft{28, 40, 64, 255};
constexpr SDL_Color kWhite{242, 246, 252, 255};
constexpr SDL_Color kTextSoft{194, 206, 224, 255};
constexpr SDL_Color kDim{132, 146, 170, 255};
constexpr SDL_Color kAccent{0, 212, 255, 255};
constexpr SDL_Color kAccentDark{8, 18, 30, 255};
constexpr SDL_Color kError{255, 114, 118, 255};
constexpr SDL_Color kErrorBg{46, 20, 28, 245};

// Bảng màu nhận diện theo folder (chỉ dùng cho viền thẻ & chấm màu folder)
constexpr std::array<SDL_Color, 8> kFolderPalette{{
    {0, 212, 255, 255},    // Cyan
    {255, 118, 92, 255},   // Coral
    {255, 184, 77, 255},   // Amber
    {52, 211, 153, 255},   // Emerald
    {167, 139, 250, 255},  // Violet
    {56, 189, 248, 255},   // Sky
    {251, 113, 133, 255},  // Rose
    {163, 230, 53, 255},   // Lime
}};
constexpr SDL_Color kUnassignedColor{116, 136, 168, 255};

SDL_Color folder_color(const std::string& name) {
    if (name.empty() || name == kUnassigned) return kUnassignedColor;
    u32 h = 2166136261u;
    for (unsigned char c : name) {
        h ^= c;
        h *= 16777619u;
    }
    return kFolderPalette[h % kFolderPalette.size()];
}

enum class FontRole : char { Title = 'T', Bold = 'B', Card = 'C', Regular = 'R', Hint = 'H', Badge = 'K' };

struct HintItem {
    const char* key;
    const char* label;
    bool primary = false;
};

// Trạng thái thuần giao diện (font romfs nhiều cỡ, chuyển cảnh nhẹ, cache tên game trúng).
struct UiVisualState {
    bool romfs_ready = false;
    TTF_Font* font_title = nullptr;    // Bold 28
    TTF_Font* font_bold = nullptr;     // Bold 20
    TTF_Font* font_card = nullptr;     // Bold 17 (dùng cho CaseWheel::render)
    TTF_Font* font_winner = nullptr;   // Bold 34 (tên game lớn màn Result)
    TTF_Font* font_regular = nullptr;  // Regular 19
    TTF_Font* font_hint = nullptr;     // Regular 17
    TTF_Font* font_badge = nullptr;    // Bold 15 (chữ trong nút A/B/X/Y)

    double transition_t = 0.0;         // 1 -> 0 trong 160ms khi chuyển màn hình
    double result_anim_t = 1.0;        // 0 -> 1 trong 180ms khi mở màn Result

    u64 winner_tex_id = 0;
    std::string winner_tex_name;
    SDL_Texture* winner_tex = nullptr;
    int winner_tex_w = 0;
    int winner_tex_h = 0;

    // Kết quả truncate_ellipsis theo (cỡ chữ, max_w, chuỗi): cắt chuỗi gọi TTF_SizeUTF8 một lần cho mỗi
    // ký tự bị bỏ, không nên lặp lại 60 lần/giây. Xóa cùng text_cache_ (App::clear_text_cache).
    std::unordered_map<std::string, std::string> trunc_cache;

    // Lỗi mở game nhiều dòng ở màn Result (trước đây tạo + hủy texture ở mỗi khung hình).
    std::string error_tex_text;
    SDL_Texture* error_tex = nullptr;
    int error_tex_w = 0;
    int error_tex_h = 0;

    void clear_winner_cache() {
        if (winner_tex) {
            SDL_DestroyTexture(winner_tex);
            winner_tex = nullptr;
        }
        winner_tex_id = 0;
        winner_tex_name.clear();
        winner_tex_w = 0;
        winner_tex_h = 0;
    }

    void clear_error_cache() {
        if (error_tex) {
            SDL_DestroyTexture(error_tex);
            error_tex = nullptr;
        }
        error_tex_text.clear();
        error_tex_w = 0;
        error_tex_h = 0;
    }

    void close_fonts() {
        auto close_one = [](TTF_Font*& f) {
            if (f) {
                TTF_CloseFont(f);
                f = nullptr;
            }
        };
        close_one(font_title);
        close_one(font_bold);
        close_one(font_card);
        close_one(font_winner);
        close_one(font_regular);
        close_one(font_hint);
        close_one(font_badge);
    }

    TTF_Font* font_for(FontRole role) const {
        switch (role) {
        case FontRole::Title: return font_title ? font_title : font_regular;
        case FontRole::Bold: return font_bold ? font_bold : font_regular;
        case FontRole::Card: return font_card ? font_card : font_bold;
        case FontRole::Regular: return font_regular;
        case FontRole::Hint: return font_hint ? font_hint : font_regular;
        case FontRole::Badge: return font_badge ? font_badge : font_hint;
        }
        return font_regular;
    }
};

UiVisualState g_ui;

// ---------------------------------------------------------------------------
// Hàm phụ (vẽ bo góc, cắt chữ UTF-8: xem draw.h)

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

void draw_scrollbar(SDL_Renderer* r, int x, int y, int h, int first, int visible, int total) {
    if (total <= visible || h <= 20) return;
    fill_rounded_rect(r, {x, y, 6, h}, 3, {24, 34, 54, 200});
    const int thumb_h = std::max(32, h * visible / total);
    const int max_first = std::max(1, total - visible);
    const int thumb_y = y + (h - thumb_h) * first / max_first;
    fill_rounded_rect(r, {x, thumb_y, 6, thumb_h}, 3, {0, 212, 255, 165});
}

// truncate_ellipsis có cache (dùng trong vòng lặp vẽ).
const std::string& truncate_cached(FontRole role, const std::string& text, int max_w) {
    std::string key;
    key.reserve(text.size() + 12);
    key += static_cast<char>(role);
    key += std::to_string(max_w);
    key += '\x01';
    key += text;
    auto it = g_ui.trunc_cache.find(key);
    if (it != g_ui.trunc_cache.end()) return it->second;
    return g_ui.trunc_cache.emplace(std::move(key), truncate_ellipsis(g_ui.font_for(role), text, max_w)).first->second;
}

SDL_Texture* cached_text(SDL_Renderer* renderer,
                         std::unordered_map<std::string, SDL_Texture*>& cache,
                         FontRole role,
                         const std::string& text,
                         SDL_Color color,
                         int& out_w,
                         int& out_h) {
    out_w = 0;
    out_h = 0;
    TTF_Font* f = g_ui.font_for(role);
    if (!renderer || !f || text.empty()) return nullptr;

    std::string key;
    key.reserve(text.size() + 6);
    key += static_cast<char>(role);
    key += '\x01';
    key += static_cast<char>(color.r);
    key += static_cast<char>(color.g);
    key += static_cast<char>(color.b);
    key += '\x02';
    key += text;

    SDL_Texture* t = nullptr;
    auto it = cache.find(key);
    if (it != cache.end()) {
        t = it->second;
    } else {
        if (SDL_Surface* s = TTF_RenderUTF8_Blended(f, text.c_str(), color)) {
            t = SDL_CreateTextureFromSurface(renderer, s);
            SDL_FreeSurface(s);
        }
        cache[key] = t;
    }
    if (t) SDL_QueryTexture(t, nullptr, nullptr, &out_w, &out_h);
    return t;
}

int render_text(SDL_Renderer* renderer,
                std::unordered_map<std::string, SDL_Texture*>& cache,
                FontRole role,
                const std::string& text,
                int x,
                int y,
                SDL_Color color,
                int max_w = 0,
                bool center_x = false) {
    TTF_Font* f = g_ui.font_for(role);
    if (!f || text.empty()) return 0;
    const std::string& shown = max_w > 0 ? truncate_cached(role, text, max_w) : text;
    int w = 0, h = 0;
    SDL_Texture* t = cached_text(renderer, cache, role, shown, color, w, h);
    if (!t) return 0;
    SDL_Rect dst{center_x ? (x - w / 2) : x, y, w, h};
    SDL_RenderCopy(renderer, t, nullptr, &dst);
    return w;
}

void render_footer_items(SDL_Renderer* renderer,
                         std::unordered_map<std::string, SDL_Texture*>& cache,
                         const std::vector<HintItem>& items,
                         const char* right_note = nullptr) {
    SDL_Rect bar{0, kScreenH - kFooterH, kScreenW, kFooterH};
    SDL_SetRenderDrawColor(renderer, kBarBg.r, kBarBg.g, kBarBg.b, kBarBg.a);
    SDL_RenderFillRect(renderer, &bar);
    SDL_SetRenderDrawColor(renderer, kBorder.r, kBorder.g, kBorder.b, 200);
    SDL_Rect sep{0, bar.y, kScreenW, 1};
    SDL_RenderFillRect(renderer, &sep);

    const int mid_y = bar.y + kFooterH / 2;
    int x = 36;
    for (size_t i = 0; i < items.size(); ++i) {
        const HintItem& it = items[i];
        int kw = 0, kh = 0;
        SDL_Texture* kt = cached_text(renderer, cache, FontRole::Badge, it.key, kAccentDark, kw, kh);
        const int bh = 26;
        const int bw = std::max(bh, kw + 16);  // nút tròn cho 1 ký tự, dạng viên thuốc cho "L/R", "ZR"
        SDL_Rect badge{x, mid_y - bh / 2, bw, bh};
        const SDL_Color bg = it.primary ? kAccent : SDL_Color{216, 226, 240, 255};
        fill_rounded_rect(renderer, badge, bh / 2, bg);
        if (kt) {
            SDL_Rect kdst{badge.x + (badge.w - kw) / 2, badge.y + (badge.h - kh) / 2 - 1, kw, kh};
            SDL_RenderCopy(renderer, kt, nullptr, &kdst);
        }
        x += bw + 10;

        int lw = 0, lh = 0;
        if (SDL_Texture* lt = cached_text(renderer, cache, FontRole::Hint, it.label,
                                          it.primary ? kWhite : kTextSoft, lw, lh)) {
            SDL_Rect ldst{x, mid_y - lh / 2 - 1, lw, lh};
            SDL_RenderCopy(renderer, lt, nullptr, &ldst);
            x += lw;
        }
        if (i + 1 < items.size()) {
            x += 18;
            fill_rounded_rect(renderer, {x, mid_y - 2, 4, 4}, 2, {60, 78, 108, 255});
            x += 22;
        }
    }

    if (right_note && right_note[0] != '\0') {
        int nw = 0, nh = 0;
        if (SDL_Texture* nt = cached_text(renderer, cache, FontRole::Hint, right_note, kDim, nw, nh)) {
            SDL_Rect ndst{kScreenW - 36 - nw, mid_y - nh / 2 - 1, nw, nh};
            SDL_RenderCopy(renderer, nt, nullptr, &ndst);
        }
    }
}

bool load_romfs_fonts() {
    static constexpr const char* kBoldPath = "romfs:/fonts/BeVietnamPro-Bold.ttf";
    static constexpr const char* kRegPath = "romfs:/fonts/BeVietnamPro-Regular.ttf";

    g_ui.font_title = TTF_OpenFont(kBoldPath, 26);
    g_ui.font_bold = TTF_OpenFont(kBoldPath, 20);
    g_ui.font_card = TTF_OpenFont(kBoldPath, 17);
    g_ui.font_winner = TTF_OpenFont(kBoldPath, 34);
    g_ui.font_regular = TTF_OpenFont(kRegPath, 19);
    g_ui.font_hint = TTF_OpenFont(kRegPath, 17);
    g_ui.font_badge = TTF_OpenFont(kBoldPath, 14);

    if (g_ui.font_title && g_ui.font_bold && g_ui.font_card && g_ui.font_winner &&
        g_ui.font_regular && g_ui.font_hint && g_ui.font_badge) {
        return true;
    }
    g_ui.close_fonts();
    return false;
}

bool load_shared_font_fallback(bool& pl_ready) {
    if (R_FAILED(plInitialize(PlServiceType_User))) return false;
    pl_ready = true;
    PlFontData fd{};
    if (R_FAILED(plGetSharedFontByType(&fd, PlSharedFontType_Standard)) || !fd.address) return false;

    auto open_sz = [&](int sz) -> TTF_Font* {
        SDL_RWops* rw = SDL_RWFromConstMem(fd.address, static_cast<int>(fd.size));
        return rw ? TTF_OpenFontRW(rw, 1, sz) : nullptr;
    };
    g_ui.font_title = open_sz(26);
    g_ui.font_bold = open_sz(20);
    g_ui.font_card = open_sz(17);
    g_ui.font_winner = open_sz(34);
    g_ui.font_regular = open_sz(19);
    g_ui.font_hint = open_sz(17);
    g_ui.font_badge = open_sz(14);
    if (g_ui.font_regular) return true;
    g_ui.close_fonts();
    return false;
}

double ease_out_cubic(double t) {
    const double u = 1.0 - std::clamp(t, 0.0, 1.0);
    return 1.0 - u * u * u;
}

void trigger_screen_fade() {
    g_ui.transition_t = 1.0;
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
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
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
    SDL_RenderSetLogicalSize(renderer_, kScreenW, kScreenH);
    SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);

    // Ưu tiên font OFL tiếng Việt trong romfs (Be Vietnam Pro); dự phòng font hệ thống nếu thiếu romfs.
    bool font_ok = false;
    if (R_SUCCEEDED(romfsInit())) {
        g_ui.romfs_ready = true;
        font_ok = load_romfs_fonts();
        if (!font_ok) std::printf("[ui] khong nap duoc font romfs, thu font he thong\n");
    } else {
        std::printf("[ui] romfsInit loi, thu font he thong\n");
    }
    if (!font_ok) {
        font_ok = load_shared_font_fallback(pl_ready_);
    }
    font_ = g_ui.font_regular;
    if (!font_ok || !font_) {
        std::printf("[ui] khong nap duoc font\n");
        return false;
    }
    // Ảnh nền romfs:/backgrounds (cần romfsInit + IMG_Init). Lỗi thì dùng nền màu đặc, app vẫn chạy.
    backdrop_.init(renderer_);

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
    g_ui.clear_winner_cache();
    g_ui.clear_error_cache();
    wheel_.set_items({});  // giải phóng texture tên của dải trước khi hủy renderer
    clear_text_cache();
    games_free_textures(games_);
    backdrop_.shutdown();  // texture nền + vignette, trước SDL_DestroyRenderer
    font_ = nullptr;  // trỏ tới g_ui.font_regular, giải phóng chung qua close_fonts()
    g_ui.close_fonts();
    if (g_ui.romfs_ready) {
        romfsExit();
        g_ui.romfs_ready = false;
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
// Dữ liệu (giữ nguyên toàn bộ logic từ task 1-4)

void App::refresh_games() {
    if (!games_ready_) {
        rebuild_folder_list();
        return;
    }

    // Quét lần đầu có thể lâu (đọc control data từng game): vẽ khung thông báo gọn ở giữa.
    if (renderer_ && font_) {
        backdrop_.render(renderer_);
        SDL_Rect box{(kScreenW - 460) / 2, (kScreenH - 120) / 2, 460, 120};
        fill_rounded_rect(renderer_, box, 16, kPanelBg);
        draw_rounded_rect(renderer_, box, 16, 1, kAccent);
        render_text(renderer_, text_cache_, FontRole::Bold, "Đang quét danh sách game...",
                    kScreenW / 2, box.y + 34, kWhite, 420, true);
        render_text(renderer_, text_cache_, FontRole::Hint, "Vui lòng chờ trong giây lát",
                    kScreenW / 2, box.y + 72, kDim, 420, true);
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
    // Đang đứng ở hàng chức năng cuối danh sách ("+ Tạo folder mới", "Đọc Nhóm HOME") thì giữ nguyên hàng đó.
    const int extra = folder_names_.empty() ? -1 : folder_sel_ - static_cast<int>(folder_names_.size());
    folder_names_ = folders_names(store_, games_);
    folder_counts_.clear();
    for (const auto& name : folder_names_) folder_counts_.push_back(folders_resolve(store_, name, games_).size());

    folder_sel_ = extra >= 0 ? static_cast<int>(folder_names_.size()) + extra : 0;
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
    std::vector<GameEntry*> items = current_folder_.empty() ? std::vector<GameEntry*>{}
                                                            : folders_resolve(store_, current_folder_, games_);
    // VRAM: chỉ giữ icon của game trong folder đang quay (64 KB/icon; 300 game = ~19 MB nếu giữ hết).
    // Icon khác được nạp lại từ cache SD khi cần (màn Assign, folder khác).
    std::unordered_set<const GameEntry*> keep(items.begin(), items.end());
    for (auto& g : games_) {
        if (g.icon && !keep.count(&g)) {
            SDL_DestroyTexture(g.icon);
            g.icon = nullptr;
        }
    }
    wheel_.set_folder_color(folder_color(current_folder_));
    wheel_.set_items(std::move(items));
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
    trigger_screen_fade();
}

void App::enter_assign() {
    assign_focus_folders_ = false;
    assign_folder_sel_ = 0;
    pending_delete_.clear();
    screen_ = Screen::Assign;
    trigger_screen_fade();
}

bool App::ask_folder_name(std::string& out, const std::string& initial, const char* ok_text) {
    // TODO(verify): swkbd là library applet; khi app chạy ở applet mode (album) có thể không mở được.
    SwkbdConfig kbd;
    Result rc = swkbdCreate(&kbd, 0);
    if (R_FAILED(rc)) {
        std::printf("[ui] swkbdCreate loi 0x%x\n", rc);
        status_ = "Không mở được bàn phím ảo";
        return false;
    }
    swkbdConfigMakePresetDefault(&kbd);
    swkbdConfigSetGuideText(&kbd, "Tên folder");
    swkbdConfigSetOkButtonText(&kbd, ok_text);
    swkbdConfigSetStringLenMax(&kbd, 32);
    if (!initial.empty()) swkbdConfigSetInitialText(&kbd, initial.c_str());  // đổi tên: hiện sẵn tên cũ
    char buf[256] = {0};
    rc = swkbdShow(&kbd, buf, sizeof(buf));
    swkbdClose(&kbd);
    if (R_FAILED(rc)) return false;  // người dùng hủy cũng trả lỗi
    out = trim(buf);
    return !out.empty();
}

bool App::create_folder(std::string& out_name) {
    std::string name;
    if (!ask_folder_name(name, "", "Tạo")) return false;
    if (name == kUnassigned) {
        status_ = "Tên này dành cho folder ảo, chọn tên khác";
        return false;
    }
    out_name = name;
    if (store_.folders.count(name)) {
        status_ = "Đã có folder " + name;  // không tạo trùng, chỉ chuyển tới folder đó
        return true;
    }
    store_.folders[name];  // folder rỗng
    status_ = "Đã tạo folder " + name;
    save_store();  // lỗi ghi thì save_store đổi status_ thành thông báo lỗi
    rebuild_folder_list();
    return true;
}

bool App::rename_folder(const std::string& old_name, std::string& out_name) {
    if (old_name == kUnassigned || !store_.folders.count(old_name)) return false;
    std::string name;
    if (!ask_folder_name(name, old_name, "Lưu")) return false;
    if (name == old_name) return false;
    if (name == kUnassigned) {
        status_ = "Tên này dành cho folder ảo, chọn tên khác";
        return false;
    }
    if (store_.folders.count(name)) {
        status_ = "Đã có folder " + name + ", chọn tên khác";
        return false;
    }
    // Đổi khóa map, giữ nguyên danh sách title ID (kể cả game đã xóa để cài lại vẫn về đúng folder).
    auto node = store_.folders.extract(old_name);
    node.key() = name;
    store_.folders.insert(std::move(node));
    if (current_folder_ == old_name) current_folder_ = name;
    status_ = "Đã đổi tên " + old_name + " thành " + name;
    save_store();
    rebuild_folder_list();
    out_name = name;
    return true;
}

void App::delete_folder(const std::string& name) {
    pending_delete_.clear();
    if (name == kUnassigned || store_.folders.erase(name) == 0) return;  // game trong đó về "Chưa phân loại"
    if (current_folder_ == name) current_folder_.clear();
    status_ = "Đã xóa folder " + name;
    save_store();
    rebuild_folder_list();
}

int App::store_index_of(const std::string& name) const {
    int i = 0;
    for (const auto& kv : store_.folders) {
        if (kv.first == name) return i;
        ++i;
    }
    return 0;
}

// ---------------------------------------------------------------------------
// Input (giữ nguyên toàn bộ luồng điều khiển từ task 1-4)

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
            trigger_screen_fade();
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
    // L/R đổi ảnh nền, lưu vào theme.txt.
    if (down & HidNpadButton_L) backdrop_.cycle(-1);
    if (down & HidNpadButton_R) backdrop_.cycle(+1);

    const int n = static_cast<int>(folder_names_.size());
    const int total = n + 2;  // 2 hàng cuối: "+ Tạo folder mới", "Đọc Nhóm từ màn HOME"
    if (down & HidNpadButton_AnyDown) {
        folder_sel_ = std::min(folder_sel_ + 1, total - 1);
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

    auto select_name = [this](const std::string& name) {
        for (size_t i = 0; i < folder_names_.size(); ++i) {
            if (folder_names_[i] == name) folder_sel_ = static_cast<int>(i);
        }
    };

    if (folder_sel_ == n) {  // hàng "+ Tạo folder mới"
        std::string created;
        if ((down & HidNpadButton_A) && create_folder(created)) select_name(created);
        return;
    }
    if (folder_sel_ > n) {  // hàng "Đọc Nhóm từ màn HOME": hiện chỉ chép dữ liệu ra SD (xem home_groups.h)
        if (down & HidNpadButton_A) {
            std::string msg;
            home_groups_dump(games_, msg);
            status_ = msg;
        }
        return;
    }

    const std::string name = folder_names_[folder_sel_];  // bản sao: rebuild_folder_list thay vector
    if (down & HidNpadButton_A) {
        pending_delete_.clear();
        enter_wheel(name);
        return;
    }
    if (name == kUnassigned) return;  // folder ảo: không đổi tên, không xóa

    if (down & HidNpadButton_ZR) {
        pending_delete_.clear();
        std::string renamed;
        if (rename_folder(name, renamed)) select_name(renamed);
    } else if (down & HidNpadButton_Minus) {
        if (pending_delete_ == name) {
            const int keep_sel = folder_sel_;
            delete_folder(name);
            folder_sel_ = std::min(keep_sel, static_cast<int>(folder_names_.size()));
        } else {
            pending_delete_ = name;
        }
    }
}

void App::input_wheel(u64 down) {
    // Chỉ tới đây khi dải không quay (handle_input khóa nút lúc spin_active_).
    if (down & HidNpadButton_L) backdrop_.cycle(-1);
    if (down & HidNpadButton_R) backdrop_.cycle(+1);
    if (down & HidNpadButton_A) {
        spin_active_ = wheel_.spin();
    } else if (down & HidNpadButton_B) {
        rebuild_folder_list();
        screen_ = Screen::FolderSelect;
        trigger_screen_fade();
    }
}

void App::input_result(u64 down) {
    if (down & HidNpadButton_A) {
        if (GameEntry* g = wheel_.winner()) {
            rumble_stop();  // không để tay cầm rung dở khi hệ thống chuyển sang game (rung vẫn dùng lại được)
            const LaunchResult lr = launcher_launch(g->title_id);
            result_error_ = launcher_error_text(lr);
            if (lr == LaunchResult::Ok) {
                launching_ = true;
                launch_started_ms_ = SDL_GetTicks64();
            } else if (lr == LaunchResult::NotInstalled) {
                needs_refresh_ = true;
            }
        }
    } else if (down & HidNpadButton_B) {
        result_error_.clear();
        screen_ = Screen::Wheel;
        trigger_screen_fade();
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
        pending_delete_.clear();
        rebuild_folder_list();
        // Màn Assign nạp icon của mọi game đã cuộn qua: bỏ hết những icon không thuộc dải hiện tại.
        reload_wheel_items();
        screen_ = Screen::FolderSelect;
        trigger_screen_fade();
        return;
    }
    if (down & HidNpadButton_AnyRight) assign_focus_folders_ = true;
    if (down & HidNpadButton_AnyLeft) assign_focus_folders_ = false;

    int& sel = assign_focus_folders_ ? assign_folder_sel_ : assign_game_sel_;
    const int count = assign_focus_folders_ ? options_n : games_n;
    const int before = sel;
    if (down & HidNpadButton_AnyDown) sel = std::min(sel + 1, std::max(count - 1, 0));
    if (down & HidNpadButton_AnyUp) sel = std::max(sel - 1, 0);
    if (down & HidNpadButton_R) sel = std::min(sel + 8, std::max(count - 1, 0));  // trang
    if (down & HidNpadButton_L) sel = std::max(sel - 8, 0);
    if (sel != before || !assign_focus_folders_) pending_delete_.clear();

    // Cột folder: ZR đổi tên, - (bấm 2 lần) xóa folder thật, giống màn FolderSelect.
    if (assign_focus_folders_ && assign_folder_sel_ < folders_n) {
        const std::string fname = std::next(store_.folders.begin(), assign_folder_sel_)->first;
        if (down & HidNpadButton_ZR) {
            pending_delete_.clear();
            std::string renamed;
            if (rename_folder(fname, renamed)) assign_folder_sel_ = store_index_of(renamed);
            return;
        }
        if (down & HidNpadButton_Minus) {
            if (pending_delete_ == fname) {
                delete_folder(fname);
                const int new_options = static_cast<int>(store_.folders.size()) + 2;
                assign_folder_sel_ = std::min(assign_folder_sel_, new_options - 1);
            } else {
                pending_delete_ = fname;
            }
            return;
        }
    }

    if (!(down & HidNpadButton_A)) return;
    pending_delete_.clear();
    if (!assign_focus_folders_) {
        assign_focus_folders_ = true;  // chọn game xong thì sang cột folder
        return;
    }

    if (assign_folder_sel_ == folders_n + 1) {  // Tạo folder mới
        std::string name;
        if (create_folder(name)) assign_folder_sel_ = store_index_of(name);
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
    status_ = "Đã chuyển " + g.name + " vào " + target;
    save_store();  // lỗi ghi thì save_store thay status_ bằng thông báo lỗi
    rebuild_folder_list();
    // Gán xong quay lại cột game, xuống game tiếp theo cho nhanh khi gán nhiều game.
    assign_focus_folders_ = false;
    assign_game_sel_ = std::min(assign_game_sel_ + 1, games_n - 1);
}

// ---------------------------------------------------------------------------
// Update / render

void App::update(double dt) {
    const double safe_dt = std::clamp(dt, 0.0, 0.1);
    if (g_ui.transition_t > 0.0) {
        g_ui.transition_t = std::max(0.0, g_ui.transition_t - safe_dt / kScreenFadeSec);
    }
    backdrop_.update(safe_dt);
    if (screen_ == Screen::Result && g_ui.result_anim_t < 1.0) {
        g_ui.result_anim_t = std::min(1.0, g_ui.result_anim_t + safe_dt / kResultPopSec);
    }
    if (screen_ == Screen::Wheel || screen_ == Screen::Result) {
        wheel_.update(dt);
        if (spin_active_ && wheel_.finished()) {
            spin_active_ = false;
            result_error_.clear();
            g_ui.result_anim_t = 0.0;
            screen_ = Screen::Result;
        }
    }
}

void App::render() {
    backdrop_.render(renderer_);  // ảnh nền (hoặc màu đặc nếu nạp lỗi) + vignette + hạt
    switch (screen_) {
    case Screen::FolderSelect: render_folder_select(); break;
    case Screen::Wheel: render_wheel(); break;
    case Screen::Result: render_result(); break;
    case Screen::Assign: render_assign(); break;
    }

    // Chuyển cảnh nhẹ (~160ms, không tạo render target tốn RAM applet mode)
    if (g_ui.transition_t > 0.0) {
        const Uint8 a = static_cast<Uint8>(std::lround(g_ui.transition_t * g_ui.transition_t * 145.0));
        SDL_SetRenderDrawColor(renderer_, kBg.r, kBg.g, kBg.b, a);
        SDL_Rect full{0, 0, kScreenW, kScreenH};
        SDL_RenderFillRect(renderer_, &full);
    }

    SDL_RenderPresent(renderer_);
    if (text_cache_.size() > kTextCacheMax || g_ui.trunc_cache.size() > kTextCacheMax * 2) clear_text_cache();
}

void App::render_folder_select() {
    draw_header("Switch Game Wheel");

    constexpr int kRowH = 74;
    constexpr int kTop = kHeaderH + 56;
    const int n = static_cast<int>(folder_names_.size());
    const int total = n + 2;  // 2 hàng cuối: "+ Tạo folder mới", "Đọc Nhóm từ màn HOME"
    const int bottom_limit = pending_delete_.empty() ? (kScreenH - kFooterH - 16) : (kScreenH - kFooterH - 64);
    const int rows = std::max(1, (bottom_limit - kTop) / kRowH);
    const int first = first_visible(folder_sel_, total, rows);
    const int shown = std::min(total - first, rows);
    const int note_h = n == 0 ? 40 : 0;  // dòng nhắc khi chưa có folder / game nào

    // Tấm kính tối sau tiêu đề + danh sách (vừa khít số hàng đang hiện), hai bên để lộ ảnh nền.
    SDL_Rect panel{kListX - 34, kHeaderH + 12, kListW + 68, kTop + shown * kRowH - 2 + note_h - (kHeaderH + 12)};
    fill_rounded_rect(renderer_, panel, 18, {kPanelBg.r, kPanelBg.g, kPanelBg.b, 150});
    draw_rounded_rect(renderer_, panel, 18, 1, {kBorder.r, kBorder.g, kBorder.b, 170});

    // Tiêu đề phụ gọn trên danh sách
    render_text(renderer_, text_cache_, FontRole::Hint, "CHỌN FOLDER ĐỂ QUAY",
                kListX, kHeaderH + 24, kDim, 400);

    for (int i = first; i < first + shown; ++i) {
        const int y = kTop + (i - first) * kRowH;
        const bool sel = i == folder_sel_;
        const bool is_create = i == n;
        const bool is_home = i == n + 1;

        // Mục đang chọn phóng to nhẹ và có viền sáng Cyan
        SDL_Rect row = sel ? SDL_Rect{kListX - 16, y - 4, kListW + 32, 68} : SDL_Rect{kListX, y, kListW, 60};
        const int rad = sel ? 14 : 12;
        const int text_y = row.y + (row.h - 24) / 2 - 1;

        if (sel) {
            draw_rounded_rect(renderer_, {row.x - 3, row.y - 3, row.w + 6, row.h + 6}, rad + 3, 3,
                              {kAccent.r, kAccent.g, kAccent.b, 38});
        }

        if (is_create) {  // cùng kiểu với hàng "+ Tạo folder mới" ở màn Assign
            fill_rounded_rect(renderer_, row, rad, sel ? kRowSelBg : SDL_Color{15, 32, 46, 200});
            draw_rounded_rect(renderer_, row, rad, sel ? 2 : 1, sel ? kAccent : SDL_Color{0, 212, 255, 95});
            render_text(renderer_, text_cache_, FontRole::Bold, "+ Tạo folder mới",
                        row.x + 34, text_y, kAccent, row.w - 60);
            continue;
        }
        if (is_home) {  // thử nghiệm: chép dữ liệu Nhóm của màn HOME ra thẻ SD (chỉ đọc)
            fill_rounded_rect(renderer_, row, rad, sel ? kRowSelBg : SDL_Color{15, 32, 46, 200});
            draw_rounded_rect(renderer_, row, rad, sel ? 2 : 1, sel ? kAccent : kBorder);
            const int tw = render_text(renderer_, text_cache_, FontRole::Bold, "Đọc Nhóm từ màn HOME",
                                       row.x + 34, text_y, sel ? kWhite : kTextSoft, row.w - 200);
            render_text(renderer_, text_cache_, FontRole::Hint, "thử nghiệm · chỉ đọc",
                        row.x + 34 + tw + 14, text_y + 3, kDim, row.w - 80 - tw);
            continue;
        }

        const SDL_Color fc = folder_color(folder_names_[i]);
        fill_rounded_rect(renderer_, row, rad, sel ? kRowSelBg : kRowBg);
        draw_rounded_rect(renderer_, row, rad, sel ? 2 : 1, sel ? kAccent : kBorder);

        // Thanh màu nhận diện folder bên trái
        const int bar_h = sel ? 38 : 30;
        fill_rounded_rect(renderer_, {row.x + 14, row.y + (row.h - bar_h) / 2, 6, bar_h}, 3, fc);

        // Tên folder đậm
        render_text(renderer_, text_cache_, FontRole::Bold, folder_names_[i],
                    row.x + 34, text_y, sel ? kWhite : kTextSoft, row.w - 220);

        // Nhãn số game dạng pill bên phải
        char buf[32];
        std::snprintf(buf, sizeof(buf), "%zu game", folder_counts_[i]);
        const int pill_w = 114;
        const int pill_h = 32;
        SDL_Rect pill{row.x + row.w - pill_w - (sel ? 38 : 18), row.y + (row.h - pill_h) / 2, pill_w, pill_h};
        fill_rounded_rect(renderer_, pill, 16,
                          sel ? SDL_Color{0, 212, 255, 28} : kChipBg);
        draw_rounded_rect(renderer_, pill, 16, 1,
                          sel ? SDL_Color{0, 212, 255, 130} : kBorderSoft);
        render_text(renderer_, text_cache_, FontRole::Hint, buf,
                    pill.x + pill.w / 2, pill.y + 5, sel ? kAccent : kDim, pill.w - 12, true);

        if (sel) {
            render_text(renderer_, text_cache_, FontRole::Bold, ">",
                        row.x + row.w - 24, row.y + (row.h - 24) / 2 - 1, kAccent);
        }
    }

    if (n == 0 && first + shown >= total) {
        render_text(renderer_, text_cache_, FontRole::Hint,
                    games_.empty() ? "Không tìm thấy game nào: bấm X để quét lại, hoặc tạo folder trước"
                                   : "Chưa có folder nào: bấm A để tạo, Y để gán game",
                    kScreenW / 2, kTop + shown * kRowH + 4, kDim, kListW, true);
    }

    draw_scrollbar(renderer_, kListX + kListW + 22, kTop, rows * kRowH - 12, first, rows, total);

    if (!pending_delete_.empty()) {
        SDL_Rect alert{kListX - 16, kScreenH - kFooterH - 52, kListW + 32, 40};
        fill_rounded_rect(renderer_, alert, 10, kErrorBg);
        draw_rounded_rect(renderer_, alert, 10, 1, kError);
        render_text(renderer_, text_cache_, FontRole::Hint,
                    "Bấm - lần nữa để xóa \"" + pending_delete_ + "\" (game sẽ về Chưa phân loại)",
                    kScreenW / 2, alert.y + 9, kError, alert.w - 28, true);
    }

    const bool on_create = folder_sel_ == n;
    const bool on_home = folder_sel_ > n;
    const bool real_folder = folder_sel_ < n && folder_names_[folder_sel_] != kUnassigned;
    std::vector<HintItem> hints = {
        {"A", on_create ? "Tạo folder" : (on_home ? "Đọc Nhóm HOME" : "Chọn"), true},
        {"Y", "Gán game", false},
    };
    if (real_folder) {
        hints.push_back({"ZR", "Đổi tên", false});
        hints.push_back({"-", "Xóa", false});
    }
    hints.push_back({"L/R", "Đổi nền", false});
    hints.push_back({"X", "Làm mới", false});
    hints.push_back({"+", "Thoát", false});
    render_footer_items(renderer_, text_cache_, hints);
}

void App::render_wheel() {
    draw_header("Vòng quay · " + current_folder_);

    size_t folder_game_count = 0;
    for (size_t i = 0; i < folder_names_.size(); ++i) {
        if (folder_names_[i] == current_folder_) {
            folder_game_count = folder_counts_[i];
            break;
        }
    }
    const SDL_Color fc = folder_color(current_folder_);

    // Nhãn ngữ cảnh folder ở phía trên dải thẻ
    char count_buf[48];
    std::snprintf(count_buf, sizeof(count_buf), "%zu game trong vòng quay", folder_game_count);
    SDL_Rect tag{(kScreenW - 520) / 2, kHeaderH + 46, 520, 44};
    fill_rounded_rect(renderer_, tag, 22, kPanelBg);
    draw_rounded_rect(renderer_, tag, 22, 1, {fc.r, fc.g, fc.b, 140});
    fill_rounded_rect(renderer_, {tag.x + 18, tag.y + 16, 12, 12}, 6, fc);
    render_text(renderer_, text_cache_, FontRole::Bold, current_folder_,
                tag.x + 40, tag.y + 10, kWhite, 230);
    const int cw = text_width(g_ui.font_hint, count_buf);
    render_text(renderer_, text_cache_, FontRole::Hint, count_buf,
                tag.x + tag.w - 20 - cw, tag.y + 11, kDim, 220);

    // Dải thẻ case-opening đặt giữa màn hình (~1/3 chiều cao)
    wheel_.render(renderer_, g_ui.font_card);

    // Trạng thái gợi ý dưới dải thẻ
    const int below_y = 534;
    if (spin_active_) {
        const double pulse = 0.5 + 0.5 * std::sin(static_cast<double>(SDL_GetTicks64()) / 1000.0 * 7.0);
        SDL_Rect pill{(kScreenW - 310) / 2, below_y, 310, 44};
        fill_rounded_rect(renderer_, pill, 22, {0, 212, 255, 22});
        draw_rounded_rect(renderer_, pill, 22, 1, {0, 212, 255, static_cast<Uint8>(100 + 140 * pulse)});
        fill_rounded_rect(renderer_, {pill.x + 22, pill.y + 17, 10, 10}, 5,
                          {kAccent.r, kAccent.g, kAccent.b, static_cast<Uint8>(130 + 125 * pulse)});
        render_text(renderer_, text_cache_, FontRole::Bold, "Đang quay chọn game...",
                    pill.x + 44, pill.y + 10, kAccent, 240);
    } else if (folder_game_count > 0) {
        SDL_Rect pill{(kScreenW - 320) / 2, below_y, 320, 44};
        fill_rounded_rect(renderer_, pill, 22, kPanelBg);
        draw_rounded_rect(renderer_, pill, 22, 1, kBorder);
        render_text(renderer_, text_cache_, FontRole::Regular, "Bấm A để bắt đầu quay",
                    kScreenW / 2, pill.y + 10, kTextSoft, 290, true);
    } else {
        render_text(renderer_, text_cache_, FontRole::Hint,
                    "Bấm B để chọn folder khác hoặc vào Y ở màn hình chính để gán game",
                    kScreenW / 2, below_y + 10, kDim, 800, true);
    }

    if (spin_active_) {
        render_footer_items(renderer_, text_cache_, {{"+", "Thoát", false}}, "Đang quay...");
    } else {
        render_footer_items(renderer_, text_cache_, {
                                                        {"A", "Quay", true},
                                                        {"B", "Quay lại", false},
                                                        {"L/R", "Đổi nền", false},
                                                        {"X", "Làm mới", false},
                                                        {"+", "Thoát", false},
                                                    });
    }
}

void App::render_result() {
    wheel_.render(renderer_, g_ui.font_card);

    const double anim = ease_out_cubic(g_ui.result_anim_t);

    // Nền mờ tối phía sau thẻ trúng
    SDL_SetRenderDrawColor(renderer_, 6, 10, 18, static_cast<Uint8>(std::lround(196.0 * anim)));
    SDL_Rect full{0, 0, kScreenW, kScreenH};
    SDL_RenderFillRect(renderer_, &full);

    GameEntry* g = wheel_.winner();
    if (!g) return;

    const SDL_Color fc = folder_color(current_folder_);

    // Nhãn trên cùng
    SDL_Rect top_pill{(kScreenW - 220) / 2, 74, 220, 32};
    fill_rounded_rect(renderer_, top_pill, 16, {0, 212, 255, static_cast<Uint8>(28 * anim)});
    draw_rounded_rect(renderer_, top_pill, 16, 1, {0, 212, 255, static_cast<Uint8>(155 * anim)});
    render_text(renderer_, text_cache_, FontRole::Badge, "GAME TRÚNG",
                kScreenW / 2, top_pill.y + 7, kAccent, 200, true);

    // Thẻ trúng phóng to ~1.3x (264x264 so với 200px), viền sáng nhấp nháy nhẹ
    const double scale = 0.86 + 0.14 * anim;
    const int cw = static_cast<int>(std::lround(264 * scale));
    const int ch = static_cast<int>(std::lround(264 * scale));
    SDL_Rect card{(kScreenW - cw) / 2, 256 - ch / 2, cw, ch};

    const double pulse = 0.55 + 0.45 * std::sin(static_cast<double>(SDL_GetTicks64()) / 1000.0 * 4.2);
    // Quầng sáng nhẹ quanh thẻ
    draw_rounded_rect(renderer_, {card.x - 8, card.y - 8, card.w + 16, card.h + 16}, 24, 4,
                      {kAccent.r, kAccent.g, kAccent.b, static_cast<Uint8>(36 * pulse * anim)});
    draw_rounded_rect(renderer_, {card.x - 4, card.y - 4, card.w + 8, card.h + 8}, 21, 3,
                      {kAccent.r, kAccent.g, kAccent.b, static_cast<Uint8>(85 * pulse * anim)});

    fill_rounded_rect(renderer_, card, 18, kRowSelBg);
    // Dải màu folder trên đỉnh thẻ
    fill_rounded_rect(renderer_, {card.x + 28, card.y + 7, card.w - 56, 5}, 2, fc);
    // Viền sáng Cyan nhấp nháy
    draw_rounded_rect(renderer_, card, 18, 3,
                      {kAccent.r, kAccent.g, kAccent.b, static_cast<Uint8>((160 + 95 * pulse) * anim)});

    // Icon 128 * 1.3 = 166px
    const int is = static_cast<int>(std::lround(166 * scale));
    SDL_Rect well{card.x + (cw - is) / 2 - 6, card.y + (ch - is) / 2 - 2, is + 12, is + 12};
    fill_rounded_rect(renderer_, well, 12, {11, 17, 29, 255});
    SDL_Rect icon{well.x + 6, well.y + 6, is, is};
    games_ensure_texture(renderer_, *g, kIconSize);
    if (g->icon) {
        SDL_RenderCopy(renderer_, g->icon, nullptr, &icon);
    } else {
        fill_rounded_rect(renderer_, icon, 10, {36, 48, 72, 255});
    }
    draw_rounded_rect(renderer_, well, 12, 1, {62, 84, 120, 180});

    // Tên game cỡ lớn bên dưới (cache texture để không tạo lại mỗi khung)
    if (g_ui.font_winner && !g->name.empty()) {
        if (g_ui.winner_tex_id != g->title_id || g_ui.winner_tex_name != g->name) {
            g_ui.clear_winner_cache();
            TTF_SetFontWrappedAlign(g_ui.font_winner, TTF_WRAPPED_ALIGN_CENTER);
            if (SDL_Surface* s = TTF_RenderUTF8_Blended_Wrapped(g_ui.font_winner, g->name.c_str(), kWhite, 960)) {
                g_ui.winner_tex = SDL_CreateTextureFromSurface(renderer_, s);
                g_ui.winner_tex_w = s->w;
                g_ui.winner_tex_h = s->h;
                SDL_FreeSurface(s);
            }
            g_ui.winner_tex_id = g->title_id;
            g_ui.winner_tex_name = g->name;
        }
        if (g_ui.winner_tex) {
            const int max_h = TTF_FontLineSkip(g_ui.font_winner) * 2;
            const int dh = std::min(g_ui.winner_tex_h, max_h);
            SDL_Rect src{0, 0, g_ui.winner_tex_w, dh};
            SDL_Rect dst{(kScreenW - g_ui.winner_tex_w) / 2, 408, g_ui.winner_tex_w, dh};
            SDL_RenderCopy(renderer_, g_ui.winner_tex, &src, &dst);
        }
    }

    // Thông tin tác giả hoặc trạng thái / lỗi mở game
    if (!result_error_.empty()) {
        const int box_w = 920;
        const int box_h = launching_ ? 52 : 68;
        SDL_Rect banner{(kScreenW - box_w) / 2, 514, box_w, box_h};
        if (launching_) {
            fill_rounded_rect(renderer_, banner, 12, {0, 212, 255, 24});
            draw_rounded_rect(renderer_, banner, 12, 1, kAccent);
            render_text(renderer_, text_cache_, FontRole::Bold, result_error_,
                        kScreenW / 2, banner.y + 13, kAccent, box_w - 32, true);
        } else {
            fill_rounded_rect(renderer_, banner, 12, kErrorBg);
            draw_rounded_rect(renderer_, banner, 12, 1, kError);
            // Lỗi dài: tự xuống dòng căn giữa. Texture chỉ tạo lại khi nội dung lỗi đổi.
            if (g_ui.font_hint && g_ui.error_tex_text != result_error_) {
                g_ui.clear_error_cache();
                g_ui.error_tex_text = result_error_;
                TTF_SetFontWrappedAlign(g_ui.font_hint, TTF_WRAPPED_ALIGN_CENTER);
                if (SDL_Surface* s = TTF_RenderUTF8_Blended_Wrapped(g_ui.font_hint, result_error_.c_str(), kError,
                                                                    static_cast<Uint32>(box_w - 36))) {
                    g_ui.error_tex = SDL_CreateTextureFromSurface(renderer_, s);
                    g_ui.error_tex_w = s->w;
                    g_ui.error_tex_h = s->h;
                    SDL_FreeSurface(s);
                }
            }
            if (g_ui.error_tex) {
                const int dh = std::min(g_ui.error_tex_h, banner.h - 8);
                SDL_Rect src{0, 0, g_ui.error_tex_w, dh};
                SDL_Rect dst{(kScreenW - g_ui.error_tex_w) / 2, banner.y + (banner.h - dh) / 2, g_ui.error_tex_w, dh};
                SDL_RenderCopy(renderer_, g_ui.error_tex, &src, &dst);
            }
        }
    } else if (!g->author.empty()) {
        render_text(renderer_, text_cache_, FontRole::Regular, g->author + "  ·  " + current_folder_,
                    kScreenW / 2, 514, kDim, 800, true);
    }

    if (launching_) {
        const bool waited = SDL_GetTicks64() - launch_started_ms_ >= kLaunchWaitMs;
        if (waited) {
            render_text(renderer_, text_cache_, FontRole::Hint,
                        "Game chưa mở? Bấm HOME rồi mở game từ màn hình chính, hoặc bấm B để quay lại.",
                        kScreenW / 2, 584, kDim, 1080, true);
            render_footer_items(renderer_, text_cache_, {{"B", "Quay lại", true}, {"+", "Thoát", false}});
        } else {
            render_footer_items(renderer_, text_cache_, {}, "Đang gửi lệnh mở game...");
        }
    } else {
        render_footer_items(renderer_, text_cache_, {
                                                        {"A", "Mở game", true},
                                                        {"B", "Quay lại quay tiếp", false},
                                                        {"+", "Thoát", false},
                                                    });
    }
}

void App::render_assign() {
    draw_header("Gán game vào folder");

    constexpr int kPanelY = kHeaderH + 16;
    constexpr int kPanelH = kScreenH - kFooterH - kPanelY - 14;
    constexpr int kColHeaderH = 44;
    constexpr int kRowTop = kPanelY + kColHeaderH + 8;

    // Khung 2 cột
    SDL_Rect left_panel{32, kPanelY, 744, kPanelH};
    SDL_Rect right_panel{796, kPanelY, 452, kPanelH};

    fill_rounded_rect(renderer_, left_panel, 14, kPanelBg);
    draw_rounded_rect(renderer_, left_panel, 14, assign_focus_folders_ ? 1 : 2,
                      assign_focus_folders_ ? kBorder : kAccent);

    fill_rounded_rect(renderer_, right_panel, 14, kPanelBg);
    draw_rounded_rect(renderer_, right_panel, 14, assign_focus_folders_ ? 2 : 1,
                      assign_focus_folders_ ? kAccent : kBorder);

    // Tiêu đề cột trái & phải
    SDL_SetRenderDrawColor(renderer_, kBorderSoft.r, kBorderSoft.g, kBorderSoft.b, 200);
    SDL_Rect lsep{left_panel.x + 12, kPanelY + kColHeaderH, left_panel.w - 24, 1};
    SDL_Rect rsep{right_panel.x + 12, kPanelY + kColHeaderH, right_panel.w - 24, 1};
    SDL_RenderFillRect(renderer_, &lsep);
    SDL_RenderFillRect(renderer_, &rsep);

    char lhdr[48];
    std::snprintf(lhdr, sizeof(lhdr), "DANH SÁCH GAME (%zu)", games_.size());
    render_text(renderer_, text_cache_, FontRole::Hint, lhdr,
                left_panel.x + 18, kPanelY + 12, assign_focus_folders_ ? kDim : kAccent, 400);
    render_text(renderer_, text_cache_, FontRole::Hint, "FOLDER ĐÍCH",
                right_panel.x + 18, kPanelY + 12, assign_focus_folders_ ? kAccent : kDim, 300);

    // Cột trái: danh sách game (icon nhỏ + tên + tag folder hiện tại)
    constexpr int kGameRowH = 60;
    const int g_rows = std::max(1, (kPanelY + kPanelH - kRowTop - 8) / kGameRowH);
    const int gn = static_cast<int>(games_.size());
    if (gn == 0) {
        render_text(renderer_, text_cache_, FontRole::Regular, "Không tìm thấy game nào",
                    left_panel.x + left_panel.w / 2, kRowTop + 80, kDim, 400, true);
    } else {
        const int gfirst = first_visible(assign_game_sel_, gn, g_rows);
        int loads = 0;
        for (int i = gfirst; i < std::min(gn, gfirst + g_rows); ++i) {
            GameEntry& g = games_[i];
            const int y = kRowTop + (i - gfirst) * kGameRowH;
            const bool sel = i == assign_game_sel_;
            const bool active_sel = sel && !assign_focus_folders_;

            SDL_Rect row{left_panel.x + 12, y, left_panel.w - 34, kGameRowH - 6};
            fill_rounded_rect(renderer_, row, 10, sel ? kRowSelBg : kRowBg);
            if (sel) {
                draw_rounded_rect(renderer_, row, 10, active_sel ? 2 : 1, active_sel ? kAccent : kDim);
            }

            SDL_Rect icon{row.x + 8, row.y + 5, 44, 44};
            if (!g.icon && !g.icon_failed && loads < 3) {
                ++loads;
                games_ensure_texture(renderer_, g, kIconSize);
            }
            if (g.icon) {
                SDL_RenderCopy(renderer_, g.icon, nullptr, &icon);
            } else {
                fill_rounded_rect(renderer_, icon, 6, {36, 48, 72, 255});
            }

            render_text(renderer_, text_cache_, FontRole::Bold, g.name,
                        icon.x + 56, row.y + 15, sel ? kWhite : kTextSoft, 415);

            auto it = folder_of_.find(g.title_id);
            const std::string fname = it != folder_of_.end() ? it->second : std::string(kUnassigned);
            const SDL_Color fc = folder_color(fname);
            SDL_Rect tag{row.x + row.w - 196, row.y + 12, 186, 30};
            fill_rounded_rect(renderer_, tag, 15, kChipBg);
            draw_rounded_rect(renderer_, tag, 15, 1, {fc.r, fc.g, fc.b, 120});
            fill_rounded_rect(renderer_, {tag.x + 10, tag.y + 11, 8, 8}, 4, fc);
            render_text(renderer_, text_cache_, FontRole::Hint, fname,
                        tag.x + 24, tag.y + 4, kTextSoft, tag.w - 32);
        }
        draw_scrollbar(renderer_, left_panel.x + left_panel.w - 14, kRowTop,
                       g_rows * kGameRowH - 8, gfirst, g_rows, gn);
    }

    // Cột phải: danh sách folder + "Chưa phân loại" + "+ Tạo folder mới"
    std::vector<std::string> options;
    std::vector<SDL_Color> opt_colors;
    for (const auto& kv : store_.folders) {
        options.push_back(kv.first);
        opt_colors.push_back(folder_color(kv.first));
    }
    options.push_back(std::string(kUnassigned) + " (bỏ khỏi folder)");
    opt_colors.push_back(kUnassignedColor);
    options.push_back("+ Tạo folder mới");
    opt_colors.push_back(kAccent);

    constexpr int kFolderRowH = 58;
    const int alert_h = pending_delete_.empty() ? 0 : 52;  // khung "Bấm - lần nữa để xóa" ở đáy cột phải
    const int o_rows = std::max(1, (kPanelY + kPanelH - kRowTop - 8 - alert_h) / kFolderRowH);
    const int on = static_cast<int>(options.size());
    const int ofirst = first_visible(assign_folder_sel_, on, o_rows);
    for (int i = ofirst; i < std::min(on, ofirst + o_rows); ++i) {
        const int y = kRowTop + (i - ofirst) * kFolderRowH;
        const bool sel = i == assign_folder_sel_;
        const bool active_sel = sel && assign_focus_folders_;
        const bool is_create = i == on - 1;

        SDL_Rect row{right_panel.x + 12, y, right_panel.w - 34, kFolderRowH - 6};
        SDL_Color bg = sel ? kRowSelBg : (is_create ? SDL_Color{15, 32, 46, 210} : kRowBg);
        fill_rounded_rect(renderer_, row, 10, bg);
        if (sel) {
            draw_rounded_rect(renderer_, row, 10, active_sel ? 2 : 1, active_sel ? kAccent : kDim);
        } else if (is_create) {
            draw_rounded_rect(renderer_, row, 10, 1, {0, 212, 255, 95});
        }

        if (!is_create) {
            fill_rounded_rect(renderer_, {row.x + 14, row.y + (row.h - 12) / 2, 12, 12}, 6, opt_colors[i]);
        }
        const int tx = is_create ? (row.x + 16) : (row.x + 36);
        const SDL_Color tc = is_create ? kAccent : (active_sel ? kWhite : kTextSoft);
        render_text(renderer_, text_cache_, is_create ? FontRole::Bold : FontRole::Regular,
                    options[i], tx, row.y + 14, tc, row.w - (tx - row.x) - 14);
    }
    draw_scrollbar(renderer_, right_panel.x + right_panel.w - 14, kRowTop,
                   o_rows * kFolderRowH - 8, ofirst, o_rows, on);

    if (!pending_delete_.empty()) {
        SDL_Rect alert{right_panel.x + 12, right_panel.y + right_panel.h - 50, right_panel.w - 24, 40};
        fill_rounded_rect(renderer_, alert, 10, kErrorBg);
        draw_rounded_rect(renderer_, alert, 10, 1, kError);
        render_text(renderer_, text_cache_, FontRole::Hint, "Bấm - lần nữa để xóa \"" + pending_delete_ + "\"",
                    alert.x + alert.w / 2, alert.y + 9, kError, alert.w - 24, true);
    }

    if (assign_focus_folders_) {
        const int folders_n = static_cast<int>(store_.folders.size());
        const bool real_folder = assign_folder_sel_ < folders_n;
        const char* a_label = real_folder ? "Gán vào folder"
                                          : (assign_folder_sel_ == folders_n ? "Bỏ khỏi folder" : "Tạo folder");
        std::vector<HintItem> hints = {{"A", a_label, true}};
        if (real_folder) {
            hints.push_back({"ZR", "Đổi tên", false});
            hints.push_back({"-", "Xóa", false});
        }
        hints.push_back({"<", "Cột game", false});
        hints.push_back({"B", "Quay lại", false});
        hints.push_back({"X", "Làm mới", false});
        render_footer_items(renderer_, text_cache_, hints);
    } else {
        render_footer_items(renderer_, text_cache_, {
                                                        {"A", "Chọn folder", true},
                                                        {"L/R", "Trang", false},
                                                        {"B", "Quay lại", false},
                                                        {"X", "Làm mới", false},
                                                    });
    }
}

// ---------------------------------------------------------------------------
// Vẽ chung

void App::draw_header(const std::string& title) {
    SDL_Rect bar{0, 0, kScreenW, kHeaderH};
    SDL_SetRenderDrawColor(renderer_, kBarBg.r, kBarBg.g, kBarBg.b, kBarBg.a);
    SDL_RenderFillRect(renderer_, &bar);
    SDL_SetRenderDrawColor(renderer_, kBorder.r, kBorder.g, kBorder.b, 200);
    SDL_Rect sep{0, kHeaderH - 1, kScreenW, 1};
    SDL_RenderFillRect(renderer_, &sep);

    // Pill tên ảnh nền ở góc phải (chấm màu nhấn + tên), đổi bằng L/R ở màn chọn folder.
    int right = kScreenW - 36;
    const std::string bg_name = truncate_cached(FontRole::Hint, backdrop_.name(), 260);
    const int bw = text_width(g_ui.font_hint, bg_name);
    if (bw > 0) {
        SDL_Rect pill{right - (bw + 46), 20, bw + 46, 34};
        fill_rounded_rect(renderer_, pill, 17, kChipBg);
        draw_rounded_rect(renderer_, pill, 17, 1, {kAccent.r, kAccent.g, kAccent.b, 110});
        fill_rounded_rect(renderer_, {pill.x + 15, pill.y + 12, 10, 10}, 5, kAccent);
        render_text(renderer_, text_cache_, FontRole::Hint, bg_name, pill.x + 33, pill.y + 6, kTextSoft);
        right = pill.x - 12;
    }

    if (!status_.empty()) {
        const std::string& shown = truncate_cached(FontRole::Hint, status_, 330);
        const int sw = text_width(g_ui.font_hint, shown);
        const int pill_w = std::min(360, sw + 30);
        SDL_Rect pill{right - pill_w, 20, pill_w, 34};
        const bool is_warn = status_.find("Lỗi") != std::string::npos ||
                             status_.find("hỏng") != std::string::npos ||
                             status_.find("Không") != std::string::npos;
        fill_rounded_rect(renderer_, pill, 17, is_warn ? kErrorBg : kRowBg);
        draw_rounded_rect(renderer_, pill, 17, 1, is_warn ? kError : kBorder);
        render_text(renderer_, text_cache_, FontRole::Hint, shown,
                    pill.x + 15, pill.y + 6, is_warn ? kError : kTextSoft);
        right = pill.x - 12;
    }

    // Thanh nhấn Cyan bên trái tiêu đề; tiêu đề cắt "..." để không đè lên các pill bên phải.
    fill_rounded_rect(renderer_, {36, 22, 5, 30}, 2, kAccent);
    render_text(renderer_, text_cache_, FontRole::Title, title, 54, 19, kWhite, std::max(240, right - 24 - 54));
}

void App::clear_text_cache() {
    for (auto& kv : text_cache_) {
        if (kv.second) SDL_DestroyTexture(kv.second);
    }
    text_cache_.clear();
    g_ui.trunc_cache.clear();
}
