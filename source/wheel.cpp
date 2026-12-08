#include "wheel.h"
#include "draw.h"
#include "rumble.h"
#include "sound.h"

#include <algorithm>
#include <cmath>

// Dải thẻ case-opening. Toạ độ "dải": thẻ i chiếm [i*kPitch, i*kPitch + kCardW).
// offset_ = toạ độ dải đang nằm dưới vạch giữa màn hình.
//
// Dải không lặp nguyên danh sách L*repeats_ thẻ khi L lớn (200 game x 40 = 8000 thẻ trong 7 giây
// sẽ chạy nhanh đến mức không nhìn thấy gì). Độ dài dải = clamp(L*repeats_, kMinStrip, kMaxStrip):
//   - danh sách ngắn: lặp đúng danh sách, mỗi vòng xáo trộn lại thứ tự;
//   - danh sách dài: mỗi thẻ là một game ngẫu nhiên.
// Thẻ trúng đặt tại target_ = độ dài - kTailCards (gần cuối), dừng lệch ngẫu nhiên trong thẻ.
// Winner chọn TRƯỚC khi quay bằng randomGet64 (đều trên items_).

namespace {

constexpr int kScreenW = 1280;
constexpr int kCenterX = kScreenW / 2;
constexpr int kCardW = 200;
constexpr int kCardH = 236;
constexpr int kCardRadius = 14;
constexpr int kGap = 14;
constexpr int kPitch = kCardW + kGap;
constexpr int kStripY = 344 - kCardH / 2;  // mép trên dải (~1/3 chiều cao, đặt giữa)
constexpr int kIconSize = 128;
constexpr int kMinStrip = 60;
constexpr int kMaxStrip = 110;
constexpr int kTailCards = 5;
constexpr int kStartCard = 3;  // lúc bắt đầu, thẻ số 3 nằm dưới vạch (có thẻ ở hai bên)
constexpr int kMaxTextureLoadsPerFrame = 3;
// Cửa sổ dải: dải kính rộng 980 px ở giữa; thẻ mờ dần và biến mất ở ±kHalfWin quanh vạch.
constexpr int kBandW = 980;
constexpr int kBandX = (kScreenW - kBandW) / 2;
constexpr double kHalfWin = 470.0;
constexpr double kBandAlpha = 205.0;
constexpr double kFlashSec = 0.12;  // chớp sáng ở vạch mỗi khi thẻ qua

constexpr SDL_Color kBandBg{14, 21, 36, 255};
constexpr SDL_Color kBandBorder{32, 46, 72, 255};
constexpr SDL_Color kCard{21, 30, 48, 255};
constexpr SDL_Color kCardTopSheen{29, 41, 64, 255};
constexpr SDL_Color kIconWell{12, 18, 30, 255};
constexpr SDL_Color kAccent{0, 212, 255, 255};
constexpr SDL_Color kText{240, 244, 250, 255};

// Số thực ngẫu nhiên trong [0, 1) từ randomGet64 (switch/kernel/random.h).
double rand01() {
    return static_cast<double>(randomGet64() >> 11) * (1.0 / 9007199254740992.0);
}
int rand_below(int n) {
    return n <= 1 ? 0 : static_cast<int>(randomGet64() % static_cast<u64>(n));
}

double smoothstep(double e0, double e1, double x) {
    const double t = std::clamp((x - e0) / (e1 - e0), 0.0, 1.0);
    return t * t * (3.0 - 2.0 * t);
}

double ease_out_quart(double t) {
    const double u = 1.0 - t;
    return 1.0 - u * u * u * u;
}

long card_under(double offset) {
    return static_cast<long>(std::floor(offset / kPitch));
}

// Vẽ tam giác bằng dải ngang (không phụ thuộc SDL_RenderGeometry).
void fill_triangle_down(SDL_Renderer* r, int cx, int top_y, int half_w, int h, SDL_Color c) {
    SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a);
    for (int i = 0; i < h; ++i) {
        const double ratio = 1.0 - static_cast<double>(i) / static_cast<double>(std::max(1, h - 1));
        const int hw = std::max(1, static_cast<int>(std::lround(half_w * ratio)));
        SDL_Rect row{cx - hw, top_y + i, hw * 2, 1};
        SDL_RenderFillRect(r, &row);
    }
}

void fill_triangle_up(SDL_Renderer* r, int cx, int bot_y, int half_w, int h, SDL_Color c) {
    SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a);
    for (int i = 0; i < h; ++i) {
        const double ratio = 1.0 - static_cast<double>(i) / static_cast<double>(std::max(1, h - 1));
        const int hw = std::max(1, static_cast<int>(std::lround(half_w * ratio)));
        SDL_Rect row{cx - hw, bot_y - i, hw * 2, 1};
        SDL_RenderFillRect(r, &row);
    }
}

SDL_Color mix_color(SDL_Color a, SDL_Color b, double t) {
    t = std::clamp(t, 0.0, 1.0);
    return {
        static_cast<Uint8>(std::lround(a.r + (b.r - a.r) * t)),
        static_cast<Uint8>(std::lround(a.g + (b.g - a.g) * t)),
        static_cast<Uint8>(std::lround(a.b + (b.b - a.b) * t)),
        static_cast<Uint8>(std::lround(a.a + (b.a - a.a) * t)),
    };
}

// Chia tên game thành tối đa 2 dòng vừa với max_w; nếu còn dư thì cắt thêm "...".
std::string wrap_two_lines(TTF_Font* font, const std::string& name, int max_w) {
    if (!font || name.empty()) return "";
    if (text_width(font, name) <= max_w) return name;

    std::vector<std::string> words;
    size_t pos = 0;
    while (pos < name.size()) {
        while (pos < name.size() && (name[pos] == ' ' || name[pos] == '\n' || name[pos] == '\t')) ++pos;
        if (pos >= name.size()) break;
        size_t end = pos;
        while (end < name.size() && name[end] != ' ' && name[end] != '\n' && name[end] != '\t') ++end;
        words.push_back(name.substr(pos, end - pos));
        pos = end;
    }
    if (words.empty()) return "";

    std::string line1;
    size_t idx = 0;
    while (idx < words.size()) {
        std::string cand = line1.empty() ? words[idx] : line1 + " " + words[idx];
        if (text_width(font, cand) <= max_w) {
            line1 = std::move(cand);
            ++idx;
        } else {
            break;
        }
    }
    if (line1.empty()) {
        // Từ đầu tiên dài hơn cả chiều rộng thẻ: cắt theo ký tự UTF-8 sang dòng 2.
        std::string w0 = words[0];
        std::string head = w0;
        while (!head.empty() && text_width(font, head) > max_w) utf8_pop_back(head);
        if (head.empty()) return ellipsize(font, w0, max_w);
        line1 = head;
        std::string rem = w0.substr(head.size());
        for (size_t k = 1; k < words.size(); ++k) rem += " " + words[k];
        if (text_width(font, rem) <= max_w) return line1 + "\n" + rem;
        return line1 + "\n" + ellipsize(font, std::move(rem), max_w);
    }

    if (idx >= words.size()) return line1;

    std::string line2;
    bool overflow = false;
    while (idx < words.size()) {
        std::string cand = line2.empty() ? words[idx] : line2 + " " + words[idx];
        if (text_width(font, cand) <= max_w) {
            line2 = std::move(cand);
            ++idx;
        } else {
            overflow = true;
            if (line2.empty()) line2 = words[idx];
            break;
        }
    }
    if (overflow) {
        line2 = ellipsize(font, std::move(line2), max_w);
    }
    return line1 + "\n" + line2;
}

}  // namespace

void CaseWheel::set_folder_color(SDL_Color color) {
    folder_color_ = color;
}

void CaseWheel::set_items(std::vector<GameEntry*> items) {
    items_ = std::move(items);
    items_.erase(std::remove(items_.begin(), items_.end(), nullptr), items_.end());
    clear_name_cache();
    strip_.clear();
    winner_ = nullptr;
    state_ = State::Idle;
    elapsed_ = 0.0;
    offset_ = kStartCard * kPitch + kCardW / 2.0;
    if (!items_.empty()) build_strip();  // dải tĩnh để có gì đó hiển thị trước khi quay
}

void CaseWheel::build_strip() {
    const int n = static_cast<int>(items_.size());
    const int len = std::clamp(n * repeats_, kMinStrip, kMaxStrip);
    strip_.assign(static_cast<size_t>(len), 0);

    if (n * repeats_ <= kMaxStrip) {
        // Lặp danh sách, mỗi vòng xáo trộn (Fisher-Yates với randomGet64).
        std::vector<int> order(static_cast<size_t>(n));
        for (int i = 0; i < n; ++i) order[static_cast<size_t>(i)] = i;
        for (int pos = 0; pos < len; pos += n) {
            for (int i = n - 1; i > 0; --i) std::swap(order[static_cast<size_t>(i)], order[static_cast<size_t>(rand_below(i + 1))]);
            for (int i = 0; i < n && pos + i < len; ++i) strip_[static_cast<size_t>(pos + i)] = order[static_cast<size_t>(i)];
        }
    } else {
        for (int i = 0; i < len; ++i) strip_[static_cast<size_t>(i)] = rand_below(n);
    }
    target_ = len - kTailCards;
}

bool CaseWheel::spin() {
    if (items_.empty() || state_ == State::Spinning) return false;

    const int win = rand_below(static_cast<int>(items_.size()));
    winner_ = items_[static_cast<size_t>(win)];
    build_strip();
    strip_[static_cast<size_t>(target_)] = win;

    start_offset_ = kStartCard * kPitch + kCardW / 2.0;
    // Dừng lệch ngẫu nhiên trong thẻ, chừa 10% mỗi mép để không gây tranh cãi "trúng thẻ nào".
    end_offset_ = target_ * kPitch + kCardW * (0.1 + 0.8 * rand01());
    duration_ = 6.0 + 2.0 * rand01();
    elapsed_ = 0.0;
    offset_ = start_offset_;
    last_card_ = card_under(offset_);
    state_ = State::Spinning;
    return true;
}

void CaseWheel::update(double dt) {
    if (flash_ > 0.0) flash_ = std::max(0.0, flash_ - std::max(0.0, dt) / kFlashSec);
    if (state_ != State::Spinning) return;
    elapsed_ += std::max(0.0, dt);
    double t = elapsed_ / duration_;
    if (t >= 1.0) t = 1.0;

    offset_ = start_offset_ + (end_offset_ - start_offset_) * ease_out_quart(t);

    const long card = card_under(offset_);
    if (card != last_card_) {
        last_card_ = card;
        const double u = 1.0 - t;
        const double speed = u * u * u;  // tốc độ chuẩn hoá: đạo hàm ease_out_quart / 4
        sound_tick(speed);
        rumble_tick(speed);
        flash_ = 1.0;
    }

    if (t >= 1.0) {
        offset_ = end_offset_;
        state_ = State::Finished;
        sound_win();
        rumble_win();
    }
}

void CaseWheel::render(SDL_Renderer* r, TTF_Font* font) {
    // Dải kính tối trong mờ (~1/3 chiều cao). Hai đầu tan dần vào ảnh nền thay vì phủ khối màu đặc,
    // nên nhân vật hai bên ảnh nền vẫn lộ ra. Chỉ dùng SDL_RenderFillRect (các cột dọc 6 px).
    const SDL_Rect band{kBandX, kStripY - 20, kBandW, kCardH + 40};
    constexpr int kFadeW = kBandW * 22 / 100;
    constexpr int kStep = 6;
    for (int x = 0; x < kBandW; x += kStep) {
        const int edge = std::min(x, kBandW - x - kStep);
        const double t = std::clamp(static_cast<double>(edge) / kFadeW, 0.0, 1.0);
        const Uint8 a = static_cast<Uint8>(std::lround(kBandAlpha * t * t * (3.0 - 2.0 * t)));
        if (a == 0) continue;
        SDL_SetRenderDrawColor(r, kBandBg.r, kBandBg.g, kBandBg.b, a);
        SDL_Rect col{band.x + x, band.y, std::min(kStep, kBandW - x), band.h};
        SDL_RenderFillRect(r, &col);
    }

    if (items_.empty() || strip_.empty()) {
        SDL_Rect box{kCenterX - 280, kStripY + kCardH / 2 - 44, 560, 88};
        fill_rounded_rect(r, box, 14, {kCard.r, kCard.g, kCard.b, 225});
        draw_rounded_rect(r, box, 14, 1, kBandBorder);
        // Tạo texture chữ một lần (trước đây tạo + hủy ở mỗi khung hình).
        if (!empty_tex_ && font) {
            if (SDL_Surface* s = TTF_RenderUTF8_Blended(font, "Folder này chưa có game", kText)) {
                empty_tex_ = SDL_CreateTextureFromSurface(r, s);
                SDL_FreeSurface(s);
            }
        }
        if (empty_tex_) {
            int w = 0, h = 0;
            SDL_QueryTexture(empty_tex_, nullptr, nullptr, &w, &h);
            SDL_Rect dst{kCenterX - w / 2, box.y + (box.h - h) / 2, w, h};
            SDL_RenderCopy(r, empty_tex_, nullptr, &dst);
        }
        return;
    }

    // Nạp icon: giải mã JPEG tốn vài ms, nên khi đang quay chỉ nạp 1 icon thẻ đang hiện mỗi khung,
    // cộng 1 icon của các thẻ quanh vị trí dừng (target_ ± 4) để lúc dải chậm lại thẻ đã có hình.
    int loads_left = state_ == State::Spinning ? 1 : kMaxTextureLoadsPerFrame;
    if (state_ == State::Spinning) {
        const long lo = std::max(0L, static_cast<long>(target_) - 4);
        const long hi = std::min(static_cast<long>(strip_.size()) - 1, static_cast<long>(target_) + 4);
        for (long i = lo; i <= hi; ++i) {
            GameEntry* g = items_[static_cast<size_t>(strip_[static_cast<size_t>(i)])];
            if (!g->icon && !g->icon_failed) {
                games_ensure_texture(r, *g, kIconSize);
                break;
            }
        }
    }

    // Chỉ vẽ thẻ nằm trong cửa sổ dải. Mép mờ = alpha của từng thẻ (giống preview), không phủ màu lên ảnh nền.
    const long first = std::max(0L, static_cast<long>(std::floor((offset_ - kHalfWin - kCardW) / kPitch)));
    const long last = std::min(static_cast<long>(strip_.size()) - 1,
                               static_cast<long>(std::ceil((offset_ + kHalfWin) / kPitch)));
    for (long i = first; i <= last; ++i) {
        GameEntry* g = items_[static_cast<size_t>(strip_[static_cast<size_t>(i)])];
        const double left = kCenterX + i * kPitch - offset_;
        const double dx = std::fabs(left + kCardW / 2.0 - kCenterX);
        const double d = dx / kHalfWin;                     // 0 ở vạch, 1 ở mép cửa sổ
        const double fade = 1.0 - smoothstep(0.55, 1.0, d);  // alpha thẻ
        if (fade < 0.02) continue;
        const bool is_winner = state_ == State::Finished && i == target_;
        // Thẻ dưới vạch nhô lên 6 px và sáng hơn; khi đã dừng chỉ thẻ trúng nhô lên.
        const double lift = state_ == State::Finished ? (is_winner ? 1.0 : 0.0)
                                                      : std::max(0.0, 1.0 - dx / (kPitch * 0.7));
        const double focus = std::clamp(1.0 - d * 1.6, 0.0, 1.0);
        const double bright = std::min(1.0, 0.70 + 0.22 * focus + 0.08 * lift);
        const auto A = [fade](double a) { return static_cast<Uint8>(std::lround(std::clamp(a * fade, 0.0, 255.0))); };

        const int x = static_cast<int>(std::lround(left));
        const int y = kStripY - static_cast<int>(std::lround(6.0 * lift));
        SDL_Rect card{x, y, kCardW, kCardH};

        // Thân thẻ kính tối (alpha ~225), sáng nhẹ khi gần vạch
        const SDL_Color body = mix_color(kCard, kCardTopSheen, focus * 0.85);
        fill_rounded_rect(r, card, kCardRadius, {body.r, body.g, body.b, A(228)});

        // Dải màu nhận diện folder ở đỉnh thẻ
        SDL_Rect ribbon{card.x + 18, card.y + 4, card.w - 36, 4};
        const SDL_Color rc = is_winner ? kAccent : folder_color_;
        fill_rounded_rect(r, ribbon, 2, {rc.r, rc.g, rc.b, A(165 + 90 * focus)});

        // Khung chứa icon 128x128
        SDL_Rect well{x + (kCardW - kIconSize) / 2 - 4, y + 14, kIconSize + 8, kIconSize + 8};
        fill_rounded_rect(r, well, 10, {kIconWell.r, kIconWell.g, kIconWell.b, A(235)});
        SDL_Rect icon{well.x + 4, well.y + 4, kIconSize, kIconSize};
        if (!g->icon && !g->icon_failed && loads_left > 0) {
            --loads_left;
            games_ensure_texture(r, *g, kIconSize);
        }
        if (g->icon) {
            // Icon dùng chung với màn Assign/Result: đặt alpha/màu rồi trả lại như cũ.
            const Uint8 b = static_cast<Uint8>(std::lround(255.0 * bright));
            SDL_SetTextureAlphaMod(g->icon, A(255));
            SDL_SetTextureColorMod(g->icon, b, b, b);
            SDL_RenderCopy(r, g->icon, nullptr, &icon);
            SDL_SetTextureAlphaMod(g->icon, 255);
            SDL_SetTextureColorMod(g->icon, 255, 255, 255);
        } else {
            fill_rounded_rect(r, icon, 8, {34, 46, 70, A(255)});
        }
        draw_rounded_rect(r, well, 10, 1, {42, 58, 86, A(180)});

        // Tên game đậm tối đa 2 dòng, cắt "..."
        if (SDL_Texture* t = name_texture(r, font, *g)) {
            int w = 0, h = 0;
            SDL_QueryTexture(t, nullptr, nullptr, &w, &h);
            const int text_area_y = well.y + well.h + 8;
            const int text_area_h = (card.y + card.h - 10) - text_area_y;
            const int draw_h = std::min(h, std::max(0, text_area_h));
            const int draw_y = text_area_y + std::max(0, (text_area_h - draw_h) / 2);
            SDL_Rect src{0, 0, w, draw_h};
            SDL_Rect dst{x + (kCardW - w) / 2, draw_y, w, draw_h};
            SDL_SetTextureAlphaMod(t, A(255.0 * (0.75 + 0.25 * focus)));
            SDL_RenderCopy(r, t, &src, &dst);
        }

        // Viền bo góc theo màu folder (sáng hơn gần vạch, màu nhấn khi là thẻ trúng)
        const SDL_Color base_border = mix_color({48, 62, 88, 255}, folder_color_, 0.45 + 0.55 * std::max(focus, lift));
        const SDL_Color bc = is_winner ? kAccent : base_border;
        const int border_w = (is_winner || lift > 0.5) ? 2 : 1;
        draw_rounded_rect(r, card, kCardRadius, border_w, {bc.r, bc.g, bc.b, A(255)});
    }

    // Vạch chỉ giữa cố định (Cyan) + quầng sáng; chớp sáng ngắn mỗi khi một thẻ qua vạch (flash_).
    const double fl = flash_;
    const int glow_w = 18 + static_cast<int>(std::lround(10.0 * fl));
    SDL_SetRenderDrawColor(r, kAccent.r, kAccent.g, kAccent.b, static_cast<Uint8>(22 + 50 * fl));
    SDL_Rect glow_outer{kCenterX - glow_w / 2, band.y, glow_w, band.h};
    SDL_RenderFillRect(r, &glow_outer);
    SDL_SetRenderDrawColor(r, kAccent.r, kAccent.g, kAccent.b, static_cast<Uint8>(55 + 80 * fl));
    SDL_Rect glow_inner{kCenterX - 5, band.y, 10, band.h};
    SDL_RenderFillRect(r, &glow_inner);

    SDL_SetRenderDrawColor(r, kAccent.r, kAccent.g, kAccent.b, 255);
    SDL_Rect line{kCenterX - 1, band.y, 3, band.h};
    SDL_RenderFillRect(r, &line);
    if (fl > 0.01) {
        SDL_SetRenderDrawColor(r, 255, 255, 255, static_cast<Uint8>(220 * fl));
        SDL_Rect core{kCenterX - 1, band.y, 3, band.h};
        SDL_RenderFillRect(r, &core);
    }

    const int tri = 12 + static_cast<int>(std::lround(3.0 * fl));
    fill_triangle_down(r, kCenterX, band.y - 12, tri, 14, kAccent);
    fill_triangle_up(r, kCenterX, band.y + band.h + 11, tri, 14, kAccent);
}

SDL_Texture* CaseWheel::name_texture(SDL_Renderer* r, TTF_Font* font, const GameEntry& g) {
    auto it = name_cache_.find(g.title_id);
    if (it != name_cache_.end()) return it->second;
    SDL_Texture* t = nullptr;
    if (font && !g.name.empty()) {
        const std::string wrapped = wrap_two_lines(font, g.name, kCardW - 22);
        TTF_SetFontWrappedAlign(font, TTF_WRAPPED_ALIGN_CENTER);
        if (SDL_Surface* s = TTF_RenderUTF8_Blended_Wrapped(font, wrapped.c_str(), kText, kCardW - 14)) {
            t = SDL_CreateTextureFromSurface(r, s);
            SDL_FreeSurface(s);
        }
    }
    name_cache_[g.title_id] = t;
    return t;
}

void CaseWheel::clear_name_cache() {
    for (auto& kv : name_cache_) {
        if (kv.second) SDL_DestroyTexture(kv.second);
    }
    name_cache_.clear();
    if (empty_tex_) {
        SDL_DestroyTexture(empty_tex_);
        empty_tex_ = nullptr;
    }
}
