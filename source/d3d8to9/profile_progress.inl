// Companion files per native Save/*.pro, see profile_store.hpp.
// Never write into a game save.
#include "profile_store.hpp"
namespace {
namespace fs = std::filesystem;
fs::path saveDir, activeSave;
ProfileStore::Profile companion;
Campaign::Record progress;
int liveChapter = -1;
int sessionChapter = -1;  // last campaign chapter of this profile since a menu
bool inCampaign = false;

using ProfileStore::AtomicText;

bool StoreProgress(const Campaign::Record& r)
{
    return !activeSave.empty() && ProfileStore::WriteGallery(activeSave, companion, r);
}

// Reached and completed chapters live in MF2 (v2.4-KA-16), which also takes
// over v2.3's MF1 high-water mark.
bool StoreChapter(int from, int to, bool credits)
{
    if (activeSave.empty()) return true;
    auto next = companion.progress;
    if (!(credits ? ProfileStore::Finish(next, from) : ProfileStore::Enter(next, from, to))) return true;
    return ProfileStore::WriteProgress(activeSave, companion, next);
}

const char* StateName(ProfileStore::State s)
{
    constexpr const char* names[]{"missing","ok","corrupt","newer"};
    return names[static_cast<int>(s)];
}

void UseSave(const fs::path& path)
{
    if (path == activeSave) return;
    activeSave = path;
    inCampaign = false;
    sessionChapter = -1;
    companion = ProfileStore::Read(path);
    progress = companion.galleryState == ProfileStore::State::Ok ? companion.gallery : Campaign::Record{};
    selectedBackground.store(progress.selected());
    Log("Gallery: profile=%d current=%d unlocked=%d", !path.empty(),progress.current,progress.furthest);
    if (!path.empty())
        Log("Profile: gallery=%s progress=%s reached=%d", StateName(companion.galleryState),
            StateName(companion.progressState), companion.progress.reached());
}

fs::path FindSave(const std::string& name)
{
    if (name.empty() || name.size()>128 || name.find_first_of("\\/:*?\"<>|")!=std::string::npos) return {};
    std::error_code ec;
    auto file=saveDir / (name+".pro");
    return fs::is_regular_file(file,ec) ? file : fs::path{};
}

void StartGallery(const fs::path& system)
{
    saveDir=system.parent_path()/L"Save";
    std::ifstream last(saveDir/L"Mongoose.last");
    std::string name;
    std::getline(last,name);
    auto path=FindSave(name);
    if (path.empty())
    {
        std::error_code ec;
        for (fs::directory_iterator it(saveDir,ec), end; !ec && it!=end; it.increment(ec))
        {
            if (_wcsicmp(it->path().extension().c_str(),L".pro") || !it->is_regular_file(ec)) continue;
            if (!path.empty()) { path.clear(); break; }
            path=it->path();
        }
    }
    UseSave(path);
    selectedBackground.store(progress.selected());
}
}
void CampaignFrame(const char* map, const char* profile, bool selecting)
{
    if (galleryNames.empty()) return;
    if (profile && *profile)
    {
        auto file=FindSave(profile);
        if (!file.empty()) UseSave(file);
    }
    if (selecting) { inCampaign=false; sessionChapter=-1; return; }
    const int chapter=Campaign::chapter(map);
    if (chapter<0)
    {
        // Menus, multiplayer and other maps break the chain of chapters.
        if (map && !_stricmp(map,"mapcredits") && !StoreChapter(sessionChapter,-1,true))
            Log("Profile: cannot persist campaign completion");
        if (map && *map) sessionChapter=-1;
        return;
    }
    liveChapter=chapter;
    Log("Gallery: map=%s chapter=%d",map,chapter);
    if (activeSave.empty()) return;
    auto next=progress;
    if (next.visit(chapter))
    {
        if (!StoreProgress(next)) Log("Gallery: cannot persist progress");
        progress=next;
        selectedBackground.store(progress.selected());
    }
    if (!StoreChapter(sessionChapter,chapter,false)) Log("Profile: cannot persist chapter %d",chapter);
    sessionChapter=chapter;
    if (!inCampaign)
        AtomicText(saveDir/L"Mongoose.last",activeSave.stem().string()+"\n");
    inCampaign=true;
}
bool GalleryUnlocked(int id) { return progress.unlocked(id); }
int GallerySelected() { return progress.selected(); }
bool GalleryFollow() { return progress.follow; }
bool GalleryChoose(bool follow,int fixed)
{
    auto next=progress;
    next.follow=follow;
    if (!follow && fixed>=0) next.fixed=fixed;
    if (!StoreProgress(next)) return false;
    progress=next;
    selectedBackground.store(next.selected());
    return true;
}
