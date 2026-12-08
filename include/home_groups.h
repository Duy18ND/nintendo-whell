#pragma once
#include "games.h"
#include <string>
#include <vector>

// Nhóm (Groups) của màn HOME (có từ firmware 14.0.0).
// libnx không có API cho nhóm. Theo switchbrew (trang SystemSaveData), qlaunch có system save
// 0x8000000000001011 mount tên "group:/", chứa "savedata.dat"; định dạng file CHƯA được công bố.
//
// Bước hiện tại: CHỈ ĐỌC. Chép mọi file trong save đó ra sdmc:/switch/wheel/home_groups/ cùng log.txt
// (mã lỗi từng bước) và games.txt (title ID + tên game đang cài) để phân tích định dạng.
// KHÔNG BAO GIỜ ghi vào save hệ thống (libnx fs.h: ghi hỏng SystemSaveData có thể brick máy).
//
// Trả true nếu chép được ít nhất một file. message: câu ngắn tiếng Việt để hiện trên header.
bool home_groups_dump(const std::vector<GameEntry>& games, std::string& message);
