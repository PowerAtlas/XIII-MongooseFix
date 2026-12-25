module;

#include <common.hxx>
#include <FileWatch.hpp>
#include <variant>
#include <mutex>
#include <chrono>
#include <graphics/profiles.h>

export module settings;

import common;

export enum Pref
{
    PREF_DISPLAYMODE,
    PREF_RESOLUTIONX,
    PREF_RESOLUTIONY,
    PREF_VSYNC,
    PREF_MAXFRAMERATE,
    PREF_DIRECTXVERSION,
    PREF_ANISOTROPICFILTERING,
    PREF_MSAA,
    PREF_CRTGAMMA,
    PREF_SHADER,
    PREF_TEMPERATURE,
    PREF_CONTRAST,
    PREF_TONECURVE,
    PREF_GLOWSTRENGTH,
    PREF_GLOWTHRESHOLD,
    PREF_TEXTUREMAX,
    PREF_TEXTUREPACK,
    PREF_MODELS,
    PREF_BACKGROUND,
    PREF_CUTSCENES,
    PREF_HUDSCALING,
    PREF_HUDSIZE,
    PREF_INTERNALRESX,
    PREF_INTERNALRESY,
    PREF_SCALINGFILTER,
    PREF_MOUSESENSITIVITY,
    PREF_MOUSESMOOTHING,
    PREF_PADSENSITIVITY,
    PREF_VIBRATION,
    PREF_PADLAYOUT,
    PREF_FIELDOFVIEW,
    PREF_SKIPINTROMOVIES,
    PREF_ALLOWCHEATS,
    PREF_TROPHYPOPUPS,
    PREF_TROPHYSOUND,

    COUNT,
};

// Script FOV base. Weapon zoom levels and the viewmodel offset are authored against it, so the FOV
// module scales from it.
export inline constexpr auto fStockFieldOfView = 85.0f;

export class CSettings
{
private:
    using PrefValue = std::variant<int32_t, float>;
    static inline std::mutex prefsMutex;
    static inline std::array<PrefValue, static_cast<size_t>(Pref::COUNT)> mPrefs;

public:
    static inline void ReadIniSettings()
    {
        // Parse on the watcher thread without holding up per-frame readers.
        decltype(mPrefs) next{};
        CIniReader iniReader("");

        // A failed open yields all defaults. The menu replaces the ini by rename and the watcher
        // fires around it, so a read landing in that window sees no keys. Giving up there drops the
        // change the watcher woke for, which is why a menu toggle sometimes needed doing twice.
        std::error_code ec;
        for (auto nTry = 0; std::filesystem::exists(iniReader.GetIniPath(), ec)
            && iniReader.ReadInteger("Display", "DisplayMode", -1) == -1
            && iniReader.ReadInteger("Controller", "Layout", -1) == -1; ++nTry)
        {
            if (nTry == 20)
                return;

            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            iniReader = CIniReader("");
        }

        // (0) windowed, (1) borderless, (2) fullscreen.
        next[PREF_DISPLAYMODE] = std::clamp(iniReader.ReadInteger("Display", "DisplayMode", 2), 0, 2);

        // 0 on either axis means the desktop.
        auto nResolutionX = iniReader.ReadInteger("Display", "ResolutionX", 0);
        auto nResolutionY = iniReader.ReadInteger("Display", "ResolutionY", 0);
        next[PREF_RESOLUTIONX] = nResolutionX < 1 ? 0 : std::clamp(nResolutionX, 320, 16384);
        next[PREF_RESOLUTIONY] = nResolutionY < 1 ? 0 : std::clamp(nResolutionY, 240, 16384);

        next[PREF_VSYNC] = std::clamp(iniReader.ReadInteger("Display", "VSync", 1), 0, 1);

        // 0 unlocks. Anything else is paced by the fix itself; the engine's own wait is bypassed.
        next[PREF_MAXFRAMERATE] = std::clamp(iniReader.ReadInteger("Display", "MaxFrameRate", 0), 0, 9999);

        // (0) Direct3D 8, (1) Direct3D 9.
        next[PREF_DIRECTXVERSION] = std::clamp(iniReader.ReadInteger("Graphics", "DirectXVersion", 0), 0, 1);

        const int profile = graphics_profile::parse(iniReader.ReadString("Graphics", graphics_profile::key, "0"));
        const auto graphics = graphics_profile::read(iniReader, profile);
        next[PREF_ANISOTROPICFILTERING] = std::clamp(graphics[0], 0, 16);
        // Startup snapshot like MSAA below: Generated Detail only applies on restart anyway.
        static const int textureMax = graphics[4];
        next[PREF_TEXTUREMAX] = textureMax;

        // 0, 2, 4 or 8; anything between rounds down to the next real level.
        // Do not rebuild multisampled surfaces from Present. Keep target size and sample
        // count as one startup snapshot, including on unrelated INI reloads.
        static const auto nMSAA = std::clamp(graphics[1], 0, 8);
        next[PREF_MSAA] = nMSAA >= 8 ? 8 : nMSAA >= 4 ? 4 : nMSAA >= 2 ? 2 : 0;

        next[PREF_CRTGAMMA] = std::clamp(graphics[2], 0, 1);

        // 0 off, n the nth post-process preset of postfx_shaders.h; postfx clamps to the presets it has.
        next[PREF_SHADER] = std::clamp(graphics[3], 0, 99);

        next[PREF_TEMPERATURE] = std::clamp(iniReader.ReadInteger("Lighting", "Temperature", 0), -20, 20);
        next[PREF_CONTRAST] = std::clamp(iniReader.ReadInteger("Lighting", "Contrast", 100), 80, 120);
        next[PREF_TONECURVE] = std::clamp(iniReader.ReadInteger("Lighting", "ToneCurve", 0), -20, 20);
        next[PREF_GLOWSTRENGTH] = std::clamp(iniReader.ReadInteger("Lighting", "GlowStrength", 0), 0, 100);
        next[PREF_GLOWTHRESHOLD] = std::clamp(iniReader.ReadInteger("Lighting", "GlowThreshold", 80), 50, 95);
        // (0) the game's textures, (1) the packages in TexturesAI when that folder exists. On by
        // default: a pack that was installed is meant to be used, and without one this does nothing.
        next[PREF_MODELS] = std::clamp(iniReader.ReadInteger("Graphics", "EnhancedModels", 1), 0, 1);
        next[PREF_TEXTUREPACK] = std::clamp(iniReader.ReadInteger("Graphics", "TexturePack", 1), 0, 2);
        next[PREF_BACKGROUND] = std::clamp(iniReader.ReadInteger("Graphics", "ProfileBackground", 0), 0, 999);

        // (0) the game's own movies, (1) the ones in a VideoAI folder when it has them. Same default
        // reasoning as the texture pack.
        next[PREF_CUTSCENES] = std::clamp(iniReader.ReadInteger("Graphics", "Cutscenes", 1), 0, 1);

        // (1) the HUD, comic panels included, drawn at the size it had at 640x480 on the 4:3 screen it
        // was made for; (0) stock, everything at its pixel size, small on a big screen.
        next[PREF_HUDSIZE] = std::clamp(iniReader.ReadInteger("FieldOfView", "HudSize", 80), 50, 100);
        next[PREF_HUDSCALING] = std::clamp(iniReader.ReadInteger("FieldOfView", "HudScaling", 1), 0, 1);

        static const auto nInternalX = iniReader.ReadInteger("Display", "InternalResolutionX", 0);
        static const auto nInternalY = iniReader.ReadInteger("Display", "InternalResolutionY", 0);
        const auto bInternal = nInternalX > 0 && nInternalY > 0;
        // 8192, not the 16384 the ini used to document: past that the card dies rather than slows.
        next[PREF_INTERNALRESX] = bInternal ? std::clamp(nInternalX, 320, 8192) : 0;
        next[PREF_INTERNALRESY] = bInternal ? std::clamp(nInternalY, 240, 8192) : 0;
        next[PREF_SCALINGFILTER] = std::clamp(iniReader.ReadInteger("Display", "ScalingFilter", 1), 0, 1);

        next[PREF_MOUSESMOOTHING] = std::clamp(iniReader.ReadInteger("Gameplay", "MouseSmoothing", 0), 0, 1);

        auto fMouseSensitivity = iniReader.ReadFloat("Gameplay", "MouseLookSensitivity", 1.0f);
        next[PREF_MOUSESENSITIVITY] = fMouseSensitivity <= 0.0f ? 1.0f : std::clamp(fMouseSensitivity, 0.01f, 20.0f);

        auto fPadSensitivity = iniReader.ReadFloat("Controller", "ControllerLookSensitivity", 1.0f);
        next[PREF_PADSENSITIVITY] = fPadSensitivity <= 0.0f ? 1.0f : std::clamp(fPadSensitivity, 0.01f, 20.0f);

        next[PREF_VIBRATION] = std::clamp(iniReader.ReadInteger("Controller", "Vibration", 1), 0, 1);
        next[PREF_PADLAYOUT] = std::clamp(iniReader.ReadInteger("Controller", "Layout", 0), 0, 3);

        next[PREF_FIELDOFVIEW] = std::clamp(iniReader.ReadFloat("FieldOfView", "FieldOfView", fStockFieldOfView), 45.0f, 145.0f);

        next[PREF_SKIPINTROMOVIES] = std::clamp(iniReader.ReadInteger("General", "SkipIntro", 1), 0, 1);

        next[PREF_ALLOWCHEATS] = std::clamp(iniReader.ReadInteger("General", "AllowCheats", 0), 0, 1);
        next[PREF_TROPHYPOPUPS] = std::clamp(iniReader.ReadInteger("General", "TrophyPopups", 1), 0, 1);
        next[PREF_TROPHYSOUND] = std::clamp(iniReader.ReadInteger("General", "TrophySound", 1), 0, 1);

        {
            std::lock_guard lock(prefsMutex);
            mPrefs = next;
        }
        static std::once_flag flag;
        std::call_once(flag, [&]()
        {
            if (!std::filesystem::exists(iniReader.GetIniPath()))
                return;

            static filewatch::FileWatch<std::string> watch(iniReader.GetIniPath().string(),
                [](const std::string&, const filewatch::Event change_type)
                {
                    // The menu replaces the file by rename, so the change arrives as a rename
                    // rather than a write.
                    if (change_type != filewatch::Event::modified
                        && change_type != filewatch::Event::added
                        && change_type != filewatch::Event::renamed_new)
                        return;

                    ReadIniSettings();
                    MongooseFix::onIniFileChange().executeAll();
                });
        });
    }

public:
    int32_t GetInt(Pref name) { std::lock_guard lock(prefsMutex); return std::get<int32_t>(mPrefs[name]); }
    float GetFloat(Pref name) { std::lock_guard lock(prefsMutex); return std::get<float>(mPrefs[name]); }
    void SetInt(Pref name, int32_t value) { std::lock_guard lock(prefsMutex); mPrefs[name] = value; }
    void SetFloat(Pref name, float value) { std::lock_guard lock(prefsMutex); mPrefs[name] = value; }
} MongooseFixSettings;

// T covers plain and atomic destinations.
export template<class T>
void BindBool(T& target, Pref pref)
{
    ApplyAndWatch([&target, pref]() { target = MongooseFixSettings.GetInt(pref) != 0; });
}

export template<class T>
void BindInt(T& target, Pref pref)
{
    ApplyAndWatch([&target, pref]() { target = MongooseFixSettings.GetInt(pref); });
}

export template<class T>
void BindFloat(T& target, Pref pref)
{
    ApplyAndWatch([&target, pref]() { target = MongooseFixSettings.GetFloat(pref); });
}

export void BindPatch(raw_mem& patch, Pref pref)
{
    ApplyAndWatch([&patch, pref]() { patch.Set(MongooseFixSettings.GetInt(pref) != 0); });
}
