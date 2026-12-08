#include "home_groups.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <sys/stat.h>

// API đã đối chiếu với libnx 4.12.0 (switch/services/fs.h):
//   fsOpenSaveDataInfoReader / fsSaveDataInfoReaderRead / fsSaveDataInfoReaderClose  (tìm save + uid)
//   fsOpenReadOnlySaveDataFileSystem [2.0.0+]  (ưu tiên: mở chỉ đọc)
//   fsOpen_SystemSaveData                      (dự phòng; vẫn chỉ đọc file, không ghi, không commit)
//   fsFsOpenDirectory / fsDirRead / fsFsOpenFile / fsFileGetSize / fsFileRead / fsFsClose
// TODO(verify): qlaunch luôn giữ save này; FS có cho tiến trình khác mở cùng lúc không, và .nro (hbloader) ở
// title takeover / applet mode có quyền đọc system save không. Mọi mã lỗi được ghi vào log.txt.

namespace {

constexpr u64 kGroupSaveId = 0x8000000000001011ULL;
constexpr const char* kOutDir = "sdmc:/switch/wheel/home_groups";
constexpr s64 kMaxFileSize = 16 * 1024 * 1024;  // file lớn hơn thì bỏ qua (an toàn bộ nhớ)
constexpr int kMaxDepth = 3;

struct Log {
    FILE* f = nullptr;
    void line(const char* fmt, ...) __attribute__((format(printf, 2, 3))) {
        va_list ap;
        va_start(ap, fmt);
        if (f) {
            va_list ap2;
            va_copy(ap2, ap);
            std::vfprintf(f, fmt, ap2);
            std::fputc('\n', f);
            va_end(ap2);
        }
        std::vprintf(fmt, ap);  // cũng in ra nxlink
        std::printf("\n");
        va_end(ap);
    }
};

// Tên file trên SD: chỉ giữ ký tự an toàn, đường dẫn con nối bằng '_'.
std::string safe_name(const std::string& rel) {
    std::string out;
    for (char c : rel) {
        const bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' ||
                        c == '-' || c == '_';
        out += ok ? c : '_';
    }
    while (!out.empty() && out[0] == '_') out.erase(0, 1);
    return out.empty() ? std::string("file.bin") : out;
}

bool copy_file(FsFileSystem* fs, const std::string& path, s64 size, Log& log, int& copied) {
    if (size < 0 || size > kMaxFileSize) {
        log.line("  bo qua %s: kich thuoc %lld", path.c_str(), static_cast<long long>(size));
        return false;
    }
    FsFile file;
    Result rc = fsFsOpenFile(fs, path.c_str(), FsOpenMode_Read, &file);
    if (R_FAILED(rc)) {
        log.line("  fsFsOpenFile %s loi 0x%x", path.c_str(), rc);
        return false;
    }
    std::vector<u8> buf(static_cast<size_t>(size));
    u64 total = 0;
    while (static_cast<s64>(total) < size) {
        u64 got = 0;
        rc = fsFileRead(&file, static_cast<s64>(total), buf.data() + total, static_cast<u64>(size) - total,
                        FsReadOption_None, &got);
        if (R_FAILED(rc) || got == 0) break;
        total += got;
    }
    fsFileClose(&file);
    if (static_cast<s64>(total) != size) {
        log.line("  doc %s loi 0x%x (%llu/%lld byte)", path.c_str(), rc, static_cast<unsigned long long>(total),
                 static_cast<long long>(size));
        return false;
    }

    const std::string out = std::string(kOutDir) + "/" + safe_name(path);
    FILE* f = std::fopen(out.c_str(), "wb");
    if (!f) {
        log.line("  khong tao duoc %s", out.c_str());
        return false;
    }
    const bool ok = std::fwrite(buf.data(), 1, buf.size(), f) == buf.size();
    if (std::fclose(f) != 0 || !ok) {
        log.line("  ghi %s loi", out.c_str());
        return false;
    }
    log.line("  da chep %s -> %s (%lld byte)", path.c_str(), out.c_str(), static_cast<long long>(size));
    ++copied;
    return true;
}

void copy_dir(FsFileSystem* fs, const std::string& dir, int depth, Log& log, int& copied) {
    FsDir d;
    Result rc = fsFsOpenDirectory(fs, dir.c_str(), FsDirOpenMode_ReadDirs | FsDirOpenMode_ReadFiles, &d);
    if (R_FAILED(rc)) {
        log.line("  fsFsOpenDirectory %s loi 0x%x", dir.c_str(), rc);
        return;
    }
    std::vector<FsDirectoryEntry> entries;
    std::vector<FsDirectoryEntry> chunk(16);
    for (;;) {
        s64 n = 0;
        rc = fsDirRead(&d, &n, chunk.size(), chunk.data());
        if (R_FAILED(rc) || n <= 0) break;
        entries.insert(entries.end(), chunk.begin(), chunk.begin() + n);
    }
    fsDirClose(&d);

    for (const FsDirectoryEntry& e : entries) {
        const std::string name(e.name, strnlen(e.name, sizeof(e.name)));
        const std::string path = dir == "/" ? "/" + name : dir + "/" + name;
        if (e.type == FsDirEntryType_Dir) {
            log.line("  thu muc %s", path.c_str());
            if (depth < kMaxDepth) copy_dir(fs, path, depth + 1, log, copied);
        } else {
            copy_file(fs, path, e.file_size, log, copied);
        }
    }
}

bool try_open(FsFileSystem* out, const AccountUid& uid, Log& log) {
    FsSaveDataAttribute attr;
    std::memset(&attr, 0, sizeof(attr));
    attr.uid = uid;
    attr.system_save_data_id = kGroupSaveId;
    attr.save_data_type = FsSaveDataType_System;

    Result rc = fsOpenReadOnlySaveDataFileSystem(out, FsSaveDataSpaceId_System, &attr);
    log.line("fsOpenReadOnlySaveDataFileSystem uid=%016llx%016llx: 0x%x",
             static_cast<unsigned long long>(uid.uid[0]), static_cast<unsigned long long>(uid.uid[1]), rc);
    if (R_SUCCEEDED(rc)) return true;

    // Dự phòng: mở thường nhưng tuyệt đối không tạo/ghi/xóa file và không commit.
    rc = fsOpen_SystemSaveData(out, FsSaveDataSpaceId_System, kGroupSaveId, uid);
    log.line("fsOpen_SystemSaveData (chi doc file) uid=%016llx%016llx: 0x%x",
             static_cast<unsigned long long>(uid.uid[0]), static_cast<unsigned long long>(uid.uid[1]), rc);
    return R_SUCCEEDED(rc);
}

void write_games(const std::vector<GameEntry>& games, Log& log) {
    const std::string path = std::string(kOutDir) + "/games.txt";
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) {
        log.line("khong tao duoc games.txt");
        return;
    }
    for (const GameEntry& g : games) {
        std::fprintf(f, "%016llX\t%s\n", static_cast<unsigned long long>(g.title_id), g.name.c_str());
    }
    std::fclose(f);
    log.line("games.txt: %zu game", games.size());
}

}  // namespace

bool home_groups_dump(const std::vector<GameEntry>& games, std::string& message) {
    mkdir("sdmc:/switch", 0777);  // "đã tồn tại" thì bỏ qua
    mkdir("sdmc:/switch/wheel", 0777);
    mkdir(kOutDir, 0777);

    Log log;
    log.f = std::fopen((std::string(kOutDir) + "/log.txt").c_str(), "wb");
    log.line("home_groups_dump: system save 0x%016llx (qlaunch, group:/)",
             static_cast<unsigned long long>(kGroupSaveId));
    if (hosversionBefore(14, 0, 0)) log.line("firmware < 14.0.0: man HOME chua co Nhom");

    // 1. Tìm save trong danh sách system save để biết uid (nhóm có thể lưu theo từng người dùng).
    std::vector<AccountUid> uids;
    FsSaveDataInfoReader reader;
    Result rc = fsOpenSaveDataInfoReader(&reader, FsSaveDataSpaceId_System);
    log.line("fsOpenSaveDataInfoReader(System): 0x%x", rc);
    if (R_SUCCEEDED(rc)) {
        FsSaveDataInfo info[32];
        for (;;) {
            s64 n = 0;
            rc = fsSaveDataInfoReaderRead(&reader, info, 32, &n);
            if (R_FAILED(rc) || n <= 0) break;
            for (s64 i = 0; i < n; ++i) {
                if (info[i].system_save_data_id != kGroupSaveId) continue;
                log.line("tim thay: save_data_id=%016llx type=%u space=%u uid=%016llx%016llx size=%llu",
                         static_cast<unsigned long long>(info[i].save_data_id), info[i].save_data_type,
                         info[i].save_data_space_id, static_cast<unsigned long long>(info[i].uid.uid[0]),
                         static_cast<unsigned long long>(info[i].uid.uid[1]),
                         static_cast<unsigned long long>(info[i].size));
                uids.push_back(info[i].uid);
            }
        }
        fsSaveDataInfoReaderClose(&reader);
    }
    if (uids.empty()) {
        log.line("khong thay trong danh sach: thu uid = 0");
        uids.push_back(AccountUid{});
    }

    // 2. Mở (ưu tiên chỉ đọc) và chép mọi file ra SD.
    int copied = 0;
    bool opened = false;
    for (const AccountUid& uid : uids) {
        FsFileSystem fs;
        if (!try_open(&fs, uid, log)) continue;
        opened = true;
        copy_dir(&fs, "/", 0, log, copied);
        fsFsClose(&fs);  // không commit
    }

    write_games(games, log);
    log.line("ket qua: mo=%d, so file da chep=%d", opened ? 1 : 0, copied);
    if (log.f) std::fclose(log.f);

    char buf[160];
    if (copied > 0) {
        std::snprintf(buf, sizeof(buf), "Đã chép %d file Nhóm HOME ra switch/wheel/home_groups", copied);
    } else if (opened) {
        std::snprintf(buf, sizeof(buf), "Mở được Nhóm HOME nhưng không chép được file (xem log.txt)");
    } else {
        std::snprintf(buf, sizeof(buf), "Không đọc được Nhóm HOME (xem home_groups/log.txt)");
    }
    message = buf;
    return copied > 0;
}
