// U95: two existing v2.3 (MF1) profiles survive the switch to v2.4 and a
// restart with identical gallery, active profile and native save.
#define NOMINMAX
#include <windows.h>
#include <cassert>
#include <filesystem>
#include <fstream>
#include <atomic>
#include <iterator>
#include "../source/d3d8to9/campaign.hpp"
static std::atomic<int> selectedBackground{0};
static std::string galleryNames="test";
static void Log(const char*,...) {}
#include "../source/d3d8to9/profile_progress.inl"

static std::string Bytes(const fs::path& p)
{
    std::ifstream in(p, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}
static void Put(const fs::path& p, const std::string& s) { std::ofstream(p, std::ios::binary) << s; }

static void Restart(const fs::path& system) { UseSave({}); StartGallery(system); }

int main()
{
    using namespace ProfileStore;
    auto root=fs::temp_directory_path()/("profile-store-"+std::to_string(GetCurrentProcessId()));
    root += std::to_string(GetTickCount64());
    assert(fs::create_directory(root));
    auto save=root/"Save", system=root/"system";
    fs::create_directory(save);

    // State as v2.3.2 leaves it: Alpha at the Bank with a fixed picture,
    // Beta further on and following the campaign, Alpha last active.
    const std::string alphaPro="native alpha \x01\x02", betaPro="native beta";
    Put(save/"Alpha.pro", alphaPro);
    Put(save/"Beta.pro", betaPro);
    const std::string alphaMf1="MF1 1 1 6 0\n", betaMf1="MF1 4 5 0 1\n";
    Put(save/"Alpha.pro.mongoose", alphaMf1);
    Put(save/"Beta.pro.mongoose", betaMf1);
    Put(save/"Mongoose.last", "Alpha\n");

    // The shared reader understands both MF1 records without writing.
    {
        auto a=Read(save/"Alpha.pro"), b=Read(save/"Beta.pro");
        assert(a.galleryState==State::Ok && a.progressState==State::Missing);
        assert(a.gallery.current==1 && a.gallery.furthest==1 && a.gallery.fixed==6 && !a.gallery.follow);
        assert(b.gallery.current==4 && b.gallery.furthest==5 && b.gallery.follow);
        // Reached chapters come from the MF1 mark, collections stay unknown.
        assert(a.progress.reached()==2 && b.progress.reached()==6);
        for (int i=0;i<=5;++i) assert(b.progress.has(i,Reached) && b.progress.has(i,Unrecorded));
        assert(!b.progress.has(6,Reached) && !b.progress.has(0,Completed));
        assert(!fs::exists(save/"Alpha.pro.mongoose2"));
    }

    // Gallery and active profile after the switch and after a restart.
    for (int run=0; run<2; ++run) {
        StartGallery(system);
        assert(activeSave.stem()=="Alpha");
        assert(!GalleryFollow() && GallerySelected()==6 && GalleryUnlocked(6) && !GalleryUnlocked(7));
        CampaignFrame("","Beta",true);
        assert(GalleryFollow() && GallerySelected()==Campaign::image(4) && GalleryUnlocked(Campaign::image(5)));
        CampaignFrame("","Alpha",true);
        UseSave({});
    }
    // Reading and switching changed no file.
    assert(Bytes(save/"Alpha.pro.mongoose")==alphaMf1 && Bytes(save/"Beta.pro.mongoose")==betaMf1);
    assert(Bytes(save/"Mongoose.last")=="Alpha\n");
    assert(!fs::exists(save/"Alpha.pro.mongoose2") && !fs::exists(save/"Beta.pro.mongoose2"));

    // Continuing Beta in the campaign: MF1 stays in v2.3 format, MF2 records
    // the new chapter without claiming collections there.
    StartGallery(system);
    CampaignFrame("hual01b","Beta",false);
    assert(Bytes(save/"Beta.pro.mongoose")=="MF1 5 5 0 1\n");
    CampaignFrame("hual02","Beta",false);
    assert(Bytes(save/"Beta.pro.mongoose")=="MF1 6 6 0 1\n");
    assert(Bytes(save/"Mongoose.last")=="Beta\n");
    {
        auto b=Read(save/"Beta.pro");
        assert(b.progressState==State::Ok && b.progress.reached()==7);
        assert(b.progress.has(6,Reached) && !b.progress.has(6,Unrecorded));
        assert(b.progress.has(5,Unrecorded));
    }
    Restart(system);
    assert(activeSave.stem()=="Beta" && GallerySelected()==Campaign::image(6));
    // Native saves are never written.
    assert(Bytes(save/"Alpha.pro")==alphaPro && Bytes(save/"Beta.pro")==betaPro);

    // Back on v2.3 for a while: it advances MF1 only. v2.4 takes the new
    // high-water mark over without losing its own record.
    Put(save/"Beta.pro.mongoose", "MF1 8 8 0 1\n");
    Restart(system);
    {
        auto b=Read(save/"Beta.pro");
        assert(b.progress.reached()==9 && b.progress.has(8,Unrecorded) && !b.progress.has(6,Unrecorded));
    }
    assert(GallerySelected()==Campaign::image(8));

    // MF2 keeps lines it does not know, and CRLF from editors is accepted.
    Put(save/"Alpha.pro.mongoose2", "MF2\r\nmap plage01 1\r\nnote later 3\r\nmap future99 1\r\n");
    {
        auto a=Read(save/"Alpha.pro");
        assert(a.progressState==State::Ok && a.progress.extra.size()==2);
        auto next=a.progress; next.chapters[2]|=Reached;
        assert(WriteProgress(save/"Alpha.pro", a, next));
        auto again=Read(save/"Alpha.pro");
        assert(again.progress==a.progress && a.progress.mark==1 && a.progress.has(2,Reached));
        auto text=Bytes(save/"Alpha.pro.mongoose2");
        assert(text.find("note later 3\n")!=std::string::npos && text.find("map future99 1\n")!=std::string::npos);
    }

    // A later format is read-only: neither file is replaced.
    Put(save/"Alpha.pro.mongoose2", "MF3 whatever\n");
    Put(save/"Alpha.pro.mongoose", "MF7 1 2 3\n");
    {
        auto a=Read(save/"Alpha.pro");
        assert(a.progressState==State::Newer && a.galleryState==State::Newer);
        assert(!WriteProgress(save/"Alpha.pro", a, a.progress));
        assert(!WriteGallery(save/"Alpha.pro", a, Campaign::Record{}));
        assert(Bytes(save/"Alpha.pro.mongoose2")=="MF3 whatever\n");
        assert(Bytes(save/"Alpha.pro.mongoose")=="MF7 1 2 3\n");
    }

    // A damaged record is set aside once instead of being overwritten.
    Put(save/"Alpha.pro.mongoose", "MF1 9 2 0 1\n");      // current > furthest
    Put(save/"Alpha.pro.mongoose2", "MF2\nmap plage01 x\n");
    CampaignFrame("","Alpha",true);
    assert(companion.galleryState==State::Corrupt && companion.progressState==State::Corrupt);
    assert(GalleryFollow() && !GalleryUnlocked(6));
    CampaignFrame("plage01","Alpha",false);
    assert(Bytes(save/"Alpha.pro.mongoose.bad")=="MF1 9 2 0 1\n");
    assert(Bytes(save/"Alpha.pro.mongoose2.bad")=="MF2\nmap plage01 x\n");
    assert(Bytes(save/"Alpha.pro.mongoose")=="MF1 0 0 0 1\n");
    assert(Read(save/"Alpha.pro").progressState==State::Ok);
    assert(Bytes(save/"Alpha.pro")==alphaPro);

    // Duplicate or out-of-range entries are damage, not data.
    Progress p;
    Put(root/"dup", "MF2\nmap plage01 1\nmap plage01 3\n");
    assert(ReadProgress(root/"dup",p)==State::Corrupt);
    Put(root/"big", "MF2\nmap plage01 300\n");
    assert(ReadProgress(root/"big",p)==State::Corrupt);
    Put(root/"tail", "MF2\nmap plage01 1 2\n");
    assert(ReadProgress(root/"tail",p)==State::Corrupt);
    Put(root/"empty", "");
    assert(ReadProgress(root/"empty",p)==State::Corrupt);
    assert(ReadProgress(root/"none",p)==State::Missing);

    UseSave({});
    // A failed archive must restore MF1 and MF2. A new profile with the
    // same name must never inherit the archived replay or progress.
    CampaignFrame("", "Alpha", true);
    auto mf2 = Bytes(save/"Alpha.pro.mongoose2");
    fs::create_directory(save/"Alpha.pro.replay");
    assert(!ArchiveProfile("Alpha"));
    assert(Bytes(save/"Alpha.pro.mongoose2")==mf2);
    assert(Bytes(save/"Alpha.pro.mongoose")=="MF1 0 0 0 1\n");
    fs::remove(save/"Alpha.pro.replay");
    Put(save/"Alpha.pro.replay", "checkpoint");
    Put(save/"Alpha.pro.replay.mongoose", "gallery");
    assert(ArchiveProfile("Alpha"));
    auto archived = fs::directory_iterator(save/"ProfileBackups")->path();
    assert(Bytes(archived/"Alpha.pro")==alphaPro);
    assert(Bytes(archived/"Alpha.pro.mongoose2")==mf2);
    assert(Bytes(archived/"Alpha.pro.replay")=="checkpoint");
    assert(Bytes(archived/"Alpha.pro.replay.mongoose")=="gallery");
    assert(Bytes(save/"Beta.pro")==betaPro);
    for (auto suffix : profileSuffixes)
        assert(!fs::exists((save/"Alpha.pro") += suffix));
    fs::remove_all(root);
    return 0;
}
