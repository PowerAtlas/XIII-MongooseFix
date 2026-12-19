#pragma once
// The 42 trophies (v2.4-KA-32/40): 39 tasks in six categories, the regular
// gold for clean runs, platinum and the hidden gold. Conditions only read the
// profile record, so retroactive awards (v2.4-KA-39) and live awards share
// one rule. Counter keys are written by Journey::Rules from game events.
#include <cstdint>
#include <string>
#include "../d3d8to9/profile_store.hpp"

namespace Journey {

enum class Tier : std::uint8_t { Bronze, Silver, Gold, Platinum };
enum class Category : std::uint8_t { Story, Combat, Stealth, Collection, Special, Difficulty, Mastery };
inline constexpr const char* tierName[] = {"Bronze", "Silver", "Gold", "Platinum"};
inline constexpr const char* categoryName[] = {"Story", "Combat", "Stealth", "Collection", "Special actions", "Difficulty", "Mastery"};

// Weapon families for kill counters and the Arsenal trophy.
enum Family : std::uint8_t { Fists, Handgun, Shotgun, Automatic, Rifle, Crossbow, Knife, Grenade, Bazooka, Harpoon, Improvised, FamilyCount };
inline constexpr const char* familyName[FamilyCount] = {
    "Fists", "Handgun", "Shotgun", "Automatic", "Rifle", "Crossbow", "Knife", "Grenade", "Bazooka", "Harpoon", "Improvised"};

inline int FamilyOf(std::string_view weapon)
{
    auto is = [&](std::initializer_list<std::string_view> names) {
        for (auto n : names) if (weapon == n) return true;
        return false;
    };
    if (weapon.starts_with("Deco")) return Improvised;
    if (is({"Fists"})) return Fists;
    if (is({"Beretta", "BerettaPeace", "BerettaPlus", "magnum", "MagnumPlus"})) return Handgun;
    if (is({"FusilPompe"})) return Shotgun;
    if (is({"m16", "M16Peace", "M16Plus", "kalash", "MiniUzi", "MiniUziPlus", "m60"})) return Automatic;
    if (is({"FusilSnipe", "FusilChasse"})) return Rifle;
    if (is({"arbalete", "ArbaleteX3"})) return Crossbow;
    if (is({"TKnife"})) return Knife;
    if (is({"Grenad", "GrenadB", "FGrenad", "FGrenadB"})) return Grenade;
    if (is({"Bazook"})) return Bazooka;
    if (is({"LHarpon"})) return Harpoon;
    return -1;
}

struct Amount { std::uint64_t have, need; };

inline bool LevelDone(const ProfileStore::Progress& p, int c)
{
    return p.has(c, ProfileStore::Completed) || p.best[c].any >= 0;
}

inline int PicksFound(const ProfileStore::Progress& p, int kind = -1)
{
    int n = 0;
    for (int i = 0; i < pickCount; ++i)
        n += p.hasPick(i) && (kind < 0 || static_cast<int>(picks[i].kind) == kind);
    return n;
}

inline int SkillsOwned(const ProfileStore::Progress& p)
{
    int n = 0;
    for (int i = 0; i < SkillCount; ++i) n += p.hasSkill(i);
    return n;
}

inline int Bits(std::uint64_t v) { int n = 0; for (; v; v &= v - 1) ++n; return n; }

inline int LevelsAtLeast(const ProfileStore::Progress& p, int difficulty, bool clean)
{
    int n = 0;
    for (auto& b : p.best) n += (clean ? b.clean : b.any) >= difficulty;
    return n;
}

struct Trophy {
    const char* id;
    Tier tier;
    Category category;
    const char* title;
    const char* task;        // shown once the entry is not secret
    int secretUntil;         // chapter whose first visit reveals the entry, -1 = general
    int chapter;             // linked chapter for the chapter selection, -1 = none
    Amount (*amount)(const ProfileStore::Progress&);
};

namespace Conditions {
using P = const ProfileStore::Progress&;
template <int C> Amount Level(P p) { return {LevelDone(p, C) ? 1u : 0u, 1}; }
template <int C> Amount Boss(P p) { return {p.count("mask.boss") >> C & 1, 1}; }
inline Amount Counter(P p, const char* key, std::uint64_t need) { return {(std::min)(p.count(key), need), need}; }
}

#define MF_COUNTER(key, need) [](const ProfileStore::Progress& p) { return Conditions::Counter(p, key, need); }
inline constexpr Trophy trophies[] = {
    // Story milestones and bosses: 7 bronze, 4 silver, 1 gold.
    {"st_beach", Tier::Bronze, Category::Story, "Washed Ashore", "Complete Brighton Beach.", 0, 0, Conditions::Level<0>},
    {"st_bank", Tier::Bronze, Category::Story, "Early Withdrawal", "Complete the Winslow Bank.", 1, 1, Conditions::Level<1>},
    {"st_roofs", Tier::Silver, Category::Story, "Over the Edge", "Defeat the opponent waiting on the rooftops.", 3, 3, Conditions::Boss<3>},
    {"st_tunnel", Tier::Bronze, Category::Story, "Into the Mountain", "Make it through the tunnel.", 6, 6, Conditions::Level<6>},
    {"st_lodge", Tier::Silver, Category::Story, "Last Resort", "Defeat the opponents at the lodge.", 8, 8, Conditions::Boss<8>},
    {"st_lake", Tier::Bronze, Category::Story, "Lakeside", "Leave Kellownee behind.", 10, 10, Conditions::Level<10>},
    {"st_asylum", Tier::Silver, Category::Story, "Discharged", "Escape from Plain Rock.", 12, 12, Conditions::Level<12>},
    {"st_canyon", Tier::Bronze, Category::Story, "Canyon Run", "Get through the canyon.", 14, 14, Conditions::Level<14>},
    {"st_spads", Tier::Silver, Category::Story, "Graduation Day", "Defeat the SPADS officer at the shore.", 17, 17, Conditions::Boss<17>},
    {"st_sub", Tier::Bronze, Category::Story, "Silent Service", "Defeat the opponent aboard the submarine.", 20, 20, Conditions::Boss<20>},
    {"st_palace", Tier::Bronze, Category::Story, "Palace Intrigue", "Defeat the opponent at the palace.", 23, 23, Conditions::Boss<23>},
    {"st_final", Tier::Gold, Category::Story, "Number Thirteen", "Complete the final chapter.", 32, 32, Conditions::Level<32>},
    // Weapons and combat techniques: 5 bronze, 2 silver, 1 gold.
    {"w_handgun", Tier::Bronze, Category::Combat, "Sidearm", "Defeat 25 enemies with a handgun.", -1, -1, MF_COUNTER("kill.handgun", 25)},
    {"w_shotgun", Tier::Bronze, Category::Combat, "Buckshot", "Defeat 25 enemies with a shotgun.", -1, -1, MF_COUNTER("kill.shotgun", 25)},
    {"w_auto", Tier::Bronze, Category::Combat, "Full Auto", "Defeat 50 enemies with automatic weapons.", -1, -1, MF_COUNTER("kill.auto", 50)},
    {"w_crossbow", Tier::Bronze, Category::Combat, "Bolt from the Blue", "Defeat 10 enemies with the crossbow.", -1, -1, MF_COUNTER("kill.crossbow", 10)},
    {"w_knife", Tier::Bronze, Category::Combat, "Knife Thrower", "Defeat 10 enemies with throwing knives.", -1, -1, MF_COUNTER("kill.knife", 10)},
    {"w_head", Tier::Silver, Category::Combat, "Headhunter", "Land 25 headshots.", -1, -1, MF_COUNTER("kill.headshot", 25)},
    {"w_rifle", Tier::Silver, Category::Combat, "Marksman", "Defeat 25 enemies with a scoped rifle.", -1, -1, MF_COUNTER("kill.rifle", 25)},
    {"w_arsenal", Tier::Gold, Category::Combat, "Arsenal", "Take down an enemy with every kind of weapon, improvised ones included.", -1, -1,
        [](const ProfileStore::Progress& p) { return Amount{static_cast<std::uint64_t>(Bits(p.count("mask.arsenal") & ((1u << FamilyCount) - 1))), FamilyCount}; }},
    // Stealth and silent approach: 3 bronze, 2 silver.
    {"s_ko", Tier::Bronze, Category::Stealth, "Lights Out", "Knock out 10 enemies.", -1, -1, MF_COUNTER("ko.total", 10)},
    {"s_hostage", Tier::Bronze, Category::Stealth, "Human Shield", "Take 5 hostages.", -1, -1, MF_COUNTER("hostage", 5)},
    {"s_silent", Tier::Bronze, Category::Stealth, "Silent Night", "Defeat 15 enemies with silent weapons.", -1, -1, MF_COUNTER("kill.silent", 15)},
    {"s_ghost", Tier::Silver, Category::Stealth, "Ghost", "Complete 5 levels without raising the general alarm.", -1, -1,
        [](const ProfileStore::Progress& p) { return Amount{(std::min<std::uint64_t>)(Bits(p.count("mask.noalarm")), 5), 5}; }},
    {"s_chain", Tier::Silver, Category::Stealth, "Chain of Command", "Knock out 5 enemies in a row without a kill or an alarm in between.", -1, -1, MF_COUNTER("streak.ko", 5)},
    // Documents, skills and Conspiracy: 3 bronze, 2 silver, 1 gold.
    {"c_first", Tier::Bronze, Category::Collection, "Paper Trail", "Find your first document.", -1, -1,
        [](const ProfileStore::Progress& p) { return Amount{(std::min<std::uint64_t>)(PicksFound(p), 1), 1}; }},
    {"c_skills4", Tier::Bronze, Category::Collection, "It's Coming Back", "Regain 4 different skills.", -1, -1,
        [](const ProfileStore::Progress& p) { return Amount{(std::min<std::uint64_t>)(SkillsOwned(p), 4), 4}; }},
    {"c_ten", Tier::Bronze, Category::Collection, "Field Notes", "Find 10 documents.", -1, -1,
        [](const ProfileStore::Progress& p) { return Amount{(std::min<std::uint64_t>)(PicksFound(p), 10), 10}; }},
    {"c_skills", Tier::Silver, Category::Collection, "Total Recall", "Regain every skill.", -1, -1,
        [](const ProfileStore::Progress& p) { return Amount{static_cast<std::uint64_t>(SkillsOwned(p)), SkillCount}; }},
    {"c_files", Tier::Silver, Category::Collection, "Conspiracy Files", "Collect every Conspiracy file.", -1, -1,
        [](const ProfileStore::Progress& p) { return Amount{static_cast<std::uint64_t>(PicksFound(p, 0)), static_cast<std::uint64_t>(DocumentCount())}; }},
    {"c_all", Tier::Gold, Category::Collection, "Complete Dossier", "Find every document.", -1, -1,
        [](const ProfileStore::Progress& p) { return Amount{static_cast<std::uint64_t>(PicksFound(p)), pickCount}; }},
    // Special and humorous actions: 4 bronze, 1 silver.
    {"x_deco", Tier::Bronze, Category::Special, "Interior Decorator", "Knock out an enemy with an improvised object.", -1, -1, MF_COUNTER("ko.deco", 1)},
    {"x_broom", Tier::Bronze, Category::Special, "Clean Sweep", "Knock out an enemy with a broom.", -1, -1, MF_COUNTER("ko.broom", 1)},
    {"x_fall", Tier::Bronze, Category::Special, "Gravity Check", "Learn the hard way that XIII cannot fly.", -1, -1, MF_COUNTER("death.fall", 1)},
    {"x_thread", Tier::Bronze, Category::Special, "By a Thread", "Complete a level with 10 health or less.", -1, -1,
        [](const ProfileStore::Progress& p) { return Amount{p.count("mask.thread") ? 1u : 0u, 1}; }},
    {"x_untouched", Tier::Silver, Category::Special, "Untouchable", "Complete a level without losing health.", -1, -1,
        [](const ProfileStore::Progress& p) { return Amount{p.count("mask.untouched") ? 1u : 0u, 1}; }},
    // Difficulty and campaign completion: 1 bronze, 1 silver, 1 gold.
    {"d_campaign", Tier::Bronze, Category::Difficulty, "Mission Complete", "Complete the campaign.", -1, -1,
        [](const ProfileStore::Progress& p) { return Amount{p.finished ? 1u : 0u, 1}; }},
    {"d_hard", Tier::Silver, Category::Difficulty, "Hardened", "Complete every level on Realistic or higher.", -1, -1,
        [](const ProfileStore::Progress& p) { return Amount{static_cast<std::uint64_t>(LevelsAtLeast(p, secondHighest, false)), Campaign::count}; }},
    {"d_max", Tier::Gold, Category::Difficulty, "Very Hard Indeed", "Complete every level on the highest difficulty.", -1, -1,
        [](const ProfileStore::Progress& p) { return Amount{static_cast<std::uint64_t>(LevelsAtLeast(p, highest, false)), Campaign::count}; }},
    // The regular gold without cheats (v2.4-KA-24).
    {"g_clean", Tier::Gold, Category::Mastery, "Certified Field Operative",
        "Complete every level at least once on Realistic or higher with Allow Cheats switched off "
        "in the Mongoose Fix settings from the start of the level to its end.", -1, -1,
        [](const ProfileStore::Progress& p) { return Amount{static_cast<std::uint64_t>(LevelsAtLeast(p, secondHighest, true)), Campaign::count}; }},
    {"platinum", Tier::Platinum, Category::Mastery, "XIII", "Earn every other regular trophy.", -1, -1, nullptr},
    {"secret", Tier::Gold, Category::Mastery, "Elite Field Operative", "Earn the S-Rank on every level.", -1, -1, nullptr},
};
#undef MF_COUNTER

inline constexpr int trophyCount = static_cast<int>(std::size(trophies));
inline constexpr int regularCount = trophyCount - 2;   // 40, without platinum and the hidden gold
static_assert(trophyCount == 42);

constexpr int TrophyIndex(std::string_view id)
{
    for (int i = 0; i < trophyCount; ++i) if (id == trophies[i].id) return i;
    return -1;
}
inline constexpr int platinumIndex = TrophyIndex("platinum");
inline constexpr int secretIndex = TrophyIndex("secret");
static_assert(platinumIndex == trophyCount - 2 && secretIndex == trophyCount - 1);

constexpr int TierCount(Tier t, bool tasksOnly)
{
    int n = 0;
    for (int i = 0; i < (tasksOnly ? regularCount - 1 : regularCount); ++i) n += trophies[i].tier == t;
    return n;
}
static_assert(TierCount(Tier::Bronze, true) == 23 && TierCount(Tier::Silver, true) == 12 && TierCount(Tier::Gold, true) == 4);
static_assert(TierCount(Tier::Gold, false) == 5);

constexpr int CategoryCount(Category c)
{
    int n = 0;
    for (int i = 0; i < regularCount - 1; ++i) n += trophies[i].category == c;
    return n;
}
static_assert(CategoryCount(Category::Story) == 12 && CategoryCount(Category::Combat) == 8 &&
    CategoryCount(Category::Stealth) == 5 && CategoryCount(Category::Collection) == 6 &&
    CategoryCount(Category::Special) == 5 && CategoryCount(Category::Difficulty) == 3);
}
