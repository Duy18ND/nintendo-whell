#pragma once
#include "games.h"
#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>
#include <vector>

// Dải thẻ ngang kiểu "case opening". KHÔNG có âm thanh.
class CaseWheel {
public:
    void set_items(std::vector<GameEntry*> items);
    bool spin();                       // false nếu không có game. Chọn winner trước bằng randomGet64.
    void update(double dt_seconds);    // easing-out, tổng 6-8 giây
    void render(SDL_Renderer* r, TTF_Font* font);
    bool finished() const { return state_ == State::Finished; }
    GameEntry* winner() const { return winner_; }

private:
    enum class State { Idle, Spinning, Finished };
    State state_ = State::Idle;
    std::vector<GameEntry*> items_;
    GameEntry* winner_ = nullptr;
    double elapsed_ = 0.0;
    double duration_ = 7.0;
    double start_offset_ = 0.0;
    double end_offset_ = 0.0;
    double offset_ = 0.0;
    int repeats_ = 40;     // số lần lặp danh sách trong dải
};
