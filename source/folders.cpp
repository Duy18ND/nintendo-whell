#include "folders.h"

// Stub (lượt 1). Triển khai ở giai đoạn 3.

bool folders_load(FolderStore& s) { s.folders.clear(); return false; }
bool folders_save(const FolderStore&) { return false; }
std::vector<std::string> folders_names(const FolderStore&, const std::vector<GameEntry>&) { return {}; }
std::vector<GameEntry*> folders_resolve(const FolderStore&, const std::string&, std::vector<GameEntry>&) { return {}; }
void folders_assign(FolderStore&, u64, const std::string&) {}
