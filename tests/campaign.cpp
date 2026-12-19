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

int main()
{
    auto root=fs::temp_directory_path()/("gallery-test-"+std::to_string(GetCurrentProcessId()));
    root += std::to_string(GetTickCount64());
    assert(fs::create_directory(root));
    fs::create_directory(root/"Save");
    std::ofstream(root/"Save"/"Alpha.pro")<<"untouched";
    StartGallery(root/"system");
    assert(!GalleryUnlocked(6) && GalleryFollow());
    for (int i=0;i<Campaign::count;++i) {
        CampaignFrame(Campaign::maps[i].name,"Alpha",false);
        assert(GallerySelected()==Campaign::image(i));
        assert(GalleryUnlocked(GallerySelected()));
        assert(!GalleryUnlocked(Campaign::image(i+1)) || i+1==Campaign::count);
    }
    CampaignFrame("prock04b","Alpha",false);
    assert(CurrentStoryChapter()==14 && GallerySelected()==20 && Campaign::image(liveChapter)==20);
    assert(std::string_view(Campaign::maps[14].title)=="Canyon II");
    assert(std::string_view(Campaign::maps[14].art)=="DE6EEFC7EADCC9F1");
    CampaignFrame("spads01","Alpha",false);
    assert(CurrentStoryChapter()==15 && GallerySelected()==21);
    CampaignFrame("plage00","Alpha",false);
    assert(GallerySelected()==3 && GalleryUnlocked(38));
    assert(GalleryChoose(false,38));
    CampaignFrame("banque01","Alpha",false);
    assert(GallerySelected()==38 && liveChapter==1);
    std::ofstream(root/"Save"/"Beta.pro")<<"other";
    CampaignFrame("plage01","Beta",false);
    assert(GalleryFollow() && !GalleryUnlocked(6) && !GalleryChoose(false,6));
    CampaignFrame("","Alpha",true);
    assert(!GalleryFollow() && GallerySelected()==38);
    assert(GalleryChoose(true,0) && GallerySelected()==6);
    UseSave({});
    StartGallery(root/"system");
    assert(activeSave.stem()=="Beta");
    assert(FindSave("../Alpha").empty());
    CampaignFrame("","Alpha",true);
    assert(GallerySelected()==6 && GalleryUnlocked(38));
    std::string data;
    std::ifstream(activeSave)>>data;
    assert(data=="untouched");
    assert(!ArchiveProfile("../Alpha") && !ArchiveProfile("Beta"));
    assert(ArchiveProfile("Alpha"));
    assert(FindSave("Alpha").empty() && !fs::exists(saveDir/"Alpha.pro.mongoose"));
    assert(!FindSave("Beta").empty() && CurrentStoryChapter()==-1);
    auto backup = fs::directory_iterator(saveDir/"ProfileBackups")->path();
    assert(fs::exists(backup/"Alpha.pro.mongoose"));
    std::ifstream(backup/"Alpha.pro")>>data;
    assert(data=="untouched");
    std::ofstream(saveDir/"Solo.pro")<<"solo";
    CampaignFrame("","Solo",true);
    assert(ArchiveProfile("Solo") && FindSave("Solo").empty());
    fs::remove_all(root);
}
