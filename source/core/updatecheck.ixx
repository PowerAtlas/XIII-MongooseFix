module;

#include <common.hxx>
#include <winhttp.h>
#include <shellapi.h>
#include <commctrl.h>
#include <regex>
#include <fstream>
#include <ctime>
#include <cctype>

#pragma comment(lib, "winhttp.lib")
#pragma comment(lib, "shell32.lib")

export module updatecheck;

import common;

static constexpr auto szTitle = L"XIIIMongooseFix";

// Same address rsc_UpdateUrl puts in the version resource.
static constexpr auto szUpdateUrl = L"https://github.com/PowerAtlas/XIII-MongooseFix/releases";
static constexpr auto szApiHost = L"api.github.com";
static constexpr auto szApiPath = L"/repos/PowerAtlas/XIII-MongooseFix/releases/latest";

// Answers live beside the asi, not in the ini.
static constexpr auto szCacheName = L"XIIIMongooseFix.update";
static constexpr auto nCacheTTLSeconds = 24 * 60 * 60;

// RT_MANIFEST id in Versioninfo.rc. 2 not 1: activated by this asi for itself, not by the host.
static constexpr auto nManifestResourceId = 2;

static constexpr auto szInstalledVersion = rsc_FileVersion;

static std::wstring Widen(const std::string& text)
{
    return std::wstring(text.begin(), text.end());
}

// Accept legacy V1 and V2.0 tags as well as full numeric versions.
static std::array<unsigned, 3> ParseVersion(const std::string& version)
{
    std::array<unsigned, 3> parts{};
    size_t i = version.find_first_of("vV") == 0 ? 1 : 0;
    for (auto& part : parts)
    {
        const auto start = i;
        while (i < version.size() && version[i] >= '0' && version[i] <= '9')
        {
            part = part * 10 + (version[i++] - '0');
            if (part > 65535) return {};
        }
        if (i == start) return {};
        if (i == version.size()) return parts;
        if (version[i++] != '.') return {};
    }
    return {};
}

static std::wstring FormatVersion(const std::string& version)
{
    const auto parts = ParseVersion(version);
    return L"v" + std::to_wstring(parts[0]) + L"." + std::to_wstring(parts[1])
        + L"." + std::to_wstring(parts[2]);
}

static int CompareVersion(const std::string& left, const std::string& right)
{
    const auto nLeft = ParseVersion(left);
    const auto nRight = ParseVersion(right);

    if (nLeft == nRight)
        return 0;

    return nLeft < nRight ? -1 : 1;
}

static std::filesystem::path GetCachePath()
{
    return GetThisModulePath<std::filesystem::path>() / szCacheName;
}

// Five lines: latest release, fetch time, release already prompted for, installed version (expires
// the cache on upgrade), release silenced. A pre-tick-box cache has no fifth line.
static bool LoadCache(std::string& latest, std::string& mentioned, bool& bFresh, std::string& silenced)
{
    std::ifstream file(GetCachePath());
    if (!file)
        return false;

    std::string when;
    std::string installed;

    if (!std::getline(file, latest) || !std::getline(file, when) || !std::getline(file, mentioned) || !std::getline(file, installed))
        return false;

    std::getline(file, silenced);

    std::string status;
    std::getline(file, status);
    auto nWhen = 0ll;
    try
    {
        nWhen = std::stoll(when);
    }
    catch (...)
    {
        nWhen = 0;
    }

    const auto nAge = static_cast<long long>(std::time(nullptr)) - nWhen;
    bFresh = nAge >= 0 && nAge < (status == "retry" ? 1800 : nCacheTTLSeconds) && installed == szInstalledVersion;

    return !latest.empty() || status == "retry";
}

static void SaveCache(const std::string& latest, const std::string& mentioned, const std::string& silenced, bool retry = false)
{
    const auto path = GetCachePath();
    auto temp = path;
    temp += L"." + std::to_wstring(GetCurrentProcessId()) + L".tmp";
    std::ofstream file(temp, std::ios::trunc);
    if (!file)
        return;

    file << latest << "\n";
    file << static_cast<long long>(std::time(nullptr)) << "\n";
    file << mentioned << "\n";
    file << szInstalledVersion << "\n";
    file << silenced << "\n";
    if (retry) file << "retry\n";
    file.close();
    if (!file || !MoveFileExW(temp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING))
        DeleteFileW(temp.c_str());
}

// Every failure ends the check silently; 5s on all four timeouts, so a firewalled machine does not
// stall. No releases yet answers 404, same path.
static bool QueryLatestVersion(std::string& latest)
{
    const auto userAgent = std::wstring(L"XIIIMongooseFix/") + Widen(szInstalledVersion);

    auto hSession = WinHttpOpen(userAgent.c_str(), WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!hSession)
        return false;

    WinHttpSetTimeouts(hSession, 5000, 5000, 5000, 5000);

    auto hConnect = WinHttpConnect(hSession, szApiHost, INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (!hConnect)
    {
        WinHttpCloseHandle(hSession);
        return false;
    }

    auto hRequest = WinHttpOpenRequest(hConnect, L"GET", szApiPath, nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
    if (!hRequest)
    {
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        return false;
    }

    // GitHub rejects a request with no user agent; the media type pins the reply shape.
    WinHttpAddRequestHeaders(hRequest, L"Accept: application/vnd.github+json", static_cast<DWORD>(-1), WINHTTP_ADDREQ_FLAG_ADD);

    std::string response;

    if (WinHttpSendRequest(hRequest, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) && WinHttpReceiveResponse(hRequest, nullptr))
    {
        DWORD nStatus = 0;
        DWORD nStatusSize = sizeof(nStatus);

        if (WinHttpQueryHeaders(hRequest, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &nStatus, &nStatusSize, WINHTTP_NO_HEADER_INDEX) && nStatus >= 200 && nStatus < 300)
        {
            DWORD nAvailable = 0;
            do
            {
                if (!WinHttpQueryDataAvailable(hRequest, &nAvailable) || nAvailable == 0)
                    break;

                std::string chunk(nAvailable, '\0');
                DWORD nRead = 0;
                if (!WinHttpReadData(hRequest, chunk.data(), nAvailable, &nRead))
                    break;

                response.append(chunk, 0, nRead);

                // tag_name is near the front; the release body can run long.
                if (response.size() > 256 * 1024)
                    break;
            } while (nAvailable > 0);
        }
    }

    WinHttpCloseHandle(hRequest);
    WinHttpCloseHandle(hConnect);
    WinHttpCloseHandle(hSession);

    if (response.empty())
        return false;

    // One field, so regex over a json dependency. Tags are v1.2.3; the v is not part of the
    // version. Custom delimiter: the pattern's own )" would close a plain R"( ).
    std::smatch match;
    const std::regex tag(R"rx("tag_name"\s*:\s*"\s*[vV]?([0-9][^"]*)")rx");

    if (!std::regex_search(response, match, tag) || match.size() < 2)
        return false;

    latest = match[1];
    return true;
}

// TaskDialogIndirect is the only prompt with a tick box, and only comctl32 v6 exports it (system32
// holds 5.82). Bound via an activation context on this asi's RT_MANIFEST, held across load and call.
class ComCtl6Scope
{
public:
    ComCtl6Scope()
    {
        HMODULE hSelf = nullptr;
        if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCWSTR>(&szTitle), &hSelf) || !hSelf)
            return;

        ACTCTXW context{};
        context.cbSize = sizeof(context);
        context.dwFlags = ACTCTX_FLAG_HMODULE_VALID | ACTCTX_FLAG_RESOURCE_NAME_VALID;
        context.hModule = hSelf;
        context.lpResourceName = MAKEINTRESOURCEW(nManifestResourceId);

        mContext = CreateActCtxW(&context);
        if (mContext == INVALID_HANDLE_VALUE)
            return;

        mActivated = ActivateActCtx(mContext, &mCookie) != FALSE;
    }

    ~ComCtl6Scope()
    {
        if (mActivated)
            DeactivateActCtx(0, mCookie);

        if (mContext != INVALID_HANDLE_VALUE)
            ReleaseActCtx(mContext);
    }

    bool IsActive() const { return mActivated; }

private:
    HANDLE mContext = INVALID_HANDLE_VALUE;
    ULONG_PTR mCookie = 0;
    bool mActivated = false;
};

// Yes opens the page, No closes, the tick box answers for this release under either. Fallback when
// the activation context or the export fails: MB_YESNOCANCEL, Cancel standing in for the tick box.
static bool AskAboutUpdate(const std::wstring& instruction, const std::wstring& content, const std::wstring& verification, bool& bSilence)
{
    bSilence = false;

    {
        ComCtl6Scope comctl6;
        if (comctl6.IsActive())
        {
            if (auto hComCtl = LoadLibraryW(L"comctl32.dll"))
            {
                using TaskDialogIndirect_t = HRESULT(WINAPI*)(const TASKDIALOGCONFIG*, int*, int*, BOOL*);
                auto pTaskDialogIndirect = reinterpret_cast<TaskDialogIndirect_t>(GetProcAddress(hComCtl, "TaskDialogIndirect"));

                auto nButton = 0;
                auto bChecked = FALSE;
                auto hr = E_FAIL;

                if (pTaskDialogIndirect)
                {
                    TASKDIALOGCONFIG config{};
                    config.cbSize = sizeof(config);
                    config.dwFlags = TDF_ALLOW_DIALOG_CANCELLATION | TDF_SIZE_TO_CONTENT;
                    config.dwCommonButtons = TDCBF_YES_BUTTON | TDCBF_NO_BUTTON;
                    config.pszWindowTitle = szTitle;
                    config.pszMainIcon = TD_INFORMATION_ICON;
                    config.pszMainInstruction = instruction.c_str();
                    config.pszContent = content.c_str();
                    config.pszVerificationText = verification.c_str();

                    hr = pTaskDialogIndirect(&config, &nButton, nullptr, &bChecked);
                }

                FreeLibrary(hComCtl);

                if (SUCCEEDED(hr))
                {
                    bSilence = bChecked != FALSE;
                    return nButton == IDYES;
                }
            }
        }
    }

    const auto text = instruction + L"\n\n" + content + L"\n\nCancel is the tick box: " + verification + L".";
    const auto nAnswer = MessageBoxW(nullptr, text.c_str(), szTitle, MB_YESNOCANCEL | MB_ICONINFORMATION | MB_TOPMOST | MB_SETFOREGROUND);

    bSilence = nAnswer == IDCANCEL;
    return nAnswer == IDYES;
}

static void ShowUpdateMessage(const std::string& installed, const std::string& latest, bool& bSilence)
{
    const auto instruction = std::wstring(L"A new version of XIIIMongooseFix is available.");

    const auto content = std::wstring(L"Installed: ") + FormatVersion(installed) + L"\n"
        + L"Latest: " + FormatVersion(latest) + L"\n\n"
        + L"Releases are published on GitHub at\n" + szUpdateUrl + L"\n\n"
        + L"Open the download page now?";

    const auto verification = std::wstring(L"Don't show again");

    if (!AskAboutUpdate(instruction, content, verification, bSilence))
        return;

    ShellExecuteW(nullptr, L"open", szUpdateUrl, nullptr, nullptr, SW_SHOWNORMAL);
}

// A stale cache is refreshed off the startup path. The next launch
// presents the result on the main thread, never over gameplay.
static DWORD WINAPI RefreshCache(void* module)
{
    try
    {
        std::string latest, mentioned, silenced, fetched;
        bool fresh = false;
        if (!LoadCache(latest, mentioned, fresh, silenced) || !fresh)
        {
            if (QueryLatestVersion(fetched))
            {
                if (CompareVersion(fetched, latest) != 0) mentioned.clear();
                SaveCache(fetched, mentioned, silenced);
            }
            else SaveCache(latest, mentioned, silenced, true);
        }
    }
    catch (...) {} // An optional update must never prevent play.
    FreeLibraryAndExitThread(static_cast<HMODULE>(module), 0);
}

static void CheckForUpdates()
{
    std::string latest, mentioned, silenced;
    bool fresh = false;
    if (!LoadCache(latest, mentioned, fresh, silenced) || !fresh)
    {
        HMODULE module = nullptr;
        if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
            reinterpret_cast<LPCWSTR>(&szTitle), &module))
        {
            if (HANDLE worker = CreateThread(nullptr, 0, RefreshCache, module, 0, nullptr))
                CloseHandle(worker);
            else FreeLibrary(module);
        }
        return;
    }

    // Installed ahead of the release is a local build; equal is up to date.
    if (CompareVersion(szInstalledVersion, latest) >= 0)
        return;

    // The tick box covers its own release and nothing later: V3 asks again after V2 was silenced.
    if (!silenced.empty() && CompareVersion(latest, silenced) <= 0)
        return;

    if (!mentioned.empty() && CompareVersion(mentioned, latest) == 0)
        return;

    // Recorded before the prompt, so a crash while it is open does not repeat it next launch.
    SaveCache(latest, latest, silenced);

    auto bSilence = false;
    ShowUpdateMessage(szInstalledVersion, latest, bSilence);

    if (bSilence)
        SaveCache(latest, latest, latest);
}

// Main thread, so the game waits for the answer. Only cached results can cause a prompt.
static constexpr auto nStartupPromptPriority = 10;

class UpdateCheck
{
public:
    UpdateCheck()
    {
        MongooseFix::onStartupPromptEvent().add([]()
        {
            CheckForUpdates();
        }, nStartupPromptPriority);
    }
} UpdateCheck;
