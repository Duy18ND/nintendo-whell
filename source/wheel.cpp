#include "wheel.h"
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
constexpr int kCardH = 230;
constexpr int kGap = 12;
constexpr int kPitch = kCardW + kGap;
constexpr int kStripY = 330 - kCardH / 2;  // mép trên dải
constexpr int kIconSize = 128;
constexpr int kMinStrip = 60;
constexpr int kMaxStrip = 110;
constexpr int kTailCards = 5;
constexpr int kStartCard = 3;  // lúc bắt đầu, thẻ số 3 nằm dưới vạch (có thẻ ở hai bên)
constexpr int kMaxTextureLoadsPerFrame = 3;

constexpr SDL_Color kBg{12, 16, 24, 255};
constexpr SDL_Color kCard{30, 36, 50, 255};
constexpr SDL_Color kCardBorder{58, 68, 90, 255};
constexpr SDL_Color kAccent{0, 200, 230, 255};
constexpr SDL_Color kText{235, 238, 245, 255};
constexpr SDL_Color kDim{140, 148, 165, 255};

// Số thực ngẫu nhiên trong [0, 1) từ randomGet64 (switch/kernel/random.h).
double rand01() {
    return static_cast<double>(randomGet64() >> 11) * (1.0 / 9007199254740992.0);
}
int rand_below(int n) {
    return n <= 1 ? 0 : static_cast<int>(randomGet64() % static_cast<u64>(n));
}

double ease_out_quart(double t) {
    const double u = 1.0 - t;
    return 1.0 - u * u * u * u;
}

long card_under(double offset) {
    return static_cast<long>(std::floor(offset / kPitch));
}

void fill_triangle(SDL_Renderer* r, float x0, float y0, float x1, float y1, float x2, float y2, SDL_Color c) {
    SDL_Vertex v[3];
    const float xs[3] = {x0, x1, x2};
    const float ys[3] = {y0, y1, y2};
    for (int i = 0; i < 3; ++i) {
        v[i].position = {xs[i], ys[i]};
        v[i].color = c;
        v[i].tex_coord = {0.f, 0.f};
    }
    SDL_RenderGeometry(r, nullptr, v, 3, nullptr, 0);
}

}  // namespace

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
    }

    if (t >= 1.0) {
        offset_ = end_offset_;
        state_ = State::Finished;
        sound_win();
        rumble_win();
    }
}

void CaseWheel::render(SDL_Renderer* r, TTF_Font* font) {
    if (items_.empty() || strip_.empty()) {
        if (font) {
            if (SDL_Surface* s = TTF_RenderUTF8_Blended(font, "Folder này chưa có game", kDim)) {
                SDL_Texture* t = SDL_CreateTextureFromSurface(r, s);
                SDL_Rect dst{kCenterX - s->w / 2, kStripY + kCardH / 2 - s->h / 2, s->w, s->h};
                SDL_FreeSurface(s);
                if (t) {
                    SDL_RenderCopy(r, t, nullptr, &dst);
                    SDL_DestroyTexture(t);
                }
            }
        }
        return;
    }

    // Nền dải
    SDL_SetRenderDrawColor(r, 18, 23, 34, 255);
    SDL_Rect band{0, kStripY - 16, kScreenW, kCardH + 32};
    SDL_RenderFillRect(r, &band);

    // Chỉ vẽ thẻ nằm trong màn hình.
    const long first = std::max(0L, static_cast<long>(std::floor((offset_ - kCenterX) / kPitch)) - 1);
    const long last = std::min(static_cast<long>(strip_.size()) - 1,
                               static_cast<long>(std::ceil((offset_ + kCenterX) / kPitch)) + 1);
    int loads = 0;
    for (long i = first; i <= last; ++i) {
        GameEntry* g = items_[static_cast<size_t>(strip_[static_cast<size_t>(i)])];
        const int x = static_cast<int>(std::lround(kCenterX + i * kPitch - offset_));
        SDL_Rect card{x, kStripY, kCardW, kCardH};

        const bool is_winner = state_ == State::Finished && i == target_;
        SDL_SetRenderDrawColor(r, kCard.r, kCard.g, kCard.b, 255);
        SDL_RenderFillRect(r, &card);

        SDL_Rect icon{x + (kCardW - kIconSize) / 2, kStripY + 14, kIconSize, kIconSize};
        if (!g->icon && loads < kMaxTextureLoadsPerFrame) {
            ++loads;
            games_ensure_texture(r, *g, kIconSize);
        }
        if (g->icon) {
            SDL_RenderCopy(r, g->icon, nullptr, &icon);
        } else {
            SDL_SetRenderDrawColor(r, 44, 52, 70, 255);
            SDL_RenderFillRect(r, &icon);
        }

        if (SDL_Texture* t = name_texture(r, font, *g)) {
            int w = 0, h = 0;
            SDL_QueryTexture(t, nullptr, nullptr, &w, &h);
            const int max_h = font ? TTF_FontLineSkip(font) * 2 : h;  // tối đa 2 dòng
            SDL_Rect src{0, 0, w, std::min(h, max_h)};
            SDL_Rect dst{x + (kCardW - w) / 2, icon.y + kIconSize + 10, w, src.h};
            SDL_RenderCopy(r, t, &src, &dst);
        }

        // Viền: thẻ trúng sáng màu nhấn, còn lại viền xám.
        const SDL_Color bc = is_winner ? kAccent : kCardBorder;
        SDL_SetRenderDrawColor(r, bc.r, bc.g, bc.b, 255);
        SDL_RenderDrawRect(r, &card);
        if (is_winner) {
            SDL_Rect inner{card.x + 1, card.y + 1, card.w - 2, card.h - 2};
            SDL_RenderDrawRect(r, &inner);
        }

        // Thẻ xa vạch tối hơn.
        const double dist = std::fabs((x + kCardW / 2.0) - kCenterX) / kCenterX;  // 0 ở giữa, 1 ở mép
        const Uint8 shade = static_cast<Uint8>(std::clamp(dist, 0.0, 1.0) * 130.0);
        if (shade > 0) {
            SDL_SetRenderDrawColor(r, 0, 0, 0, shade);
            SDL_RenderFillRect(r, &card);
        }
    }

    // Hai mép mờ dần vào nền.
    constexpr int kFade = 160;
    constexpr int kSteps = 16;
    for (int s = 0; s < kSteps; ++s) {
        const Uint8 a = static_cast<Uint8>(255 * (kSteps - s) / kSteps);
        const int w = kFade / kSteps;
        SDL_SetRenderDrawColor(r, kBg.r, kBg.g, kBg.b, a);
        SDL_Rect left{s * w, band.y, w, band.h};
        SDL_Rect right{kScreenW - (s + 1) * w, band.y, w, band.h};
        SDL_RenderFillRect(r, &left);
        SDL_RenderFillRect(r, &right);
    }

    // Vạch chỉ giữa + tam giác trên/dưới.
    SDL_SetRenderDrawColor(r, kAccent.r, kAccent.g, kAccent.b, 255);
    SDL_Rect line{kCenterX - 2, band.y, 4, band.h};
    SDL_RenderFillRect(r, &line);
    const float cx = kCenterX;
    const float top = static_cast<float>(band.y);
    const float bot = static_cast<float>(band.y + band.h);
    fill_triangle(r, cx - 12, top - 14, cx + 12, top - 14, cx, top + 2, kAccent);
    fill_triangle(r, cx - 12, bot + 14, cx + 12, bot + 14, cx, bot - 2, kAccent);
}

SDL_Texture* CaseWheel::name_texture(SDL_Renderer* r, TTF_Font* font, const GameEntry& g) {
    auto it = name_cache_.find(g.title_id);
    if (it != name_cache_.end()) return it->second;
    SDL_Texture* t = nullptr;
    if (font && !g.name.empty()) {
        if (SDL_Surface* s = TTF_RenderUTF8_Blended_Wrapped(font, g.name.c_str(), kText, kCardW - 16)) {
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
}
