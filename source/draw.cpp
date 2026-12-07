#include "draw.h"

#include <algorithm>
#include <cmath>

namespace {

// Khoảng lùi vào của góc bo ở dòng dy (tính từ mép) cho bán kính radius.
int corner_dx(int radius, int dy) {
    if (radius <= 0) return 0;
    const double y = static_cast<double>(radius) - 0.5 - static_cast<double>(dy);
    const double r = static_cast<double>(radius);
    const double under = r * r - y * y;
    if (under <= 0.0) return radius;
    return std::max(0, static_cast<int>(std::floor(r - std::sqrt(under))));
}

}  // namespace

void fill_rounded_rect(SDL_Renderer* r, const SDL_Rect& rect, int radius, SDL_Color c) {
    if (rect.w <= 0 || rect.h <= 0 || c.a == 0) return;
    const int rad = std::min(radius, std::min(rect.w / 2, rect.h / 2));
    SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a);
    if (rad <= 0) {
        SDL_RenderFillRect(r, &rect);
        return;
    }
    if (rect.h > 2 * rad) {
        SDL_Rect mid{rect.x, rect.y + rad, rect.w, rect.h - 2 * rad};
        SDL_RenderFillRect(r, &mid);
    }
    for (int dy = 0; dy < rad; ++dy) {
        const int dx = corner_dx(rad, dy);
        const int w = rect.w - 2 * dx;
        if (w <= 0) continue;
        SDL_Rect top{rect.x + dx, rect.y + dy, w, 1};
        SDL_Rect bot{rect.x + dx, rect.y + rect.h - 1 - dy, w, 1};
        SDL_RenderFillRect(r, &top);
        SDL_RenderFillRect(r, &bot);
    }
}

void draw_rounded_rect(SDL_Renderer* r, const SDL_Rect& rect, int radius, int thickness, SDL_Color c) {
    if (rect.w <= 0 || rect.h <= 0 || thickness <= 0 || c.a == 0) return;
    const int rad = std::min(radius, std::min(rect.w / 2, rect.h / 2));
    const int t = std::min(thickness, std::min(rect.w / 2, rect.h / 2));
    SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a);

    if (rect.w > 2 * rad) {
        SDL_Rect top{rect.x + rad, rect.y, rect.w - 2 * rad, t};
        SDL_Rect bot{rect.x + rad, rect.y + rect.h - t, rect.w - 2 * rad, t};
        SDL_RenderFillRect(r, &top);
        SDL_RenderFillRect(r, &bot);
    }
    if (rect.h > 2 * rad) {
        SDL_Rect left{rect.x, rect.y + rad, t, rect.h - 2 * rad};
        SDL_Rect right{rect.x + rect.w - t, rect.y + rad, t, rect.h - 2 * rad};
        SDL_RenderFillRect(r, &left);
        SDL_RenderFillRect(r, &right);
    }
    const int inner_rad = std::max(0, rad - t);
    for (int dy = 0; dy < rad; ++dy) {
        const int dx_out = corner_dx(rad, dy);
        const int dx_in = (dy < t) ? rad : std::max(dx_out + t, t + corner_dx(inner_rad, dy - t));
        const int seg_w = std::min(rad, dx_in) - dx_out;
        if (seg_w <= 0) continue;
        SDL_Rect tl{rect.x + dx_out, rect.y + dy, seg_w, 1};
        SDL_Rect tr{rect.x + rect.w - dx_out - seg_w, rect.y + dy, seg_w, 1};
        SDL_Rect bl{rect.x + dx_out, rect.y + rect.h - 1 - dy, seg_w, 1};
        SDL_Rect br{rect.x + rect.w - dx_out - seg_w, rect.y + rect.h - 1 - dy, seg_w, 1};
        SDL_RenderFillRect(r, &tl);
        SDL_RenderFillRect(r, &tr);
        SDL_RenderFillRect(r, &bl);
        SDL_RenderFillRect(r, &br);
    }
}

void utf8_pop_back(std::string& s) {
    while (!s.empty()) {
        const unsigned char ch = static_cast<unsigned char>(s.back());
        s.pop_back();
        if ((ch & 0xC0) != 0x80) break;  // dừng sau khi bỏ xong byte đầu của ký tự
    }
}

int text_width(TTF_Font* font, const std::string& s) {
    int w = 0, h = 0;
    if (!font || s.empty()) return 0;
    TTF_SizeUTF8(font, s.c_str(), &w, &h);
    return w;
}

std::string ellipsize(TTF_Font* font, std::string s, int max_w) {
    static constexpr const char* kDots = "...";
    while (!s.empty() && text_width(font, s + kDots) > max_w) {
        utf8_pop_back(s);
        while (!s.empty() && s.back() == ' ') s.pop_back();
    }
    return s.empty() ? std::string(kDots) : s + kDots;
}

std::string truncate_ellipsis(TTF_Font* font, const std::string& text, int max_w) {
    if (!font || max_w <= 0 || text_width(font, text) <= max_w) return text;
    return ellipsize(font, text, max_w);
}
