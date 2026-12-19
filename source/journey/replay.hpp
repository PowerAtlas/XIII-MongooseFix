#pragma once
// Pure rules of chapter replays (decisions 0001-0003, v2.4-KA-01..05,
// KA-15..21): what a replay may start, what it grants, where it saves and
// which ways lead out of its completion page. The engine glue only executes.
#include <filesystem>
#include <string>
#include <vector>
#include "rules.hpp"

namespace Journey::Replays {
using ProfileStore::Progress;

// How the running level was entered.
enum class Mode {
    Campaign,   // classic New Game / Continue: skills as the original grants them
    Plus,       // New Game+: every profile skill from the start (KA-05)
    Replay,     // chapter selection: profile skills, own save (KA-02/03/19)
};

// Skills the plugin adds on top of what the level grants itself. Never a
// weapon: dual wielding gives no extra pistols (KA-17).
inline std::uint8_t ProfileSkills(const Progress& p, Mode mode)
{
    return mode == Mode::Campaign ? 0 : p.skills;
}

// Only chapters reached in the regular campaign can be replayed (KA-16).
inline bool CanStart(const Progress& p, int chapter)
{
    return chapter >= 0 && chapter < Campaign::count && p.has(chapter, ProfileStore::Reached);
}

// A new replay replaces the one saved replay only after confirmation (KA-19).
inline bool NeedsOverwrite(const Progress& p) { return p.replay.chapter >= 0 && p.replay.saved; }
inline bool CanContinue(const Progress& p) { return p.replay.chapter >= 0 && p.replay.saved && CanStart(p, p.replay.chapter); }

// The campaign difficulty is preselected, any of the four can be chosen (KA-21).
inline int Preselect(int campaignDifficulty)
{
    return campaignDifficulty < 0 ? 1 : (std::min)(campaignDifficulty, difficultyCount - 1);
}

// The four ways out of a finished replayed section (KA-15).
struct Exits {
    int next = -1;          // chapter to continue with, -1 when locked or none
    bool again = true;
    bool selection = true;
    bool campaign = true;
};
// The successor must have been reached before; a replay unlocks nothing.
inline Exits ExitsAfter(const Progress& p, int chapter)
{
    Exits e;
    if (chapter + 1 < Campaign::count && p.has(chapter + 1, ProfileStore::Reached)) e.next = chapter + 1;
    return e;
}

// New finds of this replay, highlighted on the completion page (KA-15).
struct Run {
    int chapter = -1;
    int difficulty = 0;
    std::uint64_t foundBefore = 0;
    std::uint8_t skillsBefore = 0;
    std::vector<int> newPicks(const Progress& p) const
    {
        std::vector<int> out;
        for (int i = 0; i < pickCount; ++i)
            if (picks[i].chapter == chapter && p.hasPick(i) && !(foundBefore >> i & 1)) out.push_back(i);
        return out;
    }
};

// Travel target for a direct start at the level's own start state (KA-17):
// the level's MapInfo.InitialInv decides the kit, the plugin only adds skills.
inline std::string TravelUrl(int chapter, int difficulty)
{
    if (chapter < 0 || chapter >= Campaign::count) return {};
    std::string url = Campaign::maps[chapter].name;
    if (!url.empty()) url[0] = static_cast<char>(url[0] - 'a' + 'A');
    return url + ".unr?Difficulty=" + std::to_string(difficulty);
}

// The replay save sits next to the campaign save of the same profile and
// moves with it on rename (KA-47).
inline std::filesystem::path ReplaySave(const std::filesystem::path& save)
{
    auto r = save;
    r += L".replay";
    return r;
}

// While a replay runs every access of the game to <name>.pro goes to the
// replay file instead, so neither a checkpoint nor a failed start can touch
// the campaign save (KA-03, U98).
inline bool Redirects(const std::filesystem::path& save, const std::wstring& opened)
{
    if (save.empty() || opened.empty()) return false;
    std::error_code ec;
    auto a = std::filesystem::weakly_canonical(save, ec);
    if (ec) a = save;
    auto b = std::filesystem::weakly_canonical(std::filesystem::path(opened), ec);
    if (ec) b = opened;
    return _wcsicmp(a.c_str(), b.c_str()) == 0;
}

// Starting a fresh replay records it in MF2 before travelling; the replay
// file is created from the campaign save so the profile settings match.
inline void Begin(Progress& p, int chapter, int difficulty)
{
    p.replay = {chapter, difficulty, true, false};
}

// The game wrote a checkpoint into the replay file.
inline void Saved(Progress& p, int chapter, bool clean)
{
    if (p.replay.chapter < 0) return;
    if (chapter >= 0) p.replay.chapter = chapter;
    p.replay.clean = p.replay.clean && clean;
    p.replay.saved = true;
}

// Continuing through a section transition keeps difficulty and the chain (KA-18/21).
inline void Advance(Progress& p, int chapter)
{
    if (p.replay.chapter >= 0 && chapter >= 0) p.replay.chapter = chapter;
}

// New Game+ unlocks with the first regular campaign end (KA-20).
inline bool PlusAvailable(const Progress& p) { return CampaignFinished(p); }
}
