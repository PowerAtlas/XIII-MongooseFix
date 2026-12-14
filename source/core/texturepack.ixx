module;

#include <common.hxx>
#include <filesystem>
#include <mutex>

#include "texturepack_ini.h"
#include <d3d8to9/hd_textures.hpp>

export module texturepack;

import common;
import settings;
import logging;

// Generated packages take priority over upscaled packages, then stock.
// A live DDS pack shares the AI packages and switches overlays at bind time. By the time the asi is loaded (WinDrv.dll pulls in dinput8) the
// engine has read XIII.ini and already opened the packages its startup needs, so the choice is written
// into the ini and is the next launch's, like the DirectX version.
//
// The path list is brought in step with the setting three times, because the engine rewrites XIII.ini from
// the copy it read at startup whenever a game option changes:
//   - at startup and whenever the fix's ini changes, so the menu toggle lands at once
//   - when the game quits (exitfix kills the process, so this is called from there, not from detach)
// Default.ini gets the line too: the engine rebuilds XIII.ini from it when XIII.ini is missing.
//
// With the folder absent the setting does nothing and the line is removed, so a stale entry never
// points the engine at a folder that is gone.

static std::mutex mSync;
static int nLastLogged = -1;

static std::filesystem::path SystemDir()
{
    wchar_t szExe[MAX_PATH]{};
    const auto nLength = GetModuleFileNameW(nullptr, szExe, MAX_PATH);

    // XIII.exe lives in <game>\system.
    return nLength > 0 && nLength < MAX_PATH ? std::filesystem::path(szExe).parent_path() : std::filesystem::path();
}

export bool IsTexturePackInstalled()
{
    const auto system = SystemDir();
    std::error_code ec;
    return !system.empty() && std::filesystem::is_directory(system.parent_path() / L"TexturesAI", ec);
}

static bool LiveInstalled()
{
    std::error_code ec;
    return IsTexturePackInstalled() && MongooseFixSettings.GetInt(PREF_DIRECTXVERSION) == 1 &&
        std::filesystem::is_regular_file(SystemDir().parent_path() / L"TexturesGenerated" / L"HD" / L"live.txt", ec);
}

static bool bLiveAtStartup = false;

export bool CanSwitchOverlays()
{
    return bLiveAtStartup && LiveInstalled();
}

export void SyncTexturePack()
{
    std::lock_guard lock(mSync);

    const auto system = SystemDir();
    if (system.empty())
        return;

    const int choice = MongooseFixSettings.GetInt(PREF_TEXTUREPACK);
    SelectBackground(MongooseFixSettings.GetInt(PREF_BACKGROUND));
    std::error_code dirError;
    const bool upscale = choice != 0 && IsTexturePackInstalled();
    const bool live = LiveInstalled();
    SetGeneratedEnabled(choice == 2);
    const bool generated = choice == 2 && !live &&
        std::filesystem::is_directory(system.parent_path() / L"TexturesGenerated", dirError);
    auto bChanged = false;

    for (const auto* szIni : { L"XIII.ini", L"Default.ini" })
    {
        const auto path = system / szIni;
        std::error_code ec;

        if (!std::filesystem::exists(path, ec))
            continue;

        const auto nResult = texturepack::SetPathsLine(path, upscale, generated);

        if (nResult < 0)
            LogWarn("Texture Pack: {} could not be updated", path.filename().string());

        bChanged |= nResult > 0;
    }

    // One line per state, not one per sync.
    const int nState = choice * 4 + 2 * generated + upscale;
    if (std::exchange(nLastLogged, nState) != nState || bChanged)
    {
        if (live)
            LogInfo("Generated overlay: {}", choice == 2 ? "on" : "off");
        if (choice == 2 && !generated && !live)
            LogWarn("Texture Pack: missing TexturesGenerated, falling back");
        LogInfo("Texture Pack: {}{}TexturesPC{}", generated ? "TexturesGenerated > " : "",
            upscale ? "TexturesAI > " : "", bChanged ? ", from the next launch" : "");
    }
}

// The second half of the pack: <game>\TexturesAI\HD\<hash>.dds, drawn in place of the game's texture
// with that content (d3d8to9/hd_textures.hpp). For what has to keep its size: HUD icons, fonts,
// sprites, decals. DirectX 9 only (the replacement lives in d3d8to9); read once at startup like the
// rest of the pack. MONGOOSE_HD_LOG=1 in the environment logs every hashed upload.
static void LogHD(const char* szMessage)
{
    LogInfo("{}", szMessage);
}

static void InitHDTextures()
{
    const auto system = SystemDir();
    const auto bOn = !system.empty() && MongooseFixSettings.GetInt(PREF_TEXTUREPACK) != 0 && IsTexturePackInstalled();
    const auto folder = system.parent_path() / L"TexturesAI" / L"HD";
    std::error_code ec;
    const auto bFolder = bOn && std::filesystem::is_directory(folder, ec);

    char szLog[8]{};
    const auto bLog = GetEnvironmentVariableA("MONGOOSE_HD_LOG", szLog, sizeof(szLog)) > 0 && szLog[0] == '1';

    HDTexturesConfigure(bFolder ? folder.wstring() : std::wstring(), bLog, LogHD, MongooseFixSettings.GetInt(PREF_TEXTUREMAX));
    if (!system.empty() && MongooseFixSettings.GetInt(PREF_DIRECTXVERSION) == 1)
        ConfigureGallery(system.wstring());

    bLiveAtStartup = bOn && LiveInstalled();
    if (bLiveAtStartup || (!system.empty() && MongooseFixSettings.GetInt(PREF_TEXTUREPACK) == 2))
    {
        const auto generated = system.parent_path() / L"TexturesGenerated" / L"HD";
        const auto count = IndexGenerated(generated.wstring());
        LogInfo("Generated: {} DDS textures, loaded on first draw (DirectX 9)", count);
    }

    if (bFolder)
        LogInfo("HD Textures: {} replacements in TexturesAI\\HD (DirectX 9 only)", HDTexturesIndexed());
}

class TexturePack
{
public:
    TexturePack()
    {
        MongooseFix::onInitEvent() += []() { ApplyAndWatch([]() {
            SyncTexturePack();
            BenchmarkSettings(MongooseFixSettings.GetInt(PREF_VSYNC) || MongooseFixSettings.GetInt(PREF_MAXFRAMERATE),
                !MongooseFixSettings.GetInt(PREF_MSAA) && !MongooseFixSettings.GetInt(PREF_SHADER) &&
                !MongooseFixSettings.GetInt(PREF_CRTGAMMA) && MongooseFixSettings.GetInt(PREF_TEXTUREMAX) != 4096);
        }); InitHDTextures(); };
        MongooseFix::onShutdownEvent() += []() { SyncTexturePack(); };
    }
} TexturePack;
