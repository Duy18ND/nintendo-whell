#pragma once
#include <switch.h>
#include <SDL2/SDL.h>
#include <string>
#include <vector>
#include <cstdint>

struct GameEntry {
    u64 title_id = 0;
    std::string name;
    std::string author;
    u32 version = 0;                 // dùng để làm mới cache icon khi game cập nhật
    std::vector<uint8_t> icon_jpeg;  // dữ liệu JPEG thô (có thể rỗng)
    SDL_Texture* icon = nullptr;     // texture đã thu nhỏ, tạo bởi games_ensure_texture
    bool icon_failed = false;        // giải mã icon lỗi: không thử lại mỗi khung (task 6, xem STATUS.md)
};

bool games_init();
void games_exit();

// Quét lại danh sách. Chỉ trả game đang cài thật sự (loại game archived).
// Giữ texture cũ nếu title_id + version không đổi.
// TODO(verify): hàm lọc game archived trong ns.h (xem STATUS.md).
bool games_refresh(std::vector<GameEntry>& games);

// Kiểm tra lại một game ngay lúc gọi (đọc lại trạng thái thẻ): còn cài thật sự / thẻ còn cắm.
// Dùng bởi launcher trước khi mở game. Thêm ở task 4 (xem STATUS.md).
bool games_is_launchable(u64 title_id);

bool games_ensure_texture(SDL_Renderer* r, GameEntry& g, int size /* 128 */);
void games_free_textures(std::vector<GameEntry>& games);
