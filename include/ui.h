#pragma once
#include "games.h"
#include "folders.h"
#include "wheel.h"
#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>

enum class Screen { FolderSelect, Wheel, Result, Assign };

class App {
public:
    bool init();
    void run();       // vòng lặp chính, thoát khi bấm + hoặc appletMainLoop trả false
    void shutdown();

private:
    void refresh_games();   // gọi khi mở app, khi vào màn hình quay, và khi bấm X
    void handle_input();
    void update(double dt);
    void render();

    SDL_Window* window_ = nullptr;
    SDL_Renderer* renderer_ = nullptr;
    TTF_Font* font_ = nullptr;
    Screen screen_ = Screen::FolderSelect;
    std::vector<GameEntry> games_;
    FolderStore store_;
    CaseWheel wheel_;
    bool running_ = true;
};
