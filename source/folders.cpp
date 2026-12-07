#include "folders.h"

#include <algorithm>
#include <cinttypes>
#include <cstdio>
#include <cstdlib>
#include <sys/stat.h>
#include <unordered_set>

// sdmc:/switch/wheel/folders.json
//   { "RPG": ["0100000000010000", "01007EF00011E000"], "Co-op": [] }
// Parser JSON tối giản, chỉ nhận đúng dạng trên (object -> mảng chuỗi hex 16 ký tự).
// Sai cấu trúc ở bất kỳ đâu = file hỏng: store rỗng, trả false.
// File hỏng không bị ghi đè âm thầm: lần ghi đầu tiên đổi tên nó thành folders.json.bak.

namespace {

constexpr const char* kDir = "sdmc:/switch/wheel";
constexpr const char* kPath = "sdmc:/switch/wheel/folders.json";
constexpr const char* kTmpPath = "sdmc:/switch/wheel/folders.json.tmp";
constexpr const char* kBakPath = "sdmc:/switch/wheel/folders.json.bak";
constexpr long kMaxFileSize = 1 << 20;  // 1 MB là quá đủ

bool g_file_corrupt = false;  // load gặp file hỏng: cần sao lưu trước khi ghi

class Parser {
public:
    explicit Parser(const std::string& text) : s_(text) {}

    bool parse(std::map<std::string, std::vector<u64>>& out) {
        skip_ws();
        if (!eat('{')) return false;
        skip_ws();
        if (eat('}')) return at_end();
        for (;;) {
            std::string key;
            skip_ws();
            if (!parse_string(key)) return false;
            skip_ws();
            if (!eat(':')) return false;
            std::vector<u64> ids;
            if (!parse_id_array(ids)) return false;
            if (key == kUnassigned || key.empty()) {
                // Folder ảo hoặc tên rỗng không hợp lệ: bỏ qua, không coi là hỏng.
            } else {
                auto& dst = out[key];  // khóa trùng: gộp
                dst.insert(dst.end(), ids.begin(), ids.end());
            }
            skip_ws();
            if (eat(',')) continue;
            if (eat('}')) return at_end();
            return false;
        }
    }

private:
    bool at_end() {
        skip_ws();
        return i_ == s_.size();
    }
    void skip_ws() {
        while (i_ < s_.size() && (s_[i_] == ' ' || s_[i_] == '\n' || s_[i_] == '\r' || s_[i_] == '\t')) ++i_;
    }
    bool eat(char c) {
        if (i_ < s_.size() && s_[i_] == c) {
            ++i_;
            return true;
        }
        return false;
    }
    static int hexval(char c) {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    }
    static void append_utf8(std::string& out, u32 cp) {
        if (cp < 0x80) {
            out += static_cast<char>(cp);
        } else if (cp < 0x800) {
            out += static_cast<char>(0xC0 | (cp >> 6));
            out += static_cast<char>(0x80 | (cp & 0x3F));
        } else if (cp < 0x10000) {
            out += static_cast<char>(0xE0 | (cp >> 12));
            out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (cp & 0x3F));
        } else {
            out += static_cast<char>(0xF0 | (cp >> 18));
            out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
            out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (cp & 0x3F));
        }
    }
    bool parse_hex4(u32& v) {
        if (i_ + 4 > s_.size()) return false;
        v = 0;
        for (int k = 0; k < 4; ++k) {
            int h = hexval(s_[i_++]);
            if (h < 0) return false;
            v = (v << 4) | static_cast<u32>(h);
        }
        return true;
    }
    bool parse_string(std::string& out) {
        if (!eat('"')) return false;
        while (i_ < s_.size()) {
            char c = s_[i_++];
            if (c == '"') return true;
            if (static_cast<unsigned char>(c) < 0x20) return false;
            if (c != '\\') {
                out += c;  // UTF-8 thô đi qua nguyên vẹn
                continue;
            }
            if (i_ >= s_.size()) return false;
            char e = s_[i_++];
            switch (e) {
            case '"': out += '"'; break;
            case '\\': out += '\\'; break;
            case '/': out += '/'; break;
            case 'b': out += '\b'; break;
            case 'f': out += '\f'; break;
            case 'n': out += '\n'; break;
            case 'r': out += '\r'; break;
            case 't': out += '\t'; break;
            case 'u': {
                u32 cp = 0;
                if (!parse_hex4(cp)) return false;
                if (cp >= 0xD800 && cp <= 0xDBFF) {  // cặp surrogate
                    u32 lo = 0;
                    if (!eat('\\') || !eat('u') || !parse_hex4(lo) || lo < 0xDC00 || lo > 0xDFFF) return false;
                    cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                } else if (cp >= 0xDC00 && cp <= 0xDFFF) {
                    return false;
                }
                append_utf8(out, cp);
                break;
            }
            default: return false;
            }
        }
        return false;
    }
    bool parse_id_array(std::vector<u64>& ids) {
        skip_ws();
        if (!eat('[')) return false;
        skip_ws();
        if (eat(']')) return true;
        for (;;) {
            skip_ws();
            std::string hex;
            if (!parse_string(hex) || hex.size() != 16) return false;
            u64 v = 0;
            for (char c : hex) {
                int h = hexval(c);
                if (h < 0) return false;
                v = (v << 4) | static_cast<u64>(h);
            }
            ids.push_back(v);
            skip_ws();
            if (eat(',')) continue;
            return eat(']');
        }
    }

    const std::string& s_;
    size_t i_ = 0;
};

void json_escape(std::string& out, const std::string& in) {
    out += '"';
    for (unsigned char c : in) {
        switch (c) {
        case '"': out += "\\\""; break;
        case '\\': out += "\\\\"; break;
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        case '\t': out += "\\t"; break;
        default:
            if (c < 0x20) {
                char buf[8];
                std::snprintf(buf, sizeof(buf), "\\u%04X", c);
                out += buf;
            } else {
                out += static_cast<char>(c);
            }
        }
    }
    out += '"';
}

void dedupe(std::vector<u64>& v) {
    std::unordered_set<u64> seen;
    v.erase(std::remove_if(v.begin(), v.end(), [&](u64 x) { return !seen.insert(x).second; }), v.end());
}

std::unordered_set<u64> assigned_ids(const FolderStore& s) {
    std::unordered_set<u64> ids;
    for (const auto& kv : s.folders) ids.insert(kv.second.begin(), kv.second.end());
    return ids;
}

}  // namespace

bool folders_load(FolderStore& s) {
    s.folders.clear();
    g_file_corrupt = false;

    FILE* f = std::fopen(kPath, "rb");
    if (!f) return false;  // chưa có file: bình thường lần đầu
    std::string text;
    bool ok = std::fseek(f, 0, SEEK_END) == 0;
    long size = ok ? std::ftell(f) : -1;
    ok = ok && size >= 0 && size <= kMaxFileSize && std::fseek(f, 0, SEEK_SET) == 0;
    if (ok) {
        text.resize(static_cast<size_t>(size));
        ok = size == 0 || std::fread(text.data(), 1, text.size(), f) == text.size();
    }
    std::fclose(f);

    // Bỏ BOM UTF-8 (Notepad trên Windows hay thêm khi người dùng sửa tay): không phải file hỏng.
    if (ok && text.size() >= 3 && text.compare(0, 3, "\xEF\xBB\xBF") == 0) text.erase(0, 3);

    std::map<std::string, std::vector<u64>> parsed;
    if (ok) ok = Parser(text).parse(parsed);
    if (!ok) {
        std::printf("[folders] folders.json hong, dung store rong\n");
        g_file_corrupt = true;
        return false;
    }
    for (auto& kv : parsed) dedupe(kv.second);
    s.folders = std::move(parsed);
    return true;
}

bool folders_save(const FolderStore& s) {
    mkdir("sdmc:/switch", 0777);
    mkdir(kDir, 0777);

    std::string out = "{\n";
    bool first = true;
    for (const auto& kv : s.folders) {
        if (kv.first == kUnassigned || kv.first.empty()) continue;
        if (!first) out += ",\n";
        first = false;
        out += "  ";
        json_escape(out, kv.first);
        out += ": [";
        for (size_t i = 0; i < kv.second.size(); ++i) {
            char buf[24];
            std::snprintf(buf, sizeof(buf), "%s\"%016" PRIX64 "\"", i ? ", " : "", kv.second[i]);
            out += buf;
        }
        out += "]";
    }
    out += first ? "}\n" : "\n}\n";

    FILE* f = std::fopen(kTmpPath, "wb");
    if (!f) return false;
    bool ok = std::fwrite(out.data(), 1, out.size(), f) == out.size();
    ok = (std::fclose(f) == 0) && ok;
    if (!ok) {
        std::remove(kTmpPath);
        return false;
    }

    if (g_file_corrupt) {
        // Giữ lại file hỏng để người dùng tự cứu nếu cần.
        std::remove(kBakPath);
        std::rename(kPath, kBakPath);
        g_file_corrupt = false;
    } else {
        std::remove(kPath);  // rename trên FAT không ghi đè
    }
    if (std::rename(kTmpPath, kPath) != 0) {
        std::printf("[folders] khong ghi duoc folders.json\n");
        return false;
    }
    return true;
}

std::vector<std::string> folders_names(const FolderStore& s, const std::vector<GameEntry>& games) {
    std::vector<std::string> names;
    for (const auto& kv : s.folders) {
        if (kv.first != kUnassigned && !kv.first.empty()) names.push_back(kv.first);  // map: đã sắp xếp
    }
    const auto assigned = assigned_ids(s);
    const bool any_unassigned = std::any_of(games.begin(), games.end(),
                                            [&](const GameEntry& g) { return !assigned.count(g.title_id); });
    if (any_unassigned) names.push_back(kUnassigned);
    return names;
}

std::vector<GameEntry*> folders_resolve(const FolderStore& s, const std::string& folder,
                                        std::vector<GameEntry>& games) {
    std::vector<GameEntry*> out;
    if (folder == kUnassigned) {
        const auto assigned = assigned_ids(s);
        for (auto& g : games) {
            if (!assigned.count(g.title_id)) out.push_back(&g);
        }
        return out;
    }
    auto it = s.folders.find(folder);
    if (it == s.folders.end()) return out;
    const std::unordered_set<u64> ids(it->second.begin(), it->second.end());
    for (auto& g : games) {  // games chỉ chứa game đang cài: game đã xóa tự bị ẩn
        if (ids.count(g.title_id)) out.push_back(&g);
    }
    return out;
}

void folders_assign(FolderStore& s, u64 title_id, const std::string& folder) {
    for (auto& kv : s.folders) {
        auto& v = kv.second;
        v.erase(std::remove(v.begin(), v.end(), title_id), v.end());
    }
    if (folder == kUnassigned || folder.empty()) return;
    s.folders[folder].push_back(title_id);
}
