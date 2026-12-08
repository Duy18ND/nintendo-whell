#pragma once
#include "games.h"
#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>
#include <unordered_map>
#include <vector>

// Dải thẻ ngang kiểu "case opening". Mỗi thẻ qua vạch: tiếng "tách" (sound.h) + nhịp rung (rumble.h).
class CaseWheel {
public:
    // Gọi lại sau mỗi lần games_refresh (con trỏ cũ hỏng). Không gọi khi đang quay.
    // Gọi set_items({}) trước khi hủy renderer để giải phóng texture tên.
    void set_items(std::vector<GameEntry*> items);
    void set_folder_color(SDL_Color color);  // màu viền thẻ theo folder (DESIGN-UI.md)
    bool spin();                       // false nếu không có game. Chọn winner trước bằng randomGet64.
    void update(double dt_seconds);    // easing-out, tổng 6-8 giây
    void render(SDL_Renderer* r, TTF_Font* font);
    bool finished() const { return state_ == State::Finished; }
    GameEntry* winner() const { return winner_; }

private:
    enum class State { Idle, Spinning, Finished };

    void build_strip();
    SDL_Texture* name_texture(SDL_Renderer* r, TTF_Font* font, const GameEntry& g);
    void clear_name_cache();

    State state_ = State::Idle;
    std::vector<GameEntry*> items_;
    GameEntry* winner_ = nullptr;
    double elapsed_ = 0.0;
    double duration_ = 7.0;
    double start_offset_ = 0.0;
    double end_offset_ = 0.0;
    double offset_ = 0.0;
    int repeats_ = 40;     // số lần lặp danh sách trong dải (khi danh sách ngắn)

    std::vector<int> strip_;     // chỉ số vào items_ cho từng thẻ trên dải
    int target_ = 0;             // vị trí thẻ trúng trên dải
    long last_card_ = 0;         // thẻ đang nằm dưới vạch ở khung trước (để phát tiếng tách)
    double flash_ = 0.0;         // 1 -> 0: chớp sáng ở vạch khi thẻ vừa qua
    SDL_Color folder_color_{0, 212, 255, 255};
    std::unordered_map<u64, SDL_Texture*> name_cache_;
    SDL_Texture* empty_tex_ = nullptr;   // chữ "Folder này chưa có game" (tạo 1 lần, giải phóng cùng name_cache_)
};
