// v2.4 engine glue: observes the running level for the journey record and
// executes replays. Pure rules live in source/journey; this file only reads
// script state by name, calls script functions through ProcessEvent and
// steers the native save file. Everything here is unverified until the
// v2.4 in-game tests (see docs/v2.4-engine.md).

using JProcessEvent = void(__thiscall*)(void*, void*, void*, void*);
using JFindFunction = void*(__thiscall*)(void*, int32_t, int);
using JGameExec = int(__thiscall*)(void*, const char*, void*);
using JClientTravel = void(__thiscall*)(void*, void*, const char*, int, int);
using JFullName = const char*(__thiscall*)(void*, char*);

struct JObjects { void** data; int32_t num, max; };

static void JLog(const char* format, ...)
{
    char buffer[1024];
    va_list args;
    va_start(args, format);
    std::vsnprintf(buffer, sizeof buffer, format, args);
    va_end(args);
    LogInfo("{}", buffer);
}

static JProcessEvent jProcessEvent = nullptr;
static JFindFunction jFindFunction = nullptr;
static JGameExec jGameExec = nullptr;
static JFullName jFullName = nullptr;
static void** jGEngine = nullptr;
static void** jGLog = nullptr;
static JObjects* jObjects = nullptr;
static SafetyHookInline jTravelHook{};

static int32_t JName(const char* s)
{
    int32_t n = 0;
    if (pFNameCtor && s) pFNameCtor(&n, s, nFindName, false);
    return n;
}

static void* JParam(void* function, const char* name)
{
    const auto n = JName(name);
    if (!function || !n) return nullptr;
    for (auto f = Read<void*>(function, nOffsetStructChildren); f; f = Read<void*>(f, nOffsetFieldNext))
        if (Read<int32_t>(f, nOffsetFieldName) == n) return f;
    return nullptr;
}

struct JArg { const char* name; const void* value; size_t size; };

// Calls a script function by name with named parameters; the frame is
// sized generously, ProcessEvent copies only the function's own ParmsSize.
static bool JCall(void* object, const char* function, std::initializer_list<JArg> args = {},
    void* result = nullptr, size_t resultSize = 0)
{
    if (!object || !jProcessEvent || !jFindFunction) return false;
    auto f = jFindFunction(object, JName(function), 0);
    if (!f) return false;
    alignas(16) uint8_t frame[1024]{};
    for (auto& a : args) {
        auto p = JParam(f, a.name);
        if (!p) return false;
        const auto offset = Read<int32_t>(p, nOffsetPropertyOffset);
        if (offset < 0 || offset + a.size > sizeof frame) return false;
        std::memcpy(frame + offset, a.value, a.size);
    }
    jProcessEvent(object, f, frame, nullptr);
    if (result) {
        auto p = JParam(f, "ReturnValue");
        const auto offset = p ? Read<int32_t>(p, nOffsetPropertyOffset) : -1;
        if (offset >= 0 && offset + resultSize <= sizeof frame) std::memcpy(result, frame + offset, resultSize);
    }
    return true;
}

template<class T>
static T JGet(void* object, const char* name, T fallback = {})
{
    auto p = object ? Field(object, name) : nullptr;
    return p ? *reinterpret_cast<T*>(p) : fallback;
}

static bool JBool(void* object, const char* name)
{
    auto property = object ? FindProperty(object, name) : nullptr;
    if (!property) return false;
    const auto bits = Read<uint32_t>(static_cast<uint8_t*>(object) + Read<int32_t>(property, nOffsetPropertyOffset), 0);
    return (bits & Read<uint32_t>(property, nOffsetBoolBitMask)) != 0;
}

static std::string JClassName(void* cls)
{
    return cls && pGetName ? pGetName(cls) : "";
}

static bool JExec(const std::string& command)
{
    if (!jGameExec || !jGEngine || !*jGEngine || !jGLog || !*jGLog) return false;
    JLog("Journey: exec %s", command.c_str());
    return jGameExec(*jGEngine, command.c_str(), *jGLog) != 0;
}

static std::uint32_t JToday()
{
    SYSTEMTIME t{};
    GetLocalTime(&t);
    return t.wYear * 10000u + t.wMonth * 100u + t.wDay;
}

static std::string JLower(std::string s)
{
    for (auto& c : s) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    return s;
}

// ---------------------------------------------------------------- notifications
struct JNotice { int trophy = -1; int retro = 0; std::string text; };
static std::deque<JNotice> jNotices;

static void JQueue(const std::vector<int>& fresh, bool retro)
{
    if (fresh.empty()) return;
    if (retro) { jNotices.push_back({-1, static_cast<int>(fresh.size()), {}}); return; }
    for (auto i : fresh) jNotices.push_back({i, 0, {}});
}

// Applies a change to the active profile and awards what it proves.
static void JRecord(const std::function<void(ProfileStore::Progress&)>& change)
{
    std::vector<int> fresh;
    const auto before = Journey::OverallProgress(JourneyRecord()).percent();
    JourneyEdit([&](ProfileStore::Progress& p) {
        change(p);
        fresh = Journey::Award(p, JToday());
        // 100 %: the sealed message waits in the main menu (KA-50/51).
        if (Journey::OverallProgress(p).percent() == 100 && !p.flags.count("perfect")) {
            p.flags.insert("perfect");
            p.flags.insert("sealed");
        }
    });
    JQueue(fresh, false);
    if (before < 100 && Journey::OverallProgress(JourneyRecord()).percent() == 100)
        jNotices.push_back({-1, 0, "A sealed message from General Carrington awaits you in the main menu."});
}

// ---------------------------------------------------------------- level state
struct JWatched { int pick; void* actor; int index; float x, y, z; bool gone; };
struct JPawn { bool down = false; bool prisoner = false; };

static struct JState {
    std::filesystem::path save;
    int chapter = -1;
    std::string map;
    void* level = nullptr;
    Journey::Replays::Mode mode = Journey::Replays::Mode::Campaign;
    Journey::Run run;
    Journey::Replays::Run replayRun;
    bool replay = false;            // replay session, campaign save redirected
    bool directStart = false;       // the next level entry is our own direct start
    int wantDifficulty = -1;
    int plusChoice = -1;            // -1 none, 0 New Game, 1 New Game+
    bool pendingContinue = false;   // continue the campaign once the menu is up
    bool openSelection = false;     // open the chapter selection once the menu is up
    std::vector<JWatched> watched;
    ULONGLONG scanAt = 0;
    int scans = 0;
    void* alert = nullptr;
    int alertIndex = -1;
    std::unordered_map<void*, JPawn> pawns;
    void* pawn = nullptr;
    ULONGLONG pawnSince = 0;
    bool skillsGiven = false;
    bool playerDown = false;
    // Held level transition of a replay (KA-15).
    bool holding = false;
    std::string heldUrl;
    void* heldViewport = nullptr;
    int heldItems = 0, heldType = 0;
    bool passTravel = false;
} js;

// The campaign save is redirected while a replay runs (U98/U99).
static std::mutex jRedirectLock;
static std::wstring jRedirectFrom, jRedirectTo;
static std::atomic<bool> jReplayWritten{false};

static void JSetRedirect(bool on)
{
    std::lock_guard lock(jRedirectLock);
    if (on && !js.save.empty()) {
        jRedirectFrom = js.save.wstring();
        jRedirectTo = Journey::Replays::ReplaySave(js.save).wstring();
    } else {
        jRedirectFrom.clear();
        jRedirectTo.clear();
    }
}

// <save>[suffix] -> <save>.replay[suffix]; our own companions stay put.
static bool JMapPath(const std::wstring& in, std::wstring& out)
{
    std::lock_guard lock(jRedirectLock);
    if (jRedirectFrom.empty() || in.size() < jRedirectFrom.size()) return false;
    if (_wcsnicmp(in.c_str(), jRedirectFrom.c_str(), jRedirectFrom.size())) {
        // Relative paths as the game opens them ("..\Save\name.pro").
        wchar_t full[MAX_PATH * 2]{};
        if (!GetFullPathNameW(in.c_str(), MAX_PATH * 2, full, nullptr) ||
            _wcsnicmp(full, jRedirectFrom.c_str(), jRedirectFrom.size())) return false;
        std::wstring rest = full + jRedirectFrom.size();
        if (!_wcsnicmp(rest.c_str(), L".mongoose", 9) || !_wcsnicmp(rest.c_str(), L".replay", 7)) return false;
        out = jRedirectTo + rest;
        return true;
    }
    std::wstring rest = in.substr(jRedirectFrom.size());
    if (!_wcsnicmp(rest.c_str(), L".mongoose", 9) || !_wcsnicmp(rest.c_str(), L".replay", 7)) return false;
    out = jRedirectTo + rest;
    return true;
}

static std::wstring JWide(const char* s)
{
    if (!s) return {};
    const int n = MultiByteToWideChar(CP_ACP, 0, s, -1, nullptr, 0);
    std::wstring w(n > 0 ? n - 1 : 0, L'\0');
    if (n > 1) MultiByteToWideChar(CP_ACP, 0, s, -1, w.data(), n);
    return w;
}

static std::string JNarrow(const std::wstring& w)
{
    const int n = WideCharToMultiByte(CP_ACP, 0, w.c_str(), -1, nullptr, 0, nullptr, nullptr);
    std::string s(n > 0 ? n - 1 : 0, '\0');
    if (n > 1) WideCharToMultiByte(CP_ACP, 0, w.c_str(), -1, s.data(), n, nullptr, nullptr);
    return s;
}

static SafetyHookInline jCreateW{}, jCreateA{}, jDeleteW{}, jDeleteA{}, jMoveExW{}, jMoveExA{}, jAttrW{}, jAttrA{};

static HANDLE WINAPI JCreateFileW(LPCWSTR name, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES sa, DWORD disp, DWORD flags, HANDLE tmpl)
{
    std::wstring to;
    if (name && JMapPath(name, to)) {
        if (access & (GENERIC_WRITE | FILE_WRITE_DATA)) jReplayWritten = true;
        return jCreateW.stdcall<HANDLE>(to.c_str(), access, share, sa, disp, flags, tmpl);
    }
    return jCreateW.stdcall<HANDLE>(name, access, share, sa, disp, flags, tmpl);
}

static HANDLE WINAPI JCreateFileA(LPCSTR name, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES sa, DWORD disp, DWORD flags, HANDLE tmpl)
{
    std::wstring to;
    if (name && JMapPath(JWide(name), to)) {
        if (access & (GENERIC_WRITE | FILE_WRITE_DATA)) jReplayWritten = true;
        return jCreateA.stdcall<HANDLE>(JNarrow(to).c_str(), access, share, sa, disp, flags, tmpl);
    }
    return jCreateA.stdcall<HANDLE>(name, access, share, sa, disp, flags, tmpl);
}

static BOOL WINAPI JDeleteFileW(LPCWSTR name)
{
    std::wstring to;
    return jDeleteW.stdcall<BOOL>(name && JMapPath(name, to) ? to.c_str() : name);
}

static BOOL WINAPI JDeleteFileA(LPCSTR name)
{
    std::wstring to;
    if (name && JMapPath(JWide(name), to)) return jDeleteA.stdcall<BOOL>(JNarrow(to).c_str());
    return jDeleteA.stdcall<BOOL>(name);
}

static BOOL WINAPI JMoveFileExW(LPCWSTR from, LPCWSTR to, DWORD flags)
{
    std::wstring a, b;
    const bool ma = from && JMapPath(from, a), mb = to && JMapPath(to, b);
    if (mb) jReplayWritten = true;
    return jMoveExW.stdcall<BOOL>(ma ? a.c_str() : from, mb ? b.c_str() : to, flags);
}

static BOOL WINAPI JMoveFileExA(LPCSTR from, LPCSTR to, DWORD flags)
{
    std::wstring a, b;
    const bool ma = from && JMapPath(JWide(from), a), mb = to && JMapPath(JWide(to), b);
    if (mb) jReplayWritten = true;
    const auto na = JNarrow(a), nb = JNarrow(b);
    return jMoveExA.stdcall<BOOL>(ma ? na.c_str() : from, mb ? nb.c_str() : to, flags);
}

static DWORD WINAPI JGetAttributesW(LPCWSTR name)
{
    std::wstring to;
    return jAttrW.stdcall<DWORD>(name && JMapPath(name, to) ? to.c_str() : name);
}

static DWORD WINAPI JGetAttributesA(LPCSTR name)
{
    std::wstring to;
    if (name && JMapPath(JWide(name), to)) return jAttrA.stdcall<DWORD>(JNarrow(to).c_str());
    return jAttrA.stdcall<DWORD>(name);
}

static void JHookFiles()
{
    auto base = GetModuleHandleW(L"kernelbase.dll");
    auto k32 = GetModuleHandleW(L"kernel32.dll");
    auto find = [&](const char* name) -> void* {
        void* f = base ? reinterpret_cast<void*>(GetProcAddress(base, name)) : nullptr;
        return f ? f : (k32 ? reinterpret_cast<void*>(GetProcAddress(k32, name)) : nullptr);
    };
    if (auto f = find("CreateFileW")) jCreateW = safetyhook::create_inline(f, JCreateFileW);
    if (auto f = find("CreateFileA")) jCreateA = safetyhook::create_inline(f, JCreateFileA);
    if (auto f = find("DeleteFileW")) jDeleteW = safetyhook::create_inline(f, JDeleteFileW);
    if (auto f = find("DeleteFileA")) jDeleteA = safetyhook::create_inline(f, JDeleteFileA);
    if (auto f = find("MoveFileExW")) jMoveExW = safetyhook::create_inline(f, JMoveFileExW);
    if (auto f = find("MoveFileExA")) jMoveExA = safetyhook::create_inline(f, JMoveFileExA);
    if (auto f = find("GetFileAttributesW")) jAttrW = safetyhook::create_inline(f, JGetAttributesW);
    if (auto f = find("GetFileAttributesA")) jAttrA = safetyhook::create_inline(f, JGetAttributesA);
    JLog("Journey: save redirect hooks %d%d%d%d%d%d%d%d", !!jCreateW, !!jCreateA, !!jDeleteW, !!jDeleteA,
        !!jMoveExW, !!jMoveExA, !!jAttrW, !!jAttrA);
}

// ---------------------------------------------------------------- scanning
static void* JObject(int index)
{
    return jObjects && index >= 0 && index < jObjects->num ? jObjects->data[index] : nullptr;
}

// Pick actors and the alarm generator of the loaded level (KA-14, KA-41).
static void JScan()
{
    if (!jObjects || !jFullName || js.chapter < 0) return;
    const auto prefix = " " + JLower(js.map) + ".";
    std::vector<JWatched> next;
    void* alert = nullptr;
    int alertIndex = -1;
    char buffer[512];
    for (int i = 0; i < jObjects->num; ++i) {
        auto o = jObjects->data[i];
        if (!o) continue;
        const auto cls = MongooseObjectClassName(o);
        const bool pick = std::strstr(cls, "DocumentPick") || std::strstr(cls, "SkillPick");
        const bool alarm = !std::strcmp(cls, "GenAlerte");
        if (!pick && !alarm) continue;
        auto full = jFullName(o, buffer);
        if (!full) continue;
        const auto name = JLower(full);
        const auto at = name.find(prefix);
        if (at == name.npos) continue;
        if (alarm) { alert = o; alertIndex = i; continue; }
        const auto actor = name.substr(at + prefix.size());
        for (int k = 0; k < Journey::pickCount; ++k) {
            if (Journey::picks[k].chapter != js.chapter || JLower(Journey::picks[k].actor) != actor) continue;
            auto loc = JGet<std::array<float, 3>>(o, "Location");
            next.push_back({k, o, i, loc[0], loc[1], loc[2], false});
        }
    }
    js.watched = std::move(next);
    js.alert = alert;
    js.alertIndex = alertIndex;
    JLog("Journey: %s watches %zu picks, alarm %d", js.map.c_str(), js.watched.size(), alert != nullptr);
}

static bool JHasSkill(void* pawn, const char* cls)
{
    int guard = 0;
    for (auto inv = JGet<void*>(pawn, "Inventory"); inv && guard < 256; inv = JGet<void*>(inv, "Inventory"), ++guard)
        if (!std::strcmp(MongooseObjectClassName(inv), cls)) return true;
    return false;
}

// Profile skills in New Game+ and replays, through the level's own
// MapInfo.GiveSomething so no weapon comes with them (KA-02/05/17).
static void JGiveSkills(void* game, void* pawn)
{
    const auto skills = Journey::Replays::ProfileSkills(JourneyRecord(), js.mode);
    auto mapInfo = JGet<void*>(game, "MapInfo");
    if (!skills || !mapInfo) return;
    for (int s = 0; s < Journey::SkillCount; ++s) {
        if (!(skills >> s & 1) || JHasSkill(pawn, Journey::skillClass[s])) continue;
        auto cls = pStaticFindObject ? pStaticFindObject(nullptr, pAnyPackage, Journey::skillClass[s], 0) : nullptr;
        void* given = nullptr;
        if (cls && JCall(mapInfo, "GiveSomething", {{"ItemClass", &cls, 4}, {"P", &pawn, 4}}, &given, 4))
            JLog("Journey: granted %s", Journey::skillClass[s]);
        else
            JLog("Journey: cannot grant %s", Journey::skillClass[s]);
    }
}

// ---------------------------------------------------------------- level entry
static void JEnterLevel(const CampaignStep& step, const std::string& map)
{
    js.map = map;
    js.chapter = step.entered;
    js.watched.clear();
    js.pawns.clear();
    js.alert = nullptr;
    js.scans = 0;
    js.scanAt = 0;
    js.pawn = nullptr;
    js.skillsGiven = false;
    js.playerDown = false;
    js.holding = false;
    if (js.chapter < 0) {
        // The menu ends a replay session: Continue belongs to the campaign (decision 0003).
        if (map == "mapmenu" && js.replay) {
            js.replay = false;
            JSetRedirect(false);
        }
        return;
    }
    const bool fullStart = js.directStart || step.fresh || step.left == js.chapter - 1 ||
        (js.replay && js.replayRun.chapter == js.chapter - 1);
    js.mode = js.replay ? Journey::Replays::Mode::Replay :
        JourneyRecord().plus ? Journey::Replays::Mode::Plus : Journey::Replays::Mode::Campaign;
    if (step.fresh && !js.replay) {
        const bool plus = js.plusChoice == 1;
        JRecord([&](ProfileStore::Progress& p) { p.plus = plus; });
        js.mode = plus ? Journey::Replays::Mode::Plus : Journey::Replays::Mode::Campaign;
        js.plusChoice = -1;
    }
    js.run = {};
    js.run.chapter = js.chapter;
    js.run.replay = js.replay;
    const auto dirty = "dirty." + map;
    const bool cheats = MongooseFixSettings.GetInt(PREF_ALLOWCHEATS) != 0;
    // A run without Allow Cheats needs a full level start (KA-29/31).
    JRecord([&](ProfileStore::Progress& p) {
        if (fullStart) p.flags.erase(dirty);
        if (cheats) p.flags.insert(dirty);
        if (js.replay) Journey::Replays::Advance(p, js.chapter);
    });
    js.run.clean = !JourneyRecord().flags.count(dirty);
    if (js.replay && (js.directStart || js.replayRun.chapter != js.chapter)) {
        js.replayRun.chapter = js.chapter;
        js.replayRun.difficulty = JourneyRecord().replay.difficulty;
        js.replayRun.foundBefore = JourneyRecord().found;
        js.replayRun.skillsBefore = JourneyRecord().skills;
    }
    js.directStart = false;
    JLog("Journey: enter %s chapter=%d mode=%d full=%d clean=%d", map.c_str(), js.chapter,
        static_cast<int>(js.mode), fullStart, js.run.clean);
}

// Called for every map change TrackCampaign sees.
static void JourneyStep(const CampaignStep& step, const std::string& map)
{
    if (JourneySave() != js.save) {
        js.save = JourneySave();
        if (js.replay) JSetRedirect(true);
    }
    // Completion of a regular campaign step is recorded on travel (JTravel);
    // the credits close the campaign (KA-20).
    if (step.credits) JRecord([](ProfileStore::Progress&) {});
    JEnterLevel(step, map);
}

static bool JourneyReplayActive() { return js.replay; }

// The profile was (re)selected: take over what an older record proves (KA-06/39).
static void JProfileChanged()
{
    if (JourneySave() != js.save) {
        js.save = JourneySave();
        if (js.replay) JSetRedirect(true);
    }
    if (JourneySave().empty() || JourneyRecord().flags.count("retro")) return;
    std::vector<int> fresh;
    JourneyEdit([&](ProfileStore::Progress& p) {
        fresh = Journey::Award(p, 0);
        p.flags.insert("retro");
    });
    if (MongooseFixSettings.GetInt(PREF_TROPHYPOPUPS)) JQueue(fresh, true);
}

// ---------------------------------------------------------------- level end
static int JTarget(const char* url)
{
    if (!url) return -2;
    std::string s = JLower(url);
    s = s.substr(0, s.find_first_of("?#"));
    if (auto slash = s.find_last_of("/\\"); slash != s.npos) s = s.substr(slash + 1);
    if (s.size() > 4 && s.compare(s.size() - 4, 4, ".unr") == 0) s.resize(s.size() - 4);
    if (s == "mapcredits") return Campaign::count;
    return Campaign::chapter(s.c_str());
}

static int JDifficulty(void* game)
{
    return game ? std::clamp<int>(JGet<uint8_t>(game, "Difficulty"), 0, Journey::difficultyCount - 1) : 0;
}

static void* jGame = nullptr;
static int jHealth = 0;

static void JFinishLevel()
{
    js.run.difficulty = JDifficulty(jGame);
    const auto run = js.run;
    const auto health = jHealth;
    JRecord([&](ProfileStore::Progress& p) { Journey::CompleteLevel(p, run, health); });
    JLog("Journey: finished %s difficulty=%d clean=%d replay=%d", js.map.c_str(), run.difficulty, run.clean, run.replay);
}

static void JOpenComplete();

static void __fastcall JClientTravelHook(void* engine, void*, void* viewport, const char* url, int items, int type)
{
    const int target = JTarget(url);
    if (!js.passTravel && js.chapter >= 0 && (target == js.chapter + 1 ||
        (target == Campaign::count && js.chapter == Campaign::count - 1))) {
        JFinishLevel();
        // A replay pauses on its completion page instead (KA-15).
        if (js.replay) {
            js.holding = true;
            js.heldUrl = url ? url : "";
            js.heldViewport = viewport;
            js.heldItems = items;
            js.heldType = type;
            JOpenComplete();
            return;
        }
    }
    js.passTravel = false;
    jTravelHook.thiscall<void>(engine, viewport, url, items, type);
}

static void JReleaseTravel()
{
    if (!js.holding || !jGEngine || !*jGEngine) return;
    js.holding = false;
    js.passTravel = true;
    jTravelHook.thiscall<void>(*jGEngine, js.heldViewport, js.heldUrl.c_str(), js.heldItems, js.heldType);
}

// ---------------------------------------------------------------- replay control
static void* jRoot = nullptr;

static void JCloseMenus()
{
    if (jRoot && !JCall(jRoot, "CloseAll", {{"bCancel", "\0\0\0\0", 4}})) JCall(jRoot, "CloseAll");
}

// Fresh replay of a reached section with its own save and difficulty (U98-U100).
static bool JStartReplay(int chapter, int difficulty)
{
    const auto& p = JourneyRecord();
    if (!Journey::Replays::CanStart(p, chapter) || js.save.empty()) return false;
    const auto replaySave = Journey::Replays::ReplaySave(js.save);
    // The replay file starts as a copy so the profile settings match.
    js.replay = false;
    JSetRedirect(false);
    if (!CopyFileW(js.save.c_str(), replaySave.c_str(), FALSE)) {
        JLog("Journey: cannot prepare %s (%lu)", replaySave.string().c_str(), GetLastError());
        return false;
    }
    JRecord([&](ProfileStore::Progress& r) { Journey::Replays::Begin(r, chapter, difficulty); });
    js.replay = true;
    js.directStart = true;
    js.wantDifficulty = difficulty;
    js.replayRun = {};
    js.replayRun.chapter = -1;
    JSetRedirect(true);
    JCloseMenus();
    if (!JExec("open " + Journey::Replays::TravelUrl(chapter, difficulty))) {
        js.replay = false;
        js.directStart = false;
        JSetRedirect(false);
        return false;
    }
    return true;
}

// The saved replay checkpoint, through the game's own Continue path (KA-19).
static bool JContinueReplay()
{
    const auto& p = JourneyRecord();
    if (!Journey::Replays::CanContinue(p) || !jRoot) return false;
    js.replay = true;
    js.wantDifficulty = p.replay.difficulty;
    js.replayRun = {};
    JSetRedirect(true);
    uint32_t ok = 0;
    uint32_t force = 0;
    if (!JCall(jRoot, "LoadAtCheckpoint", {{"ForceLoadAtMapStart", &force, 4}}, &ok, 4) || !ok) {
        js.replay = false;
        JSetRedirect(false);
        JLog("Journey: replay checkpoint could not be loaded");
        return false;
    }
    JCloseMenus();
    return true;
}

static void JBackToMenu(bool selection, bool campaign)
{
    js.holding = false;
    js.openSelection = selection;
    js.pendingContinue = campaign;
    JCloseMenus();
    JExec("open MapMenu");
}

// ---------------------------------------------------------------- per frame
static void JTick(void* canvas, void* root)
{
    jRoot = root;
    if (jReplayWritten.exchange(false) && js.replay) {
        const bool clean = js.run.clean;
        const int chapter = js.chapter;
        JourneyEdit([&](ProfileStore::Progress& p) { Journey::Replays::Saved(p, chapter, clean); });
    }
    static ULONGLONG next = 0;
    const auto now = GetTickCount64();
    if (now < next) return;
    next = now + 100;

    auto viewport = Read<void*>(canvas, nOffsetViewport);
    auto controller = JGet<void*>(viewport, "Actor");
    auto level = JGet<void*>(controller, "Level");
    auto game = JGet<void*>(level, "Game");
    auto pawn = JGet<void*>(controller, "Pawn");
    jGame = game;
    if (js.chapter < 0 || !level || !game) return;

    // A checkpoint load or death reloads the level under the same map.
    if (level != js.level) {
        js.level = level;
        js.watched.clear();
        js.pawns.clear();
        js.scans = 0;
        js.scanAt = 0;
        js.run.koStreak = 0;
        js.skillsGiven = false;
    }
    if (js.wantDifficulty >= 0 && js.replay) {
        if (auto f = Field(game, "Difficulty")) *reinterpret_cast<uint8_t*>(f) = static_cast<uint8_t>(js.wantDifficulty);
    }
    if (js.watched.empty() && js.scans < 10 && now >= js.scanAt) {
        ++js.scans;
        js.scanAt = now + 2000;
        JScan();
    }

    // The campaign's difficulty preselects the replay difficulty (KA-21).
    if (!js.replay) {
        const auto want = static_cast<std::uint64_t>(JDifficulty(game) + 1);
        if (JourneyRecord().count("campaign.difficulty") != want)
            JourneyEdit([&](ProfileStore::Progress& p) { p.counters["campaign.difficulty"] = want; });
    }

    // Allow Cheats, effective at any moment, spoils the run (KA-29/31).
    if (MongooseFixSettings.GetInt(PREF_ALLOWCHEATS) && js.run.clean) {
        Journey::Cheats(js.run, true);
        const auto dirty = "dirty." + js.map;
        JourneyEdit([&](ProfileStore::Progress& p) { p.flags.insert(dirty); });
    }

    // Player.
    if (pawn != js.pawn) {
        js.pawn = pawn;
        js.pawnSince = now;
        js.skillsGiven = false;
        js.playerDown = false;
    }
    if (pawn) {
        const int health = JGet<int32_t>(pawn, "Health");
        jHealth = health;
        Journey::Health(js.run, health);
        const bool down = JBool(pawn, "bIsDead") || health <= 0;
        if (down && !js.playerDown) {
            const auto damage = JClassName(JGet<void*>(pawn, "HitDamageType"));
            JRecord([&](ProfileStore::Progress& p) { Journey::PlayerDied(p, js.run, damage); });
        }
        js.playerDown = down;
        if (!js.skillsGiven && now - js.pawnSince > 1500 && !down) {
            js.skillsGiven = true;
            JGiveSkills(game, pawn);
            // A skill in the inventory of a classic campaign proves the skill (KA-06/14).
            if (js.mode == Journey::Replays::Mode::Campaign) {
                std::uint8_t owned = 0;
                for (int s = 0; s < Journey::SkillCount; ++s)
                    if (JHasSkill(pawn, Journey::skillClass[s])) owned |= static_cast<std::uint8_t>(1u << s);
                if (owned & ~JourneyRecord().skills)
                    JRecord([&](ProfileStore::Progress& p) {
                        for (int s = 0; s < Journey::SkillCount; ++s) if (owned >> s & 1) Journey::OwnSkill(p, s);
                    });
            }
        }
    }

    // Picks: a pick that disappears next to the living player was taken (KA-04/14).
    if (pawn && !js.playerDown) {
        const auto me = JGet<std::array<float, 3>>(pawn, "Location");
        for (auto& w : js.watched) {
            if (w.gone) continue;
            const bool alive = JObject(w.index) == w.actor;
            const bool hidden = alive && (JBool(w.actor, "bDeleteMe") || JBool(w.actor, "bHidden"));
            if (alive && !hidden) {
                auto loc = JGet<std::array<float, 3>>(w.actor, "Location");
                w.x = loc[0]; w.y = loc[1]; w.z = loc[2];
                continue;
            }
            w.gone = true;
            const float dx = me[0] - w.x, dy = me[1] - w.y, dz = me[2] - w.z;
            if (dx * dx + dy * dy + dz * dz > 400.0f * 400.0f) continue;
            const int pick = w.pick;
            if (!JourneyRecord().hasPick(pick)) {
                JRecord([&](ProfileStore::Progress& p) { Journey::FoundPick(p, pick); });
                JLog("Journey: found %s %s", js.map.c_str(), Journey::picks[pick].actor);
            }
        }
    }

    // Alarm.
    if (js.alert && JObject(js.alertIndex) == js.alert &&
        (JGet<int32_t>(js.alert, "nbalerte") > 0 || JBool(js.alert, "bAllAlarmsActivated")))
        Journey::Alarm(js.run);

    // Other pawns: takedowns by the player, hostages (KA-41).
    if (!pawn) return;
    const auto weapon = MongooseObjectClassName(JGet<void*>(pawn, "Weapon"));
    int guard = 0;
    for (auto other = JGet<void*>(level, "PawnList"); other && guard < 512; other = JGet<void*>(other, "nextPawn"), ++guard) {
        if (other == pawn) continue;
        auto& state = js.pawns[other];
        const bool down = JBool(other, "bIsDead") || JGet<int32_t>(other, "Health") <= 0;
        const bool prisoner = JBool(other, "bPrisonner");
        if (down && !state.down && JGet<void*>(other, "PawnKiller") == pawn) {
            Journey::Hit hit{weapon, JClassName(JGet<void*>(other, "HitDamageType")), JBool(other, "bBoss")};
            JRecord([&](ProfileStore::Progress& p) { Journey::Defeated(p, js.run, hit); });
        }
        if (prisoner && !state.prisoner)
            JRecord([](ProfileStore::Progress& p) { Journey::Bump(p, "hostage"); });
        state.down = down;
        state.prisoner = prisoner;
    }
}

static void JInitEngine()
{
    auto core = GetModuleHandleW(L"Core.dll");
    auto engine = GetModuleHandleW(L"Engine.dll");
    jProcessEvent = reinterpret_cast<JProcessEvent>(GetProcAddress(core, "?ProcessEvent@UObject@@UAEXPAVUFunction@@PAX1@Z"));
    jFindFunction = reinterpret_cast<JFindFunction>(GetProcAddress(core, "?FindFunction@UObject@@QAEPAVUFunction@@VFName@@H@Z"));
    jFullName = reinterpret_cast<JFullName>(GetProcAddress(core, "?GetFullName@UObject@@QBEPBDPAD@Z"));
    jObjects = reinterpret_cast<JObjects*>(GetProcAddress(core, "?GObjObjects@UObject@@0V?$TArray@PAVUObject@@@@A"));
    jGLog = reinterpret_cast<void**>(GetProcAddress(core, "?GLog@@3PAVFOutputDevice@@A"));
    jGEngine = reinterpret_cast<void**>(GetProcAddress(engine, "?GEngine@@3PAVUEngine@@A"));
    jGameExec = reinterpret_cast<JGameExec>(GetProcAddress(engine, "?Exec@UGameEngine@@UAEHPBDAAVFOutputDevice@@@Z"));
    if (auto travel = GetProcAddress(engine, "?SetClientTravel@UGameEngine@@UAEXPAVUPlayer@@PBDHW4ETravelType@@@Z"))
        jTravelHook = safetyhook::create_inline(travel, JClientTravelHook);
    JHookFiles();
    JLog("Journey: engine pe=%d ff=%d exec=%d travel=%d objects=%d", !!jProcessEvent, !!jFindFunction,
        !!jGameExec, !!jTravelHook, !!jObjects);
}
