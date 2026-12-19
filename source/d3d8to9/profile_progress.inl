// A companion file per native Save/*.pro. Never write into a game save.
namespace {
namespace fs = std::filesystem;
fs::path saveDir, activeSave;
Campaign::Record progress;
int liveChapter = -1;
bool inCampaign = false;

bool AtomicText(fs::path path, const std::string& data)
{
    auto tmp = path;
    tmp += L".tmp";
    std::ofstream out(tmp, std::ios::trunc);
    out << data;
    out.close();
    if (out && MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        return true;
    DeleteFileW(tmp.c_str());
    return false;
}

bool StoreProgress(const Campaign::Record& r)
{
    if (activeSave.empty() || !r.valid()) return false;
    auto path = activeSave;
    path += L".mongoose";
    return AtomicText(path, "MF1 " + std::to_string(r.current) + " " + std::to_string(r.furthest) +
        " " + std::to_string(r.fixed) + " " + std::to_string(r.follow) + "\n");
}

void UseSave(const fs::path& path)
{
    if (path == activeSave) return;
    activeSave = path;
    inCampaign = false;
    progress = {};
    if (!path.empty())
    {
        auto record = path;
        record += L".mongoose";
        Campaign::Record r;
        std::string version;
        std::ifstream in(record);
        if ((in >> version >> r.current >> r.furthest >> r.fixed >> r.follow) &&
            version == "MF1" && r.valid()) progress = r;
    }
    selectedBackground.store(progress.selected());
    Log("Gallery: profile=%d current=%d unlocked=%d", !path.empty(),progress.current,progress.furthest);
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
    if (selecting) { inCampaign=false; return; }
    const int chapter=Campaign::chapter(map);
    if (chapter<0) return;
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
    if (!inCampaign)
        AtomicText(saveDir/L"Mongoose.last",activeSave.stem().string()+"\n");
    inCampaign=true;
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

// Move both records out of the game's *.pro scan. A fresh directory per
// operation prevents a later profile with the same name replacing a backup.
bool ArchiveProfile(const std::string& name)
{
    if (saveDir.empty() || name.empty() || name.find_first_of("<>|:*?\"/\\") != name.npos)
        return false;
    const auto file = FindSave(name);
    if (file.empty() || file != activeSave || inCampaign) return false;
    auto companion = file;
    companion += L".mongoose";
    auto folder = saveDir / L"ProfileBackups";
    std::error_code ec;
    fs::create_directory(folder, ec);
    if (ec || fs::is_symlink(folder, ec) || ec) return false;
    folder /= std::to_wstring(GetTickCount64()) + L"-" + std::to_wstring(GetCurrentProcessId());
    if (!fs::create_directory(folder, ec)) return false;
    const auto saved = folder / file.filename();
    const auto extra = folder / companion.filename();
    const bool paired = fs::exists(companion, ec);
    if (ec || (paired && (!fs::is_regular_file(companion, ec) ||
                          !MoveFileW(companion.c_str(), extra.c_str())))) return false;
    if (!MoveFileW(file.c_str(), saved.c_str()))
    {
        if (paired && !MoveFileW(extra.c_str(), companion.c_str()))
            Log("Profile: companion remains in ProfileBackups");
        return false;
    }
    UseSave({});
    Log("Profile: archived selected profile, companion=%d", paired);
    return true;
}
