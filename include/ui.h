#pragma once
#include "games.h"
#include "folders.h"
#include "wheel.h"
#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>
#include <string>
#include <unordered_map>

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

    // Vẽ chung
    void draw_text(const std::string& text, int x, int y, SDL_Color color);
    void draw_footer(const char* hints);
    SDL_Texture* name_texture(const GameEntry& g, int wrap_width);
    void clear_name_cache();

    // Màn hình lưới tạm thời (task 1): kiểm tra dữ liệu game. Task 3 thay bằng FolderSelect thật.
    void render_debug_grid();

    // Task 2: màn quay + kết quả. Tạm thời quay trên toàn bộ game (task 3 đổi sang theo folder).
    void enter_wheel();
    void reload_wheel_items();
    void render_result();

    bool spin_active_ = false;    // đã bấm quay, chưa chuyển sang Result
    std::string result_error_;    // lỗi mở game hiện ở màn Result

    SDL_Window* window_ = nullptr;
    SDL_Renderer* renderer_ = nullptr;
    TTF_Font* font_ = nullptr;
    Screen screen_ = Screen::FolderSelect;
    std::vector<GameEntry> games_;
    FolderStore store_;
    CaseWheel wheel_;
    bool running_ = true;

    PadState pad_{};
    bool pl_ready_ = false;
    bool games_ready_ = false;
    std::string status_;                                // thông báo ngắn ở đầu màn hình
    std::unordered_map<u64, SDL_Texture*> name_cache_;  // texture tên game, xóa khi quét lại
    int grid_sel_ = 0;
    int grid_scroll_row_ = 0;
};
