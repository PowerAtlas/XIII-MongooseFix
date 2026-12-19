// v2.4 rules with the worked examples of REQUIREMENTS.yml.
#define NOMINMAX
#include <windows.h>
#include <cassert>
#include <cstdio>
#include "../source/journey/rules.hpp"

using namespace Journey;
using ProfileStore::Progress;

static void CompleteAll(Progress& p, int difficulty, bool clean)
{
    for (int c = 0; c < Campaign::count; ++c) {
        p.chapters[c] |= ProfileStore::Reached | ProfileStore::Completed;
        Run r; r.chapter = c; r.difficulty = difficulty; r.clean = clean; r.startHealth = 100;
        CompleteLevel(p, r, 100);
    }
}

int main()
{
    // Rounding of the tile percentage (KA-12, KA-14).
    assert((Collection{9, 6}).percent() == 67);
    assert((Collection{7, 5}).percent() == 71);
    assert((Collection{0, 0}).percent() == 100);

    // Catalogue sanity.
    assert(pickCount == 23 && DocumentCount() == 5);
    assert(LocationOf(0) == 0 && LocationOf(32) == locationCount - 1 && LocationOf(12) == 5);

    Progress p;
    assert(VisibleLocations(p).empty());
    p.chapters[0] |= ProfileStore::Reached;
    assert(VisibleLocations(p) == std::vector<int>{0});
    p.chapters[1] |= ProfileStore::Reached;
    assert((VisibleLocations(p) == std::vector<int>{0, 1}));

    // Bank: two skill documents. Beach: nothing to collect.
    auto bank = ChapterCollection(p, 1);
    assert(bank.total == 2 && bank.found == 0 && bank.skills == 2 && !bank.unknown);
    assert(FoundPick(p, PickIndex(1, "SixSenseSkillPick1")) && p.hasSkill(SixSense));
    assert(!FoundPick(p, PickIndex(1, "SixSenseSkillPick1")));     // once per location
    assert(ChapterCollection(p, 1).percent() == 50);
    // Story tick and stamp stay separate (KA-12).
    assert(!ChapterStamp(p, 1));
    FoundPick(p, PickIndex(1, "StunningSkillPick1"));
    assert(ChapterCollection(p, 1).complete() && !ChapterStamp(p, 1));
    p.chapters[1] |= ProfileStore::Completed;
    assert(ChapterStamp(p, 1) && LocationStamp(p, 1));
    p.chapters[0] |= ProfileStore::Completed;
    assert(LocationStamp(p, 0));                                     // nothing to collect

    // Two sniper locations for the same skill count separately (KA-14).
    const int prock01 = PickIndex(11, "SniperSkillPick0"), prock03 = PickIndex(12, "SniperSkillPick0");
    assert(prock01 >= 0 && prock03 >= 0 && prock01 != prock03);
    assert(FoundPick(p, prock01) && p.hasSkill(Sniper));
    assert(!p.hasPick(prock03) && FoundPick(p, prock03));

    // Takeover: unknown until found, blocks the stamp (KA-06).
    Progress legacy;
    legacy.chapters[16] |= ProfileStore::Reached | ProfileStore::Unrecorded | ProfileStore::Completed;
    auto spads = ChapterCollection(legacy, 16);
    assert(spads.total == 3 && spads.unknown == 3 && !ChapterStamp(legacy, 16));
    OwnSkill(legacy, SilentWalk);                                    // a skill proves no location
    assert(ChapterCollection(legacy, 16).unknown == 3);
    FoundPick(legacy, PickIndex(16, "XIIIDocumentPick0"));
    assert(ChapterCollection(legacy, 16).unknown == 2 && ChapterCollection(legacy, 16).found == 1);

    // Difficulty records (KA-23).
    Progress d;
    Run hardCheats; hardCheats.chapter = 4; hardCheats.difficulty = highest; hardCheats.clean = false;
    Run easyClean; easyClean.chapter = 4; easyClean.difficulty = 0;
    CompleteLevel(d, hardCheats, 50);
    CompleteLevel(d, easyClean, 50);
    assert(d.best[4].any == highest && d.best[4].clean == 0 && !SRank(d, 4));
    Run weaker; weaker.chapter = 4; weaker.difficulty = 1;
    CompleteLevel(d, weaker, 50);
    assert(d.best[4].any == highest && d.best[4].clean == 1);

    // Overall progress: everything but S-Ranks = 95 % (KA-34).
    Progress full;
    CompleteAll(full, secondHighest, true);
    for (int i = 0; i < pickCount; ++i) FoundPick(full, i);
    full.finished = 1;
    for (int c = 0; c < Campaign::count; ++c) full.best[c].any = highest;   // with cheats
    for (int i = 0; i < regularCount; ++i) full.trophies[trophies[i].id] = 20261219;
    full.trophies["platinum"] = 20261219;
    auto o = OverallProgress(full);
    assert(std::abs(o.raw() - 95.0) < 1e-9 && o.percent() == 95);
    assert(TrophyCounter(full) == "41/41?");
    // All S-Ranks: secret gold, 100 %, 42/42.
    for (auto& b : full.best) b.clean = highest;
    auto fresh = Award(full, 20261220);
    assert(fresh == std::vector<int>{secretIndex});
    assert(OverallProgress(full).percent() == 100 && TrophyCounter(full) == "42/42");

    // All visible goals without the secret stays below 100 after rounding (KA-27).
    Progress almost = full;
    almost.trophies.erase("secret");
    assert(OverallProgress(almost).percent() == 99);

    // Counter: 37 regular at >= 70 % -> "37/41?", secret gold -> "38/42" (KA-33).
    Progress c37;
    CompleteAll(c37, highest, true);
    for (int i = 0; i < pickCount; ++i) FoundPick(c37, i);
    for (int i = 0; i < 37; ++i) c37.trophies[trophies[i].id] = 1;
    assert(OverallProgress(c37).percent() >= 70);
    assert(TrophyCounter(c37) == "37/41?");
    c37.finished = 1;
    auto got = Award(c37, 2);
    assert(std::find(got.begin(), got.end(), secretIndex) != got.end());
    assert(!HasTrophy(c37, platinumIndex) || RegularEarned(c37) == regularCount);
    // Platinum independent of the secret: the counter shows the real total.
    assert(TrophyCounter(c37).ends_with("/42"));

    // Below 70 % no question mark.
    Progress fresh0;
    assert(TrophyCounter(fresh0) == "0/41");

    // Secret gold needs both proofs; order does not matter (KA-25).
    Progress s;
    for (auto& b : s.best) b = {static_cast<std::int8_t>(highest), static_cast<std::int8_t>(highest)};
    Award(s, 3);
    assert(!HasTrophy(s, secretIndex) && !SRankVisible(s, 0) && SRank(s, 0));
    s.finished = 1;
    auto later = Award(s, 4);
    assert(HasTrophy(s, secretIndex) && SRankVisible(s, 0));
    assert(std::count(later.begin(), later.end(), secretIndex) == 1);
    assert(Award(s, 5).empty());

    // Visibility: story entries redacted until reached, the secret hidden (KA-35/36).
    Progress v;
    assert(TrophyShown(v, TrophyIndex("st_bank")) == Shown::Redacted);
    assert(TrophyShown(v, TrophyIndex("w_handgun")) == Shown::Open);
    assert(TrophyShown(v, secretIndex) == Shown::Hidden);
    v.chapters[1] |= ProfileStore::Reached;
    assert(TrophyShown(v, TrophyIndex("st_bank")) == Shown::Open);

    // Retroactive awards carry date 0 (KA-39).
    Progress r;
    r.chapters[0] |= ProfileStore::Reached | ProfileStore::Completed;
    auto retro = Award(r, 0);
    assert(retro == std::vector<int>{TrophyIndex("st_beach")} && r.trophies["st_beach"] == 0);

    // Events: knockout series and kill counters (KA-41).
    Progress e; Run run; run.chapter = 1;
    for (int i = 0; i < 4; ++i) Defeated(e, run, {"Fists", "DTStunned"});
    Defeated(e, run, {"Beretta", "DTGunned"});
    for (int i = 0; i < 3; ++i) Defeated(e, run, {"DecoBroom", "DTStunned"});
    assert(e.count("ko.total") == 7 && e.count("streak.ko") == 4 && e.count("ko.broom") == 3);
    assert(e.count("kill.handgun") == 1 && (e.count("mask.arsenal") & (1 << Improvised)));
    Defeated(e, run, {"FusilSnipe", "DTHeadShot", true});
    assert(e.count("kill.headshot") == 1 && e.count("kill.rifle") == 1 && (e.count("mask.boss") >> 1 & 1));
    Run cheat; Cheats(cheat, false); assert(cheat.clean); Cheats(cheat, true); Cheats(cheat, false); assert(!cheat.clean);

    // Serialisation round trip of every new field.
    Progress w = e;
    w.trophies["st_beach"] = 0; w.trophies["w_handgun"] = 20261219;
    w.flags.insert("retro"); w.plus = true; w.replay = {16, 2, false};
    w.best[3] = {2, 1}; w.found = 0b101; w.skills = 0b11; w.finished = 2;
    auto text = ProfileStore::FormatProgress(w);
    auto file = std::filesystem::temp_directory_path() / ("journey-" + std::to_string(GetTickCount64()));
    ProfileStore::AtomicText(file, text);
    Progress back;
    assert(ProfileStore::ReadProgress(file, back) == ProfileStore::State::Ok);
    std::filesystem::remove(file);
    assert(back == w);
    std::puts("journey rules ok");
    return 0;
}
