#pragma once
// Pure v2.4 rules on one profile record: collection status, story ticks and
// stamps, overall progress, trophy counter, game events and trophy awards.
// No engine access; the game glue feeds observations in.
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>
#include "trophies.hpp"

namespace Journey {
using ProfileStore::Progress;

// ---------------------------------------------------------------- collection
struct Collection {
    int total = 0, found = 0, unknown = 0;
    int documents = 0, documentsFound = 0;
    int skills = 0, skillsFound = 0;     // distinct skills offered here
    bool complete() const { return found == total; }   // unknown blocks completeness
    // Rounded half up: 5/7 = 71 %, 6/9 = 67 % (v2.4-KA-12/14).
    int percent() const { return total ? (found * 200 + total) / (2 * total) : 100; }
};

// A chapter taken over from v2.3 is unknown wherever nothing was found since.
inline Collection ChapterCollection(const Progress& p, int chapter)
{
    Collection c;
    std::uint8_t offered = 0;
    for (int i = 0; i < pickCount; ++i) {
        if (picks[i].chapter != chapter) continue;
        ++c.total;
        const bool found = p.hasPick(i);
        c.found += found;
        c.unknown += !found && p.has(chapter, ProfileStore::Unrecorded);
        if (picks[i].kind == Kind::Document) { ++c.documents; c.documentsFound += found; }
        else offered |= static_cast<std::uint8_t>(1u << picks[i].skill);
    }
    for (int s = 0; s < SkillCount; ++s)
        if (offered >> s & 1) { ++c.skills; c.skillsFound += p.hasSkill(s); }
    return c;
}

inline Collection LocationCollection(const Progress& p, int location)
{
    Collection sum;
    std::uint8_t offered = 0;
    for (int ch = locations[location].first; ch <= locations[location].last; ++ch) {
        auto c = ChapterCollection(p, ch);
        sum.total += c.total; sum.found += c.found; sum.unknown += c.unknown;
        sum.documents += c.documents; sum.documentsFound += c.documentsFound;
        for (auto& pk : picks)
            if (pk.chapter == ch && pk.kind == Kind::SkillDocument) offered |= static_cast<std::uint8_t>(1u << pk.skill);
    }
    for (int s = 0; s < SkillCount; ++s)
        if (offered >> s & 1) { ++sum.skills; sum.skillsFound += p.hasSkill(s); }
    return sum;
}

// ---------------------------------------------------------------- story
inline bool ChapterVisible(const Progress& p, int chapter) { return p.has(chapter, ProfileStore::Reached); }

inline bool LocationVisible(const Progress& p, int location)
{
    for (int ch = locations[location].first; ch <= locations[location].last; ++ch)
        if (ChapterVisible(p, ch)) return true;
    return false;
}

struct Story { int chapters = 0, completed = 0; bool done() const { return chapters && completed == chapters; } };
inline Story LocationStory(const Progress& p, int location)
{
    Story s;
    for (int ch = locations[location].first; ch <= locations[location].last; ++ch) {
        ++s.chapters;
        s.completed += p.has(ch, ProfileStore::Completed);
    }
    return s;
}

// 100 % stamp: story confirmed and the whole collection confirmed (v2.4-KA-12).
inline bool ChapterStamp(const Progress& p, int chapter)
{
    auto c = ChapterCollection(p, chapter);
    return p.has(chapter, ProfileStore::Completed) && c.complete() && !c.unknown;
}
inline bool LocationStamp(const Progress& p, int location)
{
    auto c = LocationCollection(p, location);
    return LocationStory(p, location).done() && c.complete() && !c.unknown;
}

// Locations in campaign order that the profile has reached (v2.4-KA-10).
inline std::vector<int> VisibleLocations(const Progress& p)
{
    std::vector<int> out;
    for (int l = 0; l < locationCount; ++l) if (LocationVisible(p, l)) out.push_back(l);
    return out;
}

// ---------------------------------------------------------------- progress
inline bool CampaignFinished(const Progress& p) { return p.finished > 0; }
inline bool SRank(const Progress& p, int chapter) { return p.best[chapter].clean >= highest; }
inline int SRanks(const Progress& p) { return LevelsAtLeast(p, highest, true); }
inline bool HasTrophy(const Progress& p, int i) { return p.trophies.count(trophies[i].id) != 0; }
// Badges appear only after the first confirmed campaign end (v2.4-KA-28).
inline bool SRankVisible(const Progress& p, int chapter) { return CampaignFinished(p) && SRank(p, chapter); }

inline int RegularEarned(const Progress& p)
{
    int n = 0;
    for (int i = 0; i < regularCount; ++i) n += HasTrophy(p, i);
    return n;
}

// Cumulative difficulty points per level: 2, 6, 12 or 20 of 20 (v2.4-KA-34).
inline constexpr int difficultyPoints[difficultyCount] = {2, 6, 12, 20};

struct Overall {
    double story = 0, collection = 0, difficulty = 0, trophies = 0, sranks = 0;
    bool secret = false;
    double raw() const { return story + collection + difficulty + trophies + sranks; }
    // Never 100 before everything including the hidden gold (v2.4-KA-27).
    int percent() const {
        const double r = raw();
        if (secret && r >= 100.0 - 1e-9) return 100;
        return (std::min)(99, static_cast<int>(std::floor(r + 0.5)));
    }
};

inline Overall OverallProgress(const Progress& p)
{
    Overall o;
    int completed = 0, points = 0;
    for (int c = 0; c < Campaign::count; ++c) {
        completed += p.has(c, ProfileStore::Completed);
        if (p.best[c].any >= 0) points += difficultyPoints[p.best[c].any];
    }
    o.story = 30.0 * completed / Campaign::count;
    o.collection = 20.0 * PicksFound(p) / pickCount;
    o.difficulty = 20.0 * points / (20.0 * Campaign::count);
    int trophiesEarned = RegularEarned(p) + HasTrophy(p, platinumIndex);
    o.trophies = 25.0 * trophiesEarned / (regularCount + 1);
    o.sranks = 5.0 * SRanks(p) / Campaign::count;
    o.secret = HasTrophy(p, secretIndex);
    return o;
}

// "X/41", "X/41?" from 70 % and "X/42" once the hidden gold is earned (v2.4-KA-33).
inline std::string TrophyCounter(const Progress& p)
{
    const int earned = RegularEarned(p) + HasTrophy(p, platinumIndex) + HasTrophy(p, secretIndex);
    if (HasTrophy(p, secretIndex)) return std::to_string(earned) + "/" + std::to_string(trophyCount);
    return std::to_string(earned) + "/" + std::to_string(trophyCount - 1) + (OverallProgress(p).percent() >= 70 ? "?" : "");
}

// ---------------------------------------------------------------- visibility
enum class Shown { Hidden, Redacted, Open, Earned };
// v2.4-KA-35/36: the hidden gold does not exist until earned, story entries
// stay redacted (GEHEIM) until their chapter was reached.
inline Shown TrophyShown(const Progress& p, int i)
{
    if (HasTrophy(p, i)) return Shown::Earned;
    if (i == secretIndex) return Shown::Hidden;
    if (trophies[i].secretUntil >= 0 && !ChapterVisible(p, trophies[i].secretUntil)) return Shown::Redacted;
    return Shown::Open;
}

inline Amount TrophyAmount(const Progress& p, int i)
{
    if (i == platinumIndex) return {static_cast<std::uint64_t>(RegularEarned(p)), static_cast<std::uint64_t>(regularCount)};
    if (i == secretIndex) return {static_cast<std::uint64_t>(SRanks(p)), static_cast<std::uint64_t>(Campaign::count)};
    return trophies[i].amount(p);
}

// ---------------------------------------------------------------- awards
// Awards everything the record now proves. date = yyyymmdd, 0 = taken over
// from the existing record (v2.4-KA-39). Returns the new ids in catalogue
// order, platinum and the hidden gold last.
inline std::vector<int> Award(Progress& p, std::uint32_t date)
{
    std::vector<int> fresh;
    for (int i = 0; i < regularCount; ++i) {
        if (HasTrophy(p, i)) continue;
        auto a = trophies[i].amount(p);
        if (a.have >= a.need) { p.trophies[trophies[i].id] = date; fresh.push_back(i); }
    }
    if (!HasTrophy(p, platinumIndex) && RegularEarned(p) == regularCount) {
        p.trophies[trophies[platinumIndex].id] = date;
        fresh.push_back(platinumIndex);
    }
    // All S-Ranks and the first regular campaign end, in either order (v2.4-KA-25).
    if (!HasTrophy(p, secretIndex) && SRanks(p) == Campaign::count && CampaignFinished(p)) {
        p.trophies[trophies[secretIndex].id] = date;
        fresh.push_back(secretIndex);
    }
    return fresh;
}

// ---------------------------------------------------------------- events
// One level attempt from its start (or the replay's direct start).
struct Run {
    int chapter = -1;
    int difficulty = 0;
    bool clean = true;        // Allow Cheats never effective since the start (v2.4-KA-29/31)
    bool replay = false;
    bool alarm = false;
    bool hurt = false;
    int lowestHealth = 1 << 30;
    int startHealth = -1;
    int koStreak = 0;
};

inline void Bump(Progress& p, const std::string& key, std::uint64_t n = 1) { p.counters[key] += n; }
inline void Mark(Progress& p, const std::string& key, int bit) { p.counters[key] |= 1ULL << bit; }

inline bool FoundPick(Progress& p, int pick)
{
    if (pick < 0 || pick >= pickCount || p.hasPick(pick)) return false;   // once per location (v2.4-KA-14)
    p.found |= 1ULL << pick;
    if (picks[pick].skill >= 0) p.skills |= static_cast<std::uint8_t>(1u << picks[pick].skill);
    return true;
}

// A skill seen in the player's inventory during a classic campaign proves the
// skill, not any of its locations (v2.4-KA-14, legacy takeover).
inline bool OwnSkill(Progress& p, int skill)
{
    if (skill < 0 || skill >= SkillCount || p.hasSkill(skill)) return false;
    p.skills |= static_cast<std::uint8_t>(1u << skill);
    return true;
}

// Difficulty and clean records; a weaker run never lowers them (v2.4-KA-23).
inline bool CompleteLevel(Progress& p, const Run& run, int health)
{
    if (run.chapter < 0 || run.chapter >= Campaign::count) return false;
    auto& b = p.best[run.chapter];
    b.any = static_cast<std::int8_t>((std::max<int>)(b.any, run.difficulty));
    if (run.clean) b.clean = static_cast<std::int8_t>((std::max<int>)(b.clean, run.difficulty));
    if (!run.alarm) Mark(p, "mask.noalarm", run.chapter);
    if (health > 0 && health <= 10) Mark(p, "mask.thread", run.chapter);
    if (!run.hurt && run.startHealth > 0) Mark(p, "mask.untouched", run.chapter);
    return true;
}

enum class Takedown { Kill, Knockout };
struct Hit {
    std::string weapon;      // player's weapon class at the time
    std::string damage;      // victim's HitDamageType class
    bool boss = false;
};

inline Takedown Classify(const Hit& h)
{
    return h.damage == "DTStunned" || h.damage == "DTSureStunned" || h.damage == "DTCouDCross" ||
        h.damage == "DTDropAfterStun" ? Takedown::Knockout : Takedown::Kill;
}

inline void Defeated(Progress& p, Run& run, const Hit& h)
{
    const int family = FamilyOf(h.weapon);
    if (family >= 0) Mark(p, "mask.arsenal", family);
    if (h.boss && run.chapter >= 0) Mark(p, "mask.boss", run.chapter);
    if (Classify(h) == Takedown::Knockout) {
        Bump(p, "ko.total");
        if (family == Improvised) Bump(p, "ko.deco");
        if (h.weapon == "DecoBroom" || h.weapon == "DecoBroomPRock") Bump(p, "ko.broom");
        // A series must hold together (v2.4-KA-41): best streak, never a sum.
        if (!run.alarm) {
            ++run.koStreak;
            if (static_cast<std::uint64_t>(run.koStreak) > p.count("streak.ko")) p.counters["streak.ko"] = run.koStreak;
        }
        return;
    }
    run.koStreak = 0;
    if (h.damage == "DTHeadShot") Bump(p, "kill.headshot");
    if (family == Handgun) Bump(p, "kill.handgun");
    if (family == Shotgun || h.damage == "DTShotGunned") Bump(p, "kill.shotgun");
    if (family == Automatic) Bump(p, "kill.auto");
    if (family == Rifle || h.damage == "DTSniped") Bump(p, "kill.rifle");
    if (family == Crossbow) Bump(p, "kill.crossbow");
    if (family == Knife) Bump(p, "kill.knife");
    if (h.damage == "DTGunnedSilenced" || family == Crossbow || family == Knife) Bump(p, "kill.silent");
}

inline void Alarm(Run& run) { run.alarm = true; run.koStreak = 0; }

inline void Health(Run& run, int health)
{
    if (run.startHealth < 0) run.startHealth = health;
    if (health < run.lowestHealth) run.lowestHealth = health;
    if (run.startHealth > 0 && health < run.startHealth) run.hurt = true;
}

inline void PlayerDied(Progress& p, Run& run, const std::string& damage)
{
    if (damage == "DTFell" || damage == "fell") Bump(p, "death.fall");
    run.koStreak = 0;
}

// Effective Allow Cheats at any time spoils the run until a full restart.
inline void Cheats(Run& run, bool allowed) { if (allowed) run.clean = false; }
}
