#pragma once
#include <string>
// v2.4 campaign catalogue: locations, collectible pickups, skills and
// difficulties. Pickup actors were read from the stock Maps/*.unr files
// (XIIIDocumentPick and the SkillDocumentPick subclasses, see
// docs/v2.4/catalogue.md); everything else the game hands over by script
// is a story reveal and stays outside the collection (v2.4-KA-13).
#include <array>
#include <cstdint>
#include <string_view>
#include "../d3d8to9/campaign.hpp"

namespace Journey {

// Chapters are Campaign::maps (33 playable levels, plage00 belongs to the
// beach). Locations group them for the comic page (v2.4-KA-07). Names stay
// as spoiler free as the gallery titles.
struct Location { const char* name; int first, last; };
inline constexpr Location locations[] = {
    {"Brighton Beach", 0, 0},
    {"Winslow Bank", 1, 1},
    {"FBI", 2, 3},
    {"Mountains", 4, 8},
    {"Kellownee", 9, 10},
    {"Plain Rock", 11, 12},
    {"Canyon", 13, 14},
    {"SPADS", 15, 17},
    {"Naval Base", 18, 18},
    {"Submarine", 19, 20},
    {"Train", 21, 22},
    {"Palace", 23, 23},
    {"Sanctuary", 24, 27},
    {"SSH1", 28, 31},
    {"Yacht", 32, 32},
};
inline constexpr int locationCount = static_cast<int>(std::size(locations));
static_assert(locations[locationCount - 1].last == Campaign::count - 1);

constexpr int LocationOf(int chapter)
{
    for (int i = 0; i < locationCount; ++i)
        if (chapter >= locations[i].first && chapter <= locations[i].last) return i;
    return -1;
}

// Order of XIIIMenuSkill Doc1..Doc8, so the native texts line up.
enum Skill : std::uint8_t { Stunning, SixSense, SilentWalk, Breath, FirstAid, DualWeapon, PickLock, Sniper, SkillCount };
inline constexpr const char* skillClass[SkillCount] = {
    "StunningSkill", "SixSenseSkill", "SilentWalkSkill", "BreathSkill",
    "FirstAidSkill", "DualWeaponSkill", "PickLockSkill", "SniperSkill"};
inline constexpr const char* skillName[SkillCount] = {
    "Stunning", "Sixth Sense", "Silent Walk", "Breathing",
    "First Aid", "Dual Weapon", "Lock Picking", "Sniper"};

constexpr int SkillFromClass(std::string_view cls)
{
    for (int i = 0; i < SkillCount; ++i) if (cls == skillClass[i]) return i;
    return -1;
}

// A pickup location. Documents (XIIIDocumentPick) are the collectable
// Conspiracy files, skill documents give one skill each (v2.4-KA-14).
enum class Kind : std::uint8_t { Document, SkillDocument };
struct Pick { int chapter; const char* actor; Kind kind; int skill; };
inline constexpr Pick picks[] = {
    {1, "SixSenseSkillPick1", Kind::SkillDocument, SixSense},
    {1, "StunningSkillPick1", Kind::SkillDocument, Stunning},
    {2, "XIIIDocumentPick0", Kind::Document, -1},
    {6, "DualWeaponSkillPick1", Kind::SkillDocument, DualWeapon},
    {7, "SniperSkillPick0", Kind::SkillDocument, Sniper},
    {9, "PickLockSkillPick0", Kind::SkillDocument, PickLock},
    {10, "XIIIDocumentPick0", Kind::Document, -1},
    {11, "FirstAidSkillPick0", Kind::SkillDocument, FirstAid},
    {11, "SniperSkillPick0", Kind::SkillDocument, Sniper},
    {12, "SniperSkillPick0", Kind::SkillDocument, Sniper},
    {12, "XIIIDocumentPick0", Kind::Document, -1},
    {16, "XIIIDocumentPick0", Kind::Document, -1},
    {16, "SilentWalkSkillPick0", Kind::SkillDocument, SilentWalk},
    {16, "SniperSkillPick1", Kind::SkillDocument, Sniper},
    {17, "DualWeaponSkillPick0", Kind::SkillDocument, DualWeapon},
    {18, "FirstAidSkillPick0", Kind::SkillDocument, FirstAid},
    {20, "BreathSkillPick0", Kind::SkillDocument, Breath},
    {20, "PickLockSkillPick0", Kind::SkillDocument, PickLock},
    {22, "DualWeaponSkillPick0", Kind::SkillDocument, DualWeapon},
    {23, "SniperSkillPick0", Kind::SkillDocument, Sniper},
    {25, "SilentWalkSkillPick0", Kind::SkillDocument, SilentWalk},
    {26, "FirstAidSkillPick0", Kind::SkillDocument, FirstAid},
    {32, "XIIIDocumentPick0", Kind::Document, -1},
};
inline constexpr int pickCount = static_cast<int>(std::size(picks));
static_assert(pickCount <= 64, "found picks are stored as a 64-bit mask");

constexpr int PickIndex(int chapter, std::string_view actor)
{
    for (int i = 0; i < pickCount; ++i)
        if (picks[i].chapter == chapter && actor == picks[i].actor) return i;
    return -1;
}

// Titles as the game's map .int files name them ([XIIIDocumentPick0]
// Information); maps without an entry fall back to the game's generic
// pickup message. Skill documents carry the skill they teach.
inline std::string PickTitle(int i)
{
    if (i < 0 || i >= pickCount) return {};
    const auto& pk = picks[i];
    if (pk.kind == Kind::SkillDocument) return std::string("Skill manual: ") + skillName[pk.skill];
    const std::string_view map = Campaign::maps[pk.chapter].name;
    if (map == "kello01b") return "Some info on XVII";
    if (map == "spads02a") return "Dossier Pentagon";
    if (map == "bateau01") return "Some info on I";
    return "Conspiracy document";
}

constexpr int DocumentCount()
{
    int n = 0;
    for (auto& p : picks) n += p.kind == Kind::Document;
    return n;
}

// GameInfo.Difficulty. XIIIMenuDifficultyWindow has four entries
// (nbItems = 4): Arcade, Normal, Realistic, XXX as the menu shows them.
inline constexpr int difficultyCount = 4;
inline constexpr int secondHighest = difficultyCount - 2;
inline constexpr int highest = difficultyCount - 1;
inline constexpr const char* difficultyName[difficultyCount] = {"Arcade", "Normal", "Realistic", "XXX"};

// Maps with a pawn marked bBoss in the stock .unr (Cine2/Cine4/BaseSoldier).
inline constexpr bool bossChapter[Campaign::count] = {
    false, false, false, true, false, false, true, true, true, false, false,
    false, false, false, false, false, false, true, false, false, true, false,
    false, true, false, false, false, false, false, true, false, false, false};
}
