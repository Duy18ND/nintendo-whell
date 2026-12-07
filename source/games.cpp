#include "games.h"

#include <SDL2/SDL_image.h>

#include <algorithm>
#include <cinttypes>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <strings.h>
#include <sys/stat.h>
#include <unordered_map>

// Quét game qua service ns. API đã đối chiếu với header libnx 4.12.0:
//   nsListApplicationRecord, nsIsAnyApplicationEntityInstalled,
//   nsCountApplicationContentMeta, nsListApplicationContentMetaStatus,
//   nsGetApplicationControlData, nsGetApplicationDesiredLanguage, nacpGetLanguageEntry,
//   fsOpenDeviceOperator, fsDeviceOperatorIsGameCardInserted,
//   ncmOpenContentMetaDatabase, ncmContentMetaDatabaseListApplication.
// Cách lọc game archived và đọc game trên thẻ đối chiếu với Sphaira (ui/menus/game_menu.cpp):
//   - ns không coi nội dung trên thẻ game là "installed", nên game thẻ phải xét riêng.
//   - archived = !nsIsAnyApplicationEntityInstalled && không phải game thẻ.
//
// Cache icon trên SD: mỗi game một file sdmc:/switch/wheel/cache/<TID>.bin
//   [CacheHeader][name][author][icon JPEG]
// File chỉ hợp lệ khi magic đúng và version trùng version game đang cài.

namespace {

constexpr const char* kWheelDir = "sdmc:/switch/wheel";
constexpr const char* kCacheDir = "sdmc:/switch/wheel/cache";
constexpr u32 kCacheMagic = 0x31434857;  // "WHC1"
constexpr u32 kMaxNameLen = 0x200;
constexpr u32 kMaxAuthorLen = 0x100;
constexpr u32 kMaxIconLen = sizeof(NsApplicationControlData::icon);

struct CacheHeader {
    u32 magic;
    u32 version;
    u32 name_len;
    u32 author_len;
    u32 icon_len;
};

NsApplicationControlData* g_control = nullptr;  // ~144 KB, cấp một lần trong games_init
bool g_ns_ready = false;
bool g_ncm_ready = false;  // chỉ dùng để đọc danh sách game trên thẻ; thiếu thì coi như không có thẻ

std::string cache_path(u64 tid) {
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%s/%016" PRIX64 ".bin", kCacheDir, tid);
    return buf;
}

void ensure_cache_dir() {
    mkdir("sdmc:/switch", 0777);  // lỗi "đã tồn tại" bỏ qua
    mkdir(kWheelDir, 0777);
    mkdir(kCacheDir, 0777);
}

bool read_exact(FILE* f, void* dst, size_t n) {
    return n == 0 || std::fread(dst, 1, n, f) == n;
}

bool header_valid(const CacheHeader& h, u32 version) {
    return h.magic == kCacheMagic && h.version == version && h.name_len <= kMaxNameLen &&
           h.author_len <= kMaxAuthorLen && h.icon_len <= kMaxIconLen;
}

// Đọc tên + tác giả từ cache. Không đọc icon (tiết kiệm RAM).
bool cache_load_meta(GameEntry& e) {
    FILE* f = std::fopen(cache_path(e.title_id).c_str(), "rb");
    if (!f) return false;
    CacheHeader h{};
    bool ok = read_exact(f, &h, sizeof(h)) && header_valid(h, e.version);
    if (ok) {
        e.name.assign(h.name_len, '\0');
        e.author.assign(h.author_len, '\0');
        ok = read_exact(f, e.name.data(), h.name_len) && read_exact(f, e.author.data(), h.author_len);
    }
    std::fclose(f);
    return ok && !e.name.empty();
}

bool cache_load_icon(u64 tid, u32 version, std::vector<uint8_t>& out) {
    FILE* f = std::fopen(cache_path(tid).c_str(), "rb");
    if (!f) return false;
    CacheHeader h{};
    bool ok = read_exact(f, &h, sizeof(h)) && header_valid(h, version) && h.icon_len > 0;
    if (ok) ok = std::fseek(f, static_cast<long>(h.name_len + h.author_len), SEEK_CUR) == 0;
    if (ok) {
        out.resize(h.icon_len);
        ok = read_exact(f, out.data(), h.icon_len);
    }
    std::fclose(f);
    if (!ok) out.clear();
    return ok;
}

bool cache_store(const GameEntry& e, const uint8_t* icon, u32 icon_len) {
    ensure_cache_dir();
    const std::string path = cache_path(e.title_id);
    const std::string tmp = path + ".tmp";
    FILE* f = std::fopen(tmp.c_str(), "wb");
    if (!f) return false;
    CacheHeader h{kCacheMagic, e.version, static_cast<u32>(e.name.size()),
                  static_cast<u32>(e.author.size()), icon_len};
    bool ok = std::fwrite(&h, 1, sizeof(h), f) == sizeof(h) &&
              std::fwrite(e.name.data(), 1, h.name_len, f) == h.name_len &&
              std::fwrite(e.author.data(), 1, h.author_len, f) == h.author_len &&
              std::fwrite(icon, 1, icon_len, f) == icon_len;
    ok = (std::fclose(f) == 0) && ok;
    if (ok) {
        std::remove(path.c_str());  // rename trên FAT không ghi đè file có sẵn
        ok = std::rename(tmp.c_str(), path.c_str()) == 0;
    }
    if (!ok) std::remove(tmp.c_str());
    return ok;
}

std::string bounded(const char* s, size_t max) {
    return std::string(s, strnlen(s, max));  // chuỗi NACP không chắc có NUL
}

// Lấy tên, tác giả, icon từ ns rồi ghi cache. Nếu ghi cache thất bại thì giữ JPEG trong RAM.
bool fetch_control(GameEntry& e) {
    if (!g_control) return false;
    // CacheOnly nhanh (cache của hệ thống), không có mới đọc từ Storage. Giống Sphaira.
    u64 actual = 0;
    Result rc = nsGetApplicationControlData(NsApplicationControlSource_CacheOnly, e.title_id, g_control,
                                            sizeof(NsApplicationControlData), &actual);
    if (R_FAILED(rc) || actual < sizeof(NacpStruct)) {
        actual = 0;
        rc = nsGetApplicationControlData(NsApplicationControlSource_Storage, e.title_id, g_control,
                                         sizeof(NsApplicationControlData), &actual);
    }
    if (R_FAILED(rc) || actual < sizeof(NacpStruct)) {
        std::printf("[games] control data %016" PRIX64 " loi 0x%x\n", e.title_id, rc);
        return false;
    }

    NacpLanguageEntry* lang = nullptr;
    if (R_FAILED(nsGetApplicationDesiredLanguage(&g_control->nacp, &lang)) || !lang || !lang->name[0]) {
        lang = nullptr;
        if (R_FAILED(nacpGetLanguageEntry(&g_control->nacp, &lang)) || !lang || !lang->name[0]) lang = nullptr;
    }
    if (!lang) {
        for (auto& l : g_control->nacp.lang) {
            if (l.name[0]) { lang = &l; break; }
        }
    }
    if (lang) {
        e.name = bounded(lang->name, sizeof(lang->name));
        e.author = bounded(lang->author, sizeof(lang->author));
    }

    u32 icon_len = static_cast<u32>(std::min<u64>(actual - sizeof(NacpStruct), kMaxIconLen));
    if (e.name.empty()) {
        // Không có tên: không cache, để lần sau thử lại.
        char buf[32];
        std::snprintf(buf, sizeof(buf), "%016" PRIX64, e.title_id);
        e.name = buf;
        e.icon_jpeg.assign(g_control->icon, g_control->icon + icon_len);
        return true;
    }
    if (!cache_store(e, g_control->icon, icon_len)) {
        std::printf("[games] khong ghi duoc cache %016" PRIX64 ", giu icon trong RAM\n", e.title_id);
        e.icon_jpeg.assign(g_control->icon, g_control->icon + icon_len);
    }
    return true;
}

// Game trên thẻ đang cắm (rỗng nếu không có thẻ). Gọi một lần mỗi lần quét: thẻ có thể đã đổi.
// Cách làm giống Sphaira GetGameCardAppIds(): hỏi fs xem có thẻ không (CSDL ncm của thẻ
// vẫn mở được một lúc sau khi rút thẻ), rồi liệt kê application trong CSDL ncm của thẻ.
std::vector<u64> gamecard_ids() {
    std::vector<u64> ids;
    if (!g_ncm_ready) return ids;

    FsDeviceOperator op;
    if (R_FAILED(fsOpenDeviceOperator(&op))) return ids;
    bool inserted = false;
    Result rc = fsDeviceOperatorIsGameCardInserted(&op, &inserted);
    fsDeviceOperatorClose(&op);
    if (R_FAILED(rc) || !inserted) return ids;

    NcmContentMetaDatabase db;
    if (R_FAILED(ncmOpenContentMetaDatabase(&db, NcmStorageId_GameCard))) return ids;
    NcmApplicationContentMetaKey keys[16];
    s32 total = 0, written = 0;
    if (R_SUCCEEDED(ncmContentMetaDatabaseListApplication(&db, &total, &written, keys, 16,
                                                          NcmContentMetaType_Unknown))) {
        for (s32 i = 0; i < written && i < 16; ++i) ids.push_back(keys[i].application_id);
    }
    ncmContentMetaDatabaseClose(&db);
    return ids;
}

// true nếu game chơi được ngay: đã cài trên NAND/SD, hoặc nằm trên thẻ đang cắm.
// Loại: game archived, game thẻ khi không cắm thẻ, game chỉ còn bản update.
// version = bản cao nhất của Application/Patch (dùng để làm mới cache).
// TODO(verify) trên máy thật: game archived, game chỉ còn update, game thẻ khi rút/cắm thẻ,
// game thẻ có update cài trên SD.
bool query_installed(u64 tid, const std::vector<u64>& card_ids, u32& version) {
    const bool on_card = std::find(card_ids.begin(), card_ids.end(), tid) != card_ids.end();

    // ns không tính nội dung trên thẻ là "installed". Lỗi thì coi như có, để bước sau quyết định (như Sphaira).
    bool any = false;
    if (R_FAILED(nsIsAnyApplicationEntityInstalled(tid, &any))) any = true;
    if (!any && !on_card) return false;  // archived, hoặc game thẻ không cắm thẻ

    // Danh sách content meta: cần để biết base còn trên NAND/SD và để lấy version.
    bool meta_ok = false;
    bool base_on_storage = false;
    u32 ver = 0;
    s32 total = 0;
    if (R_SUCCEEDED(nsCountApplicationContentMeta(tid, &total)) && total > 0) {
        std::vector<NsApplicationContentMetaStatus> metas(static_cast<size_t>(total));
        s32 count = 0;
        if (R_SUCCEEDED(nsListApplicationContentMetaStatus(tid, 0, metas.data(), total, &count))) {
            meta_ok = true;
            for (s32 i = 0; i < count && i < total; ++i) {
                const auto& m = metas[static_cast<size_t>(i)];
                if (m.meta_type == NcmContentMetaType_Application && m.storageID != NcmStorageId_GameCard)
                    base_on_storage = true;
                if (m.meta_type == NcmContentMetaType_Application || m.meta_type == NcmContentMetaType_Patch)
                    ver = std::max(ver, m.version);
            }
        }
    }

    // any = true nhưng base không còn (chỉ còn update/DLC) thì không chơi được.
    // Không đọc được meta: tin kết quả của ns, tránh ẩn nhầm cả danh sách.
    const bool installed = on_card || (any && (!meta_ok || base_on_storage));
    if (!installed) return false;
    version = ver;
    return true;
}

bool name_less(const GameEntry& a, const GameEntry& b) {
    int c = strcasecmp(a.name.c_str(), b.name.c_str());
    return c != 0 ? c < 0 : a.title_id < b.title_id;
}

}  // namespace

bool games_init() {
    if (!g_control) {
        g_control = static_cast<NsApplicationControlData*>(std::malloc(sizeof(NsApplicationControlData)));
        if (!g_control) return false;
    }
    Result rc = nsInitialize();
    if (R_FAILED(rc)) {
        std::printf("[games] nsInitialize loi 0x%x\n", rc);
        std::free(g_control);  // games_exit không được gọi khi init lỗi
        g_control = nullptr;
        return false;
    }
    g_ns_ready = true;
    // ncm chỉ để đọc game trên thẻ. Lỗi thì vẫn chạy, chỉ không hiện game thẻ.
    rc = ncmInitialize();
    g_ncm_ready = R_SUCCEEDED(rc);
    if (!g_ncm_ready) std::printf("[games] ncmInitialize loi 0x%x\n", rc);
    ensure_cache_dir();
    return true;
}

void games_exit() {
    if (g_ncm_ready) {
        ncmExit();
        g_ncm_ready = false;
    }
    if (g_ns_ready) {
        nsExit();
        g_ns_ready = false;
    }
    std::free(g_control);
    g_control = nullptr;
}

bool games_refresh(std::vector<GameEntry>& games) {
    if (!g_ns_ready) return false;

    // 1. Danh sách bản ghi (gồm cả game archived, sẽ lọc ở bước 2).
    // Phân trang đến khi trả 0 (giống Sphaira ForEachApplicationRecord).
    std::vector<u64> ids;
    NsApplicationRecord page[64];
    s32 offset = 0;
    for (;;) {
        s32 count = 0;
        Result rc = nsListApplicationRecord(page, 64, offset, &count);
        if (R_FAILED(rc)) {
            std::printf("[games] nsListApplicationRecord loi 0x%x\n", rc);
            return false;  // giữ nguyên danh sách cũ
        }
        if (count <= 0) break;
        for (s32 i = 0; i < count && i < 64; ++i) ids.push_back(page[i].application_id);
        offset += count;
    }
    // Thẻ mới cắm có thể chưa có bản ghi: gộp thêm game trên thẻ.
    // TODO(verify): hệ thống có tự tạo bản ghi khi cắm thẻ lần đầu không.
    const std::vector<u64> card_ids = gamecard_ids();
    ids.insert(ids.end(), card_ids.begin(), card_ids.end());
    std::sort(ids.begin(), ids.end());
    ids.erase(std::unique(ids.begin(), ids.end()), ids.end());

    std::unordered_map<u64, size_t> old_index;
    for (size_t i = 0; i < games.size(); ++i) old_index[games[i].title_id] = i;

    std::vector<GameEntry> fresh;
    fresh.reserve(ids.size());

    for (u64 tid : ids) {
        u32 version = 0;
        if (!query_installed(tid, card_ids, version)) continue;

        GameEntry e;
        e.title_id = tid;
        e.version = version;

        auto it = old_index.find(tid);
        if (it != old_index.end() && games[it->second].version == version && !games[it->second].name.empty()) {
            GameEntry& old = games[it->second];  // không đổi: giữ tên + texture
            e.name = std::move(old.name);
            e.author = std::move(old.author);
            e.icon_jpeg = std::move(old.icon_jpeg);
            e.icon = old.icon;
            old.icon = nullptr;
        } else if (!cache_load_meta(e)) {
            if (!fetch_control(e)) continue;  // không đọc được control data: bỏ qua game này
        }
        fresh.push_back(std::move(e));
    }

    games_free_textures(games);  // texture của game đã xóa / đổi version
    games = std::move(fresh);
    std::sort(games.begin(), games.end(), name_less);
    std::printf("[games] %zu game dang cai / %zu ban ghi\n", games.size(), ids.size());
    return true;
}

bool games_is_launchable(u64 title_id) {
    if (!g_ns_ready) return false;
    u32 version = 0;
    return query_installed(title_id, gamecard_ids(), version);
}

bool games_ensure_texture(SDL_Renderer* r, GameEntry& g, int size) {
    if (g.icon) return true;
    if (g.icon_failed || !r || size <= 0) return false;
    // Lỗi ở bất kỳ bước nào: đánh dấu để không đọc thẻ SD + giải mã lại ở mỗi khung hình.
    // Cờ tự xóa ở lần games_refresh sau (GameEntry tạo mới), nên bấm X là thử lại.
    g.icon_failed = true;

    std::vector<uint8_t> from_cache;
    const std::vector<uint8_t>* src = &g.icon_jpeg;
    if (g.icon_jpeg.empty()) {
        if (!cache_load_icon(g.title_id, g.version, from_cache)) return false;
        src = &from_cache;
    }

    SDL_RWops* rw = SDL_RWFromConstMem(src->data(), static_cast<int>(src->size()));
    SDL_Surface* raw = rw ? IMG_Load_RW(rw, 1) : nullptr;
    if (!raw) return false;

    SDL_Surface* rgba = SDL_ConvertSurfaceFormat(raw, SDL_PIXELFORMAT_ABGR8888, 0);
    SDL_FreeSurface(raw);
    if (!rgba) return false;

    SDL_Surface* small = SDL_CreateRGBSurfaceWithFormat(0, size, size, 32, SDL_PIXELFORMAT_ABGR8888);
    if (small && SDL_SoftStretchLinear(rgba, nullptr, small, nullptr) != 0) {
        SDL_BlitScaled(rgba, nullptr, small, nullptr);  // dự phòng, chất lượng thấp hơn
    }
    SDL_FreeSurface(rgba);
    if (!small) return false;

    g.icon = SDL_CreateTextureFromSurface(r, small);
    SDL_FreeSurface(small);
    if (!g.icon) return false;
    g.icon_failed = false;

    // Đã có texture: bỏ JPEG thô để tiết kiệm RAM (applet mode). Cần lại thì đọc từ cache.
    std::vector<uint8_t>().swap(g.icon_jpeg);
    return true;
}

void games_free_textures(std::vector<GameEntry>& games) {
    for (auto& g : games) {
        if (g.icon) {
            SDL_DestroyTexture(g.icon);
            g.icon = nullptr;
        }
    }
}
