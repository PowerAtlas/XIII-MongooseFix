// Replay rules (decisions 0001-0003, v2.4-KA-02..05, 15..21).
#define NOMINMAX
#include <windows.h>
#include <cassert>
#include <cstdio>
#include "../source/journey/replay.hpp"

using namespace Journey;
using namespace Journey::Replays;
using ProfileStore::Progress;

int main()
{
    Progress p;
    p.chapters[0] = p.chapters[1] = ProfileStore::Reached | ProfileStore::Completed;
    p.chapters[2] = ProfileStore::Reached;
    p.skills = 1u << DualWeapon | 1u << Sniper;
    // Only reached sections, any mode but the classic campaign gets profile skills.
    assert(CanStart(p, 0) && CanStart(p, 2) && !CanStart(p, 3) && !CanStart(p, -1));
    assert(ProfileSkills(p, Mode::Campaign) == 0);
    assert(ProfileSkills(p, Mode::Plus) == p.skills && ProfileSkills(p, Mode::Replay) == p.skills);
    // The successor only when reached before; a replay unlocks nothing (KA-15).
    assert(ExitsAfter(p, 1).next == 2);
    assert(ExitsAfter(p, 2).next == -1);
    assert(ExitsAfter(p, Campaign::count - 1).next == -1);
    // One replay save per profile, overwrite needs a saved checkpoint (KA-19).
    assert(!NeedsOverwrite(p) && !CanContinue(p));
    Begin(p, 1, 3);
    assert(!NeedsOverwrite(p) && !CanContinue(p) && p.replay.difficulty == 3);
    Saved(p, 1, true);
    assert(NeedsOverwrite(p) && CanContinue(p));
    Advance(p, 2);
    Saved(p, 2, false);
    assert(p.replay.chapter == 2 && !p.replay.clean && p.replay.difficulty == 3);
    // The replay line survives the MF2 round trip.
    auto file = std::filesystem::temp_directory_path() / ("replay-" + std::to_string(GetTickCount64()));
    ProfileStore::AtomicText(file, ProfileStore::FormatProgress(p));
    Progress back;
    assert(ProfileStore::ReadProgress(file, back) == ProfileStore::State::Ok && back == p);
    // Older lines without the saved flag still read.
    ProfileStore::AtomicText(file, "MF2\nreplay banque01 1 1\n");
    assert(ProfileStore::ReadProgress(file, back) == ProfileStore::State::Ok && back.replay.saved && back.replay.chapter == 1);
    ProfileStore::AtomicText(file, "MF2\nreplay banque01 1 1 2\n");
    assert(ProfileStore::ReadProgress(file, back) == ProfileStore::State::Corrupt);
    std::filesystem::remove(file);
    // Preselection follows the campaign, unknown falls back to Normal (KA-21).
    assert(Preselect(-1) == 1 && Preselect(0) == 0 && Preselect(9) == highest);
    assert(TravelUrl(1, 2) == "Banque01.unr?Difficulty=2" && TravelUrl(40, 0).empty());
    // Redirect compares whole paths, case-insensitively.
    auto save = std::filesystem::temp_directory_path() / "Prof.pro";
    assert(Redirects(save, (std::filesystem::temp_directory_path() / "PROF.PRO").wstring()));
    assert(!Redirects(save, (std::filesystem::temp_directory_path() / "Prof.pro.mongoose2").wstring()));
    assert(ReplaySave(save).filename() == "Prof.pro.replay");
    // New Game+ only after a regular campaign end (KA-20).
    assert(!PlusAvailable(p));
    p.finished = 1;
    assert(PlusAvailable(p));
    std::puts("replay ok");
    return 0;
}
