// Companion files per native Save/*.pro, see profile_store.hpp.
// Never write into a game save.
#include "profile_store.hpp"
#include <functional>
CampaignStep CampaignFrame(const char* map, const char* profile, bool selecting, bool replay = false);
namespace {
namespace fs = std::filesystem;
constexpr const wchar_t* profileSuffixes[]{L".mongoose", L".mongoose2", L".replay", L".replay.mongoose", L""};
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
CampaignStep CampaignFrame(const char* map, const char* profile, bool selecting, bool replay)
{
    CampaignStep step;
    if (galleryNames.empty()) return step;
    if (profile && *profile)
    {
        auto file=FindSave(profile);
        if (!file.empty()) UseSave(file);
    }
    if (selecting) { inCampaign=false; sessionChapter=-1; return step; }
    const int chapter=Campaign::chapter(map);
    if (chapter<0)
    {
        // Menus, multiplayer and other maps break the chain of chapters.
        if (map && !_stricmp(map,"mapcredits") && !replay)
        {
            step.left=sessionChapter;
            step.credits=sessionChapter==Campaign::count-1;
            if (!StoreChapter(sessionChapter,-1,true)) Log("Profile: cannot persist campaign completion");
        }
        if (map && *map) sessionChapter=-1;
        return step;
    }
    liveChapter=chapter;
    step.entered=chapter;
    step.fresh=!_stricmp(map,"plage00");
    Log("Gallery: map=%s chapter=%d replay=%d",map,chapter,replay);
    // A replay leaves the campaign's story, gallery and continuation alone (decision 0001).
    if (replay) { sessionChapter=-1; return step; }
    if (sessionChapter>=0 && chapter==sessionChapter+1) step.left=sessionChapter;
    if (activeSave.empty()) return step;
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
    return step;
}
const ProfileStore::Progress& JourneyRecord() { return companion.progress; }
std::filesystem::path JourneySave() { return activeSave; }
bool JourneyEdit(const std::function<void(ProfileStore::Progress&)>& change)
{
    if (activeSave.empty()) return false;
    auto next=companion.progress;
    change(next);
    if (next==companion.progress) return true;
    if (ProfileStore::WriteProgress(activeSave,companion,next)) return true;
    Log("Profile: cannot persist v2.4 progress");
    return false;
}
// Renames Save/<old>.pro and every companion file as one step (v2.4-KA-47).
// Any failure moves the already renamed files back.
bool JourneyRename(const std::string& from, const std::string& to, std::string& error)
{
    auto source=FindSave(from);
    if (source.empty()) { error="Profile not found"; return false; }
    if (to.empty() || to.size()>32 || to.find_first_of("\\/:*?\"<>|.")!=std::string::npos || to.front()==' ' || to.back()==' ')
        { error="Invalid name"; return false; }
    std::error_code ec;
    auto target=saveDir/(to+".pro");
    if (_stricmp(from.c_str(),to.c_str()) && fs::exists(target,ec)) { error="A profile with this name exists"; return false; }
    std::vector<std::pair<fs::path,fs::path>> moved;
    for (auto suffix:profileSuffixes)
    {
        auto a=source; a+=suffix;
        auto b=target; b+=suffix;
        if (!fs::exists(a,ec)) continue;
        if (!MoveFileExW(a.c_str(),b.c_str(),MOVEFILE_WRITE_THROUGH))
        {
            for (auto it=moved.rbegin(); it!=moved.rend(); ++it) MoveFileExW(it->second.c_str(),it->first.c_str(),MOVEFILE_WRITE_THROUGH);
            error="Could not rename the profile files";
            return false;
        }
        moved.emplace_back(a,b);
    }
    std::string last;
    std::getline(std::ifstream(saveDir/L"Mongoose.last"),last);
    if (!_stricmp(last.c_str(),from.c_str())) AtomicText(saveDir/L"Mongoose.last",to+"\n");
    if (activeSave==source) { activeSave.clear(); UseSave(target); }
    Log("Profile: renamed %s to %s",from.c_str(),to.c_str());
    return true;
}
bool GalleryUnlocked(int id) { return progress.unlocked(id); }
int CurrentStoryChapter() { return activeSave.empty() ? -1 : progress.current; }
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

// Move the save and its companions out of the game's *.pro scan. A fresh directory per
// operation prevents a later profile with the same name replacing a backup.
bool ArchiveProfile(const std::string& name)
{
    if (saveDir.empty() || name.empty() || name.find_first_of("<>|:*?\"/\\") != name.npos)
        return false;
    const auto file = FindSave(name);
    if (file.empty() || file != activeSave || inCampaign) return false;
    auto folder = saveDir / L"ProfileBackups";
    std::error_code ec;
    fs::create_directory(folder, ec);
    if (ec || fs::is_symlink(folder, ec) || ec) return false;
    folder /= std::to_wstring(GetTickCount64()) + L"-" + std::to_wstring(GetCurrentProcessId());
    if (!fs::create_directory(folder, ec)) return false;
    // Move the native save last. Restore earlier moves if any companion is locked.
    std::vector<std::pair<fs::path, fs::path>> moved;
    for (auto suffix : profileSuffixes)
    {
        auto source = file;
        source += suffix;
        const auto target = folder / source.filename();
        if (*suffix && !fs::exists(source, ec) && !ec) continue;
        if (ec || !fs::is_regular_file(source, ec) || !MoveFileW(source.c_str(), target.c_str()))
        {
            for (auto it = moved.rbegin(); it != moved.rend(); ++it)
                if (!MoveFileW(it->second.c_str(), it->first.c_str()))
                    Log("Profile: file remains in ProfileBackups");
            fs::remove(folder, ec);
            return false;
        }
        moved.emplace_back(source, target);
    }
    UseSave({});
    Log("Profile: archived selected profile, files=%d", static_cast<int>(moved.size()));
    return true;
}
