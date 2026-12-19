#pragma once
// Shared access to the Mongoose companion files of one native Save/<name>.pro.
// The native save is never opened here. Two files sit beside it:
//   <name>.pro.mongoose   MF1 gallery record, byte-compatible with v2.3
//   <name>.pro.mongoose2  MF2 profile progress introduced with v2.4
// v2.3 keeps reading and writing MF1 only, so switching between both lines
// keeps the gallery, the active profile (Save/Mongoose.last) and the native
// continuation point intact.
#include <windows.h>
#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include "campaign.hpp"

namespace ProfileStore {
namespace fs = std::filesystem;

// Missing: no file. Ok: parsed. Corrupt: unreadable, set aside before the
// next write. Newer: written by a later format, never overwritten.
enum class State { Missing, Ok, Corrupt, Newer };

enum Flag : std::uint8_t {
    Reached = 1,     // entered at least once (v2.4-KA-16)
    Completed = 2,   // finished regularly in a campaign (U96)
    Unrecorded = 4,  // taken over from MF1: collection state unknown (v2.4-KA-06)
};

struct Progress {
    std::array<std::uint8_t, Campaign::count> chapters{};
    unsigned finished = 0;           // regular campaign completions (v2.4-KA-20)
    int mark = -1;                   // MF1 high-water mark already taken over
    std::vector<std::string> extra;  // unknown MF2 lines, kept on rewrite
    bool has(int chapter, Flag f) const {
        return chapter >= 0 && chapter < Campaign::count && (chapters[chapter] & f);
    }
    int reached() const {
        int n = 0;
        for (auto c : chapters) n += (c & Reached) != 0;
        return n;
    }
    bool operator==(const Progress&) const = default;
};

struct Profile {
    Campaign::Record gallery;
    State galleryState = State::Missing;
    Progress progress;
    State progressState = State::Missing;
};

inline fs::path GalleryFile(fs::path save) { save += L".mongoose"; return save; }
inline fs::path ProgressFile(fs::path save) { save += L".mongoose2"; return save; }

inline bool AtomicText(const fs::path& path, const std::string& data)
{
    auto tmp = path;
    tmp += L".tmp";
    std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
    out << data;
    out.close();
    if (out && MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        return true;
    DeleteFileW(tmp.c_str());
    return false;
}

// "MF<n>" with n > known means a later version owns the file.
inline State Header(const std::string& token, int known)
{
    if (token.size() < 3 || token.compare(0, 2, "MF")) return State::Corrupt;
    int n = 0;
    for (size_t i = 2; i < token.size(); ++i) {
        if (token[i] < '0' || token[i] > '9' || n > 1000) return State::Corrupt;
        n = n * 10 + (token[i] - '0');
    }
    return n == known ? State::Ok : n > known ? State::Newer : State::Corrupt;
}

inline State ReadGallery(const fs::path& file, Campaign::Record& out)
{
    std::ifstream in(file, std::ios::binary);
    if (!in) {
        std::error_code ec;
        return fs::exists(file, ec) ? State::Corrupt : State::Missing;
    }
    std::string version;
    if (!(in >> version)) return State::Corrupt;
    auto state = Header(version, 1);
    if (state != State::Ok) return state;
    Campaign::Record r;
    if (!(in >> r.current >> r.furthest >> r.fixed >> r.follow) || !r.valid()) return State::Corrupt;
    out = r;
    return State::Ok;
}

inline std::string FormatGallery(const Campaign::Record& r)
{
    return "MF1 " + std::to_string(r.current) + " " + std::to_string(r.furthest) +
        " " + std::to_string(r.fixed) + " " + std::to_string(r.follow) + "\n";
}

// MF2 is line based: "MF2", then "map <name> <flags>" per known chapter and
// optional "finished <n>" and "mf1 <chapter>". Other lines survive a rewrite.
inline State ReadProgress(const fs::path& file, Progress& out)
{
    std::ifstream in(file, std::ios::binary);
    if (!in) {
        std::error_code ec;
        return fs::exists(file, ec) ? State::Corrupt : State::Missing;
    }
    std::string line;
    if (!std::getline(in, line)) return State::Corrupt;
    if (!line.empty() && line.back() == '\r') line.pop_back();
    auto state = Header(line.substr(0, line.find(' ')), 2);
    if (state != State::Ok || line != "MF2") return state == State::Ok ? State::Corrupt : state;
    Progress p;
    std::array<bool, Campaign::count> seen{};
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        std::istringstream words(line);
        std::string key, map, rest;
        unsigned flags = 0;
        words >> key;
        if (key == "mf1") {
            if (!(words >> p.mark) || (words >> rest) || p.mark < -1 || p.mark >= Campaign::count)
                return State::Corrupt;
            continue;
        }
        if (key == "finished") {
            if (!(words >> p.finished) || (words >> rest) || p.finished > 65535) return State::Corrupt;
            continue;
        }
        if (key != "map") {
            if (line.size() > 512 || p.extra.size() >= 256) return State::Corrupt;
            p.extra.push_back(line);
            continue;
        }
        if (!(words >> map >> flags) || (words >> rest) || flags > 255) return State::Corrupt;
        const int chapter = Campaign::chapter(map);
        if (chapter < 0 || map == "plage00") {
            // A map from a later chapter table: keep it for that version.
            p.extra.push_back(line);
            continue;
        }
        if (seen[chapter]) return State::Corrupt;
        seen[chapter] = true;
        p.chapters[chapter] = static_cast<std::uint8_t>(flags);
    }
    if (in.bad()) return State::Corrupt;
    out = std::move(p);
    return State::Ok;
}

inline std::string FormatProgress(const Progress& p)
{
    std::string text = "MF2\n";
    for (int i = 0; i < Campaign::count; ++i)
        if (p.chapters[i])
            text += std::string("map ") + Campaign::maps[i].name + " " + std::to_string(p.chapters[i]) + "\n";
    if (p.mark >= 0) text += "mf1 " + std::to_string(p.mark) + "\n";
    if (p.finished) text += "finished " + std::to_string(p.finished) + "\n";
    for (auto& line : p.extra) text += line + "\n";
    return text;
}

// Campaign transitions within one running session of one profile. `from` is
// the chapter played before (-1 after a menu, a profile change or an unknown
// map). Only the step to the next chapter proves a regular completion, so a
// direct start or loading another save marks nothing but the visit. Flags are
// only ever added: loading an older save never removes a proof (U96).
inline bool Enter(Progress& p, int from, int to)
{
    if (to < 0 || to >= Campaign::count) return false;
    const auto before = p;
    p.chapters[to] |= Reached;
    if (from >= 0 && to == from + 1) p.chapters[from] |= Reached | Completed;
    return !(before == p);
}

// The end credits directly after the last chapter finish the campaign.
inline bool Finish(Progress& p, int from)
{
    if (from != Campaign::count - 1) return false;
    p.chapters[from] |= Reached | Completed;
    if (p.finished < 65535) ++p.finished;
    return true;
}

// Every chapter up to the MF1 high-water mark was entered, but nothing was
// recorded about documents or skills found there (v2.4-KA-06). Only the part
// of the mark that v2.3 added since the last MF2 write counts: chapters that
// v2.4 skipped itself (a direct start) stay hidden.
inline bool TakeOver(Progress& p, const Campaign::Record& gallery)
{
    bool changed = false;
    for (int i = p.mark + 1; i <= gallery.furthest && i < Campaign::count; ++i)
        if (!(p.chapters[i] & Reached)) {
            p.chapters[i] |= Reached | Unrecorded;
            changed = true;
        }
    return changed;
}

inline Profile Read(const fs::path& save)
{
    Profile p;
    if (save.empty()) return p;
    p.galleryState = ReadGallery(GalleryFile(save), p.gallery);
    p.progressState = ReadProgress(ProgressFile(save), p.progress);
    // Corrupt or newer progress stays untouched: derive in memory only.
    if (p.progressState != State::Newer) TakeOver(p.progress, p.gallery);
    return p;
}

// Keeps an unreadable file as <file>.bad once instead of overwriting it.
inline bool Replace(const fs::path& file, State& state, const std::string& text)
{
    if (state == State::Newer) return false;
    if (state == State::Corrupt) {
        auto bad = file;
        bad += L".bad";
        if (!MoveFileExW(file.c_str(), bad.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
            std::error_code ec;
            if (fs::exists(file, ec)) return false;
        }
        state = State::Missing;
    }
    if (!AtomicText(file, text)) return false;
    state = State::Ok;
    return true;
}

inline bool WriteGallery(const fs::path& save, Profile& p, const Campaign::Record& r)
{
    if (save.empty() || !r.valid() || !Replace(GalleryFile(save), p.galleryState, FormatGallery(r)))
        return false;
    p.gallery = r;
    return true;
}

inline bool WriteProgress(const fs::path& save, Profile& p, Progress next)
{
    if (p.galleryState == State::Ok) next.mark = (std::max)(next.mark, p.gallery.furthest);
    if (save.empty() || !Replace(ProgressFile(save), p.progressState, FormatProgress(next)))
        return false;
    p.progress = next;
    return true;
}
}
