#pragma once
#include "games.h"
#include <map>
#include <string>
#include <vector>

// Folder ảo: game không nằm trong folder nào. KHÔNG bao giờ được ghi vào JSON.
constexpr const char* kUnassigned = "Chưa phân loại";

struct FolderStore {
    std::map<std::string, std::vector<u64>> folders;  // tên folder -> danh sách title ID
};

// Thiếu hoặc hỏng file: store rỗng, trả false, KHÔNG crash.
bool folders_load(FolderStore& s);
bool folders_save(const FolderStore& s);

// Danh sách tên folder để hiển thị (gồm kUnassigned nếu còn game chưa gán).
std::vector<std::string> folders_names(const FolderStore& s, const std::vector<GameEntry>& games);

// Game thuộc folder (chỉ game đang cài). kUnassigned = game chưa nằm trong folder nào.
std::vector<GameEntry*> folders_resolve(const FolderStore& s, const std::string& folder,
                                        std::vector<GameEntry>& games);

// Gán game vào folder (gỡ khỏi folder cũ). folder = kUnassigned: chỉ gỡ. Folder chưa có thì tạo.
// Title ID của game đã xóa (không truyền vào đây) vẫn được giữ nguyên trong store.
void folders_assign(FolderStore& s, u64 title_id, const std::string& folder);
