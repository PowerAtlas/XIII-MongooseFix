// U96: visits and regular completions at Beach and Bank survive a restart
// separately. Loading an older save removes no proof.
#define NOMINMAX
#include <windows.h>
#include <cassert>
#include <filesystem>
#include <fstream>
#include <atomic>
#include "../source/d3d8to9/campaign.hpp"
static std::atomic<int> selectedBackground{0};
static std::string galleryNames="test";
static void Log(const char*,...) {}
#include "../source/d3d8to9/profile_progress.inl"

using namespace ProfileStore;
static fs::path root, save, sys;
static Progress Now(const char* name) { return Read(save/(std::string(name)+".pro")).progress; }
static void Restart() { UseSave({}); StartGallery(sys); }
static void Play(const char* map, const char* name="Alpha") { CampaignFrame(map,name,false); }
static int beach() { return Campaign::chapter("plage01"); }
static int bank() { return Campaign::chapter("banque01"); }
static int fbi() { return Campaign::chapter("amos01"); }

int main()
{
    root=fs::temp_directory_path()/("chapter-record-"+std::to_string(GetCurrentProcessId()));
    root += std::to_string(GetTickCount64());
    assert(fs::create_directory(root));
    save=root/"Save"; sys=root/"system";
    fs::create_directory(save);
    std::ofstream(save/"Alpha.pro")<<"a";
    std::ofstream(save/"Beta.pro")<<"b";

    // Pure rules first.
    {
        Progress p;
        assert(Enter(p,-1,0) && p.has(0,Reached) && !p.has(0,Completed));
        assert(!Enter(p,0,0) && !p.has(0,Completed));          // plage00 -> plage01
        assert(Enter(p,0,1) && p.has(0,Completed) && !p.has(1,Completed));
        assert(!Enter(p,1,0) && p.has(0,Completed));          // older save
        assert(Enter(p,0,2) && p.has(2,Reached) && !p.has(1,Completed));  // skip
        assert(!Enter(p,-1,Campaign::count) && !Finish(p,0) && p.finished==0);
        assert(Finish(p,Campaign::count-1) && p.finished==1 && p.has(Campaign::count-1,Completed));
    }

    // Prologue and beach: visited, not completed, across a restart.
    StartGallery(sys);
    Play("plage00"); Play("plage01");
    Restart();
    assert(activeSave.stem()=="Alpha");
    assert(Now("Alpha").has(beach(),Reached) && !Now("Alpha").has(beach(),Completed));
    assert(!Now("Alpha").has(bank(),Reached));

    // The game restarted at the beach save: a regular end of the beach
    // completes it, the bank is reached only.
    Play("plage01"); Play("banque01");
    Restart();
    {
        auto p=Now("Alpha");
        assert(p.has(beach(),Completed) && p.has(bank(),Reached) && !p.has(bank(),Completed));
    }

    // Loading an older beach save and returning to the menu keeps everything.
    Play("plage01");
    Play("mapmenu");
    Restart();
    {
        auto p=Now("Alpha");
        assert(p.has(beach(),Completed) && p.has(bank(),Reached));
    }

    // The menu broke the chain: a bank save loaded from there and the FBI
    // reached directly prove nothing about earlier chapters.
    Play("plage01"); Play("mapmenu"); Play("banque01");
    assert(!Now("Alpha").has(bank(),Completed));
    Play("amos01");
    Restart();
    {
        auto p=Now("Alpha");
        assert(p.has(bank(),Completed) && p.has(fbi(),Reached) && !p.has(fbi(),Completed));
    }
    // Switching profile on the selection page also breaks the chain.
    Play("amos01");
    CampaignFrame("","Beta",true);
    CampaignFrame("","Alpha",true);
    Play("toits01");
    assert(!Now("Alpha").has(fbi(),Completed));

    // Another profile gets nothing from Alpha's proofs.
    Play("banque01","Beta");
    assert(!Now("Beta").has(beach(),Reached) && Now("Beta").has(bank(),Reached));
    assert(!Now("Beta").has(bank(),Completed));

    // Credits only count straight after the last chapter.
    Play("mapcredits","Beta");
    assert(Now("Beta").finished==0);
    Play("bateau01","Beta"); Play("mapcredits","Beta");
    {
        auto p=Now("Beta");
        assert(p.finished==1 && p.has(Campaign::count-1,Completed));
    }
    Play("mapcredits","Beta");
    assert(Now("Beta").finished==1);
    assert(Now("Alpha").finished==0);

    // The MF1 gallery record follows the visits as in v2.3.
    {
        auto a=Read(save/"Alpha.pro");
        assert(a.galleryState==State::Ok && a.gallery.furthest==Campaign::chapter("toits01"));
    }
    std::string data;
    std::ifstream(save/"Alpha.pro")>>data;
    assert(data=="a");
    UseSave({});
    fs::remove_all(root);
    return 0;
}
