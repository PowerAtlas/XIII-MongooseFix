#pragma once
#include <string_view>
#include <algorithm>

namespace Campaign {
struct Map { const char* name; const char* art; const char* title; };
// The first ten gallery IDs belong to the existing artwork pack. Reuse
// spoiler-free location art from the loading screens for later chapters.
inline constexpr Map maps[] = {
    {"plage01", "359318C45A9EEE70", "Beach"},
    {"banque01", "B11304871DBAD359", "Bank"},
    {"amos01", "", "FBI"},
    {"toits01", "2BA1C343283F8A25", "Rooftops"},
    {"hual01a", "A0801BDC70D90646", "Snow line"},
    {"hual01b", "5E44D8A733ACCD69", "The gate"},
    {"hual02", "4E38AF09B635AC4C", "Tunnel"},
    {"hual04a", "E807CA93D480A4FB", "Cable car"},
    {"hual04c", "E7884FC564344AF9", "The lodge"},
    {"kello01a", "9C79500CE9FA7E14", "Fireplace"},
    {"kello01b", "6F40A07ADBC54D8B", "Desert"},
    {"prock01a", "8AAE8100C20F3725", "Ward"},
    {"prock03", "8AAE8100C20F3725", "Plain Rock II"},
    {"prock04a", "48F5345E08DB8598", "Canyon I"},
    {"prock04b", "DE6EEFC7EADCC9F1", "Canyon II"},
    {"spads01", "BCF109EC866026D2", "Camp"},
    {"spads02a", "13335F6C791BE7B0", "Watchtower"},
    {"spads02b", "BBA5E14B366CCDC7", "Shore"},
    {"base01", "F61D670F7F1B76EB", "Naval base"},
    {"smarin01", "B3FFB576DB4C0274", "Docks"},
    {"smarin02", "349642F204476252", "Bulkhead"},
    {"usa01", "377103904033394E", "Station"},
    {"usa02", "98E854C4A3DE492A", "Freight"},
    {"palace01", "C9C8B1DAFA078FF2", "Palace"},
    {"sanc01", "CBAF5643F834D54E", "Cloister"},
    {"sanc02a", "CA8D8E24C7D5725A", "Courtyard"},
    {"sanc02b", "54A8FBD9C5CF0AEA", "Chapel"},
    {"sanc03", "D8A0911852309A41", "Ruins"},
    {"ssh101a", "C4375F384D574DFC", "Entrance"},
    {"ssh101b", "9DBC43BE401F3DB7", "Corridor"},
    {"ssh101c", "2202FC83339CE48D", "Control room"},
    {"ssh102b", "F1F63612DA902AE8", "Elevator"},
    {"bateau01", "D8CBE42104735444", "Yacht"},
};
inline constexpr int count = sizeof(maps)/sizeof(Map);
inline int chapter(std::string_view name)
{
    if (name == "plage00") return 0;
    for (int i=0;i<count;++i) if (name == maps[i].name) return i;
    return -1;
}
inline int image(int level)
{
    constexpr int first[]{3,6,7,8};
    return level < 0 || level >= count ? 0 : level < 4 ? first[level] : level+6;
}
struct Record {
    int current = -1, furthest = -1, fixed = 0;
    bool follow = true;
    bool visit(int level) {
        if (level < 0 || level >= count || level == current) return false;
        current = level;
        furthest = (std::max)(level,furthest);
        return true;
    }
    bool unlocked(int id) const {
        constexpr int required[]{-1,0,0,0,0,0,1,2,3,3};
        return id >= 0 && id < count+6 && (id < 10 ? required[id] : id-6) <= furthest;
    }
    bool valid() const {
        return current >= -1 && current <= furthest && furthest < count && unlocked(fixed);
    }
    int selected() const { return follow ? image(current) : fixed; }
};
// What a campaign map change meant: the chapter left by a regular step to
// the next one, the chapter entered, the end credits and a new game start.
struct Step { int left = -1; int entered = -1; bool credits = false; bool fresh = false; };
}
using CampaignStep = Campaign::Step;
