#pragma once
#include "backdrop.h"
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

    // Input / render theo màn hình
    void input_folder_select(u64 down);
    void input_wheel(u64 down);
    void input_result(u64 down);
    void input_assign(u64 down);
    void render_folder_select();
    void render_wheel();
    void render_result();
    void render_assign();

    // Điều hướng
    void enter_wheel(const std::string& folder);
    void enter_assign();
    void reload_wheel_items();     // game của current_folder_ -> wheel_
    void rebuild_folder_list();    // folder_names_ / folder_counts_ / folder_of_
    void save_store();
    bool ask_folder_name(std::string& out, const std::string& initial, const char* ok_text);  // bàn phím ảo (swkbd)

    // Thêm / sửa / xóa folder: dùng chung cho FolderSelect và cột folder của Assign (cùng phím, cùng thông báo).
    bool create_folder(std::string& out_name);                              // A trên hàng "+ Tạo folder mới"
    bool rename_folder(const std::string& old_name, std::string& out_name);  // ZR
    void delete_folder(const std::string& name);                            // - bấm 2 lần
    int store_index_of(const std::string& name) const;   // vị trí trong store_.folders (cột folder của Assign)

    // Vẽ chung
    void draw_header(const std::string& title);
    void clear_text_cache();

    SDL_Window* window_ = nullptr;
    SDL_Renderer* renderer_ = nullptr;
    TTF_Font* font_ = nullptr;
    Screen screen_ = Screen::FolderSelect;
    std::vector<GameEntry> games_;
    FolderStore store_;
    CaseWheel wheel_;
    Backdrop backdrop_;     // ảnh nền romfs (L/R đổi), vignette, hạt ambient
    bool running_ = true;

    PadState pad_{};
    bool pl_ready_ = false;
    bool games_ready_ = false;
    std::string status_;   // thông báo ngắn ở đầu màn hình
    std::unordered_map<std::string, SDL_Texture*> text_cache_;

    // FolderSelect
    std::vector<std::string> folder_names_;
    std::vector<size_t> folder_counts_;
    int folder_sel_ = 0;
    std::string pending_delete_;   // bấm - lần 2 để xóa folder này

    // Wheel / Result
    std::string current_folder_;
    bool spin_active_ = false;     // đã bấm quay, chưa chuyển sang Result
    std::string result_error_;     // lỗi / trạng thái mở game hiện ở màn Result
    bool launching_ = false;       // đã gửi lệnh mở game, đang chờ hệ thống đóng app
    Uint64 launch_started_ms_ = 0;
    bool needs_refresh_ = false;   // game trúng không còn chơi được: quét lại khi rời màn Result

    // Assign
    std::unordered_map<u64, std::string> folder_of_;  // title ID -> folder hiện tại
    int assign_game_sel_ = 0;
    int assign_folder_sel_ = 0;
    bool assign_focus_folders_ = false;
};
