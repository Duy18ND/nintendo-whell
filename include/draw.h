#pragma once
#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>
#include <string>

// Hàm vẽ dùng chung cho ui.cpp và wheel.cpp. Chỉ dùng SDL_RenderFillRect (bo góc vẽ theo dòng quét),
// không phụ thuộc SDL_RenderGeometry trên driver Switch.

void fill_rounded_rect(SDL_Renderer* r, const SDL_Rect& rect, int radius, SDL_Color c);
void draw_rounded_rect(SDL_Renderer* r, const SDL_Rect& rect, int radius, int thickness, SDL_Color c);

// Bỏ một ký tự UTF-8 ở cuối chuỗi (không cắt giữa các byte của một ký tự có dấu).
void utf8_pop_back(std::string& s);
// Độ rộng chuỗi UTF-8 theo pixel (0 nếu font null hoặc chuỗi rỗng).
int text_width(TTF_Font* font, const std::string& s);
// Cắt bớt ký tự cuối rồi luôn thêm "..." sao cho vừa max_w.
std::string ellipsize(TTF_Font* font, std::string s, int max_w);
// Như ellipsize nhưng giữ nguyên chuỗi nếu đã vừa max_w.
std::string truncate_ellipsis(TTF_Font* font, const std::string& text, int max_w);
