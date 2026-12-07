#include "games.h"

// Stub (lượt 1). Triển khai ở giai đoạn 1. Đọc header ns.h trước khi viết.

bool games_init() { return true; }
void games_exit() {}
bool games_refresh(std::vector<GameEntry>& games) { games.clear(); return true; }
bool games_ensure_texture(SDL_Renderer*, GameEntry&, int) { return false; }
void games_free_textures(std::vector<GameEntry>& games) {
    for (auto& g : games) {
        if (g.icon) { SDL_DestroyTexture(g.icon); g.icon = nullptr; }
    }
}
