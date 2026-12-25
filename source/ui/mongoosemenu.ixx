module;

#include <common.hxx>
#include "story_progress.h"
#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <fstream>
#include <graphics/profiles.h>
#include <d3d8to9/hd_textures.hpp>
#include <journey/replay.hpp>
#include <journey/certificate.hpp>
#include <atomic>
#include <deque>
#include <functional>
#include <mutex>
#include <unordered_map>
#include <shellapi.h>
#include <shlobj.h>

extern void SelectCast(const char* map);
export module mongoosemenu;

import common;
import settings;
import display;
import texturepack;
import logging;

#include "menu_objects.inl"

// An in game page for the ini, drawn with the engine's own text and box primitives.
//
// Laid out in the 640x480 units XIDInterf.u was authored in, times the canvas ratios, like a
// script Paint, so hudscale's interface pass moves and scales it with the real pages.

// UCanvas, taken from UCanvas::execDrawText.
static constexpr auto nOffsetFont = 0x28;
static constexpr auto nOffsetClipX = 0x3C;
static constexpr auto nOffsetClipY = 0x40;
static constexpr auto nOffsetCurX = 0x44;
static constexpr auto nOffsetCurY = 0x48;
static constexpr auto nOffsetStyle = 0x50;
static constexpr auto nOffsetColour = 0x58;
static constexpr auto nOffsetViewport = 0x74;

// UViewport::Interactions, the array UInteractionMaster::MasterProcessKeyEvent walks, then the
// screen size UCanvas::WrappedPrint clips against.
static constexpr auto nOffsetInteractions = 0x58;
static constexpr auto nOffsetViewportSizeX = 0x88;
static constexpr auto nOffsetViewportSizeY = 0x8C;

static constexpr auto fAuthoredWidth = 640.0f;
static constexpr auto fAuthoredHeight = 480.0f;

// XIIIWindow::DisplayHelpBar, PC branch: a 32 unit bar 30 in from each edge and 6 up.
static constexpr auto fBarHeight = 32.0f;
static constexpr auto fBarInset = 30.0f;
static constexpr auto fBarBottom = 6.0f;

// UCanvas::Style. 1 draws opaque, 5 blends the alpha in DrawColor.
static constexpr auto nStyleNormal = 1;
static constexpr auto nStyleAlpha = 5;

// UCanvas::WrappedPrint skips the draw at STY_None and still fills in the metrics.
static constexpr auto nStyleNone = 0;

struct FColour { uint8_t B, G, R, A; };

static constexpr FColour White{ 255, 255, 255, 255 };
static constexpr FColour Black{ 0, 0, 0, 255 };
static constexpr FColour Ivory{ 223, 242, 250, 255 };
static constexpr FColour Gold{ 68, 187, 255, 255 };
static constexpr FColour Navy{ 83, 54, 33, 255 };
static constexpr FColour Grey{ 127, 127, 127, 255 };

using WrappedPrint_t = void(__cdecl*)(void*, int, int*, int*, void*, int, const char*);
using DrawTileStretched_t = void(__thiscall*)(void*, void*, float, float, float, float);

struct FPlane { float X, Y, Z, W; };

using DrawTile_t = void(__thiscall*)(void*, void*, float, float, float, float, float, float, float,
    float, float, FPlane, FPlane);
using StaticFindObject_t = void*(__cdecl*)(void*, void*, const char*, int);
using PlayMenuSound_t = void(__thiscall*)(void*, void*, void*, void*, int32_t);

static WrappedPrint_t pWrappedPrint = nullptr;
static DrawTileStretched_t pDrawTileStretched = nullptr;
static DrawTile_t pCanvasDrawTile = nullptr;
static StaticFindObject_t pStaticFindObject = nullptr;

static SafetyHookInline shKeyEvent{};

// Steam XIII, USkeletalMeshInstance::Render. Redirect only the drawing pass.
// Keep actor state, animation instance, collision and save references intact.
using LoadMeshFn = void*(__cdecl*)(void*, void*, const char*, const char*, unsigned, void*);
static LoadMeshFn loadMesh{};
static SafetyHookInline modelRender{};

struct ModelVariant
{
    std::string_view name;
    const char* path;
    const char* repairedBase = nullptr;
};

// Sorted by the original exported mesh name. Resolve the replacement through
// UObject each time so that no cached pointer survives a level collection.
static constexpr ModelVariant variants[]{
    { "AmosM", "MFModels.MF_AmosM" },
    { "Bank1M", "MFModels.MF_Bank1M" },
    { "Bank2M", "MFModels.MF_Bank2M" },
    { "CanardM", "MFModels.MF_CanardM" },
    { "CarringtonM", "MFModels.MF_CarringtonM" },
    { "CorsaireM", "MFModels.MF_CorsaireM" },
    { "DanhsuM", "MFModels.MF_DanhsuM" },
    { "DeathM", "MFModels.MF_DeathM" },
    { "DocM", "MFModels.MF_DocM" },
    { "DogM", "MFModels.MF_DogM" },
    { "Employee1M", "MFModels.MF_Employee1M" },
    { "Employee2M", "MFModels.MF_Employee2M" },
    { "FBI2M", "MFModels.MF_FBI2M" },
    { "FbiM", "MFModels.MF_FbiM" },
    { "FemM", "MFModels.MF_FemM" },
    { "FouM", "MFModels.MF_FouM" },
    { "Frenchy2M", "MFModels.MF_Frenchy2M" },
    { "FrenchyM", "MFModels.MF_FrenchyM" },
    { "GalbrainM", "MFModels.MF_GalbrainM" },
    { "GaminM", "MFModels.MF_GaminM" },
    { "GardienM", "MFModels.MF_GardienM" },
    { "GiM", "MFModels.MF_GiM" },
    { "GroflicM", "MFModels.MF_GroflicM" },
    { "HomM", "MFModels.MF_HomM" },
    { "JessicaM", "MFModels.MF_JessicaM" },
    { "JohanssonM", "MFModels.MF_JohanssonM" },
    { "JonesM", "MFModels.MF_JonesM" },
    { "JonesMajM", "MFModelsG.MF_JonesMajM" },
    { "KKKM", "MFModels.MF_KKKM" },
    { "KimM", "MFModels.MF_KimM" },
    { "LoucheM", "MFModels.MF_LoucheM" },
    { "MangousteM", "MFModels.MF_MangousteM" },
    { "MantaM", "MFModels.MF_MantaM", "MFModels.Base_MantaM" },
    { "McCallM", "MFModels.MF_McCallM" },
    { "MecanoM", "MFModels.MF_MecanoM" },
    { "MigM", "MFModelsG.MF_MigM" },
    { "MiocheM", "MFModels.MF_MiocheM" },
    { "MouetSolM", "MFModels.MF_MouetSolM" },
    { "MrBonnetM", "MFModels.MF_MrBonnetM" },
    { "NiheiM", "MFModels.MF_NiheiM" },
    { "PachaM", "MFModels.MF_PachaM" },
    { "PamM", "MFModels.MF_PamM" },
    { "PlongeurM", "MFModels.MF_PlongeurM" },
    { "QuinnM", "MFModels.MF_QuinnM" },
    { "RastaM", "MFModels.MF_RastaM" },
    { "RequinM", "MFModels.MF_RequinM" },
    { "SMM", "MFModels.MF_SMM" },
    { "SamM", "MFModels.MF_SamM" },
    { "ScandiM", "MFModels.MF_ScandiM" },
    { "SheridanM", "MFModels.MF_SheridanM" },
    { "SlaterM", "MFModels.MF_SlaterM", "MFModels.Base_SlaterM" },
    { "SoireeM", "MFModels.MF_SoireeM" },
    { "SpadsM", "MFModels.MF_SpadsM" },
    { "SpanishM", "MFModels.MF_SpanishM" },
    { "StandKM", "MFModels.MF_StandKM" },
    { "StandwellM", "MFModels.MF_StandwellM" },
    { "SurfM", "MFModels.MF_SurfM" },
    { "TimM", "MFModels.MF_TimM" },
    { "Tueur1M", "MFModels.MF_Tueur1M" },
    { "Tueur2M", "MFModels.MF_Tueur2M" },
    { "Tueur3M", "MFModels.MF_Tueur3M" },
    { "Tueur4M", "MFModels.MF_Tueur4M" },
    { "Tueur5M", "MFModels.MF_Tueur5M" },
    { "Tueur6M", "MFModels.MF_Tueur6M" },
    { "WaxKM", "MFModels.MF_WaxKM" },
    { "WaxM", "MFModels.MF_WaxM" },
    { "WigM", "MFModels.MF_WigM" },
    { "WillardM", "MFModels.MF_WillardM" },
    { "WinslowM", "MFModels.MF_WinslowM" },
    { "XIIIBandagesM", "MFModels.MF_XIIIBandagesM" },
    { "XIIIGalM", "MFModels.MF_XIIIGalM" },
    { "XIIIM", "MFModels.MF_XIIIM" },
    { "XIIIMilitM", "MFModels.MF_XIIIMilitM" },
    { "XIIITatooM", "MFModels.MF_XIIITatooM" },
    { "mouetteM", "MFModels.MF_mouetteM" },
    { "ratM", "MFModels.MF_ratM" },
};
static_assert(std::is_sorted(std::begin(variants), std::end(variants),
    [](const auto& a, const auto& b) { return a.name < b.name; }));

static void __fastcall RenderModel(void* instance, void*, void* dynamic, void* scene, void* lights, void* renderer)
{
    auto draw = [&] { modelRender.thiscall<void>(instance, dynamic, scene, lights, renderer); };
    auto actor = Read<void*>(dynamic, 0);
    auto& mesh = *reinterpret_cast<void**>(static_cast<uint8_t*>(actor) + 0x138);
    auto& bound = *reinterpret_cast<void**>(static_cast<uint8_t*>(instance) + 0x5c);
    if (!mesh || bound != mesh)
        return draw();
    const std::string_view name = pGetName(mesh);
    const auto variant = std::lower_bound(std::begin(variants), std::end(variants), name,
        [](const ModelVariant& item, std::string_view key) { return item.name < key; });
    if (variant == std::end(variants) || variant->name != name)
        return draw();
    const auto id = variant - variants;
    static bool failed[std::size(variants)]{};
    if (failed[id])
        return draw();
    const int enabled = MongooseFixSettings.GetInt(PREF_MODELS);
    static int previous[std::size(variants)]{};
    if (previous[id] != enabled + 1)
    {
        LogInfo("Models: {} enhanced={}", name, enabled);
        previous[id] = enabled + 1;
    }
    // Retain original geometry in Off mode. The two alternate base meshes
    // repair unbound vertices and Slater's invalid eyelid bone index (65535).
    const char* path = enabled ? variant->path : variant->repairedBase;
    if (!path)
        return draw();
    auto cls = Read<void*>(mesh, 0x24);
    auto alt = pStaticFindObject(cls, nullptr, path, 1);
    if (!alt)
    {
        alt = loadMesh(cls, nullptr, path, nullptr, 0, nullptr);
        failed[id] = !alt;
        LogInfo("Models: {} loaded={}", path, !!alt);
    }
    if (!alt)
        return draw();
    struct Restore
    {
        void*& mesh;
        void*& bound;
        void* original;
        ~Restore() { mesh = bound = original; }
    } restore{mesh, bound, mesh};
    mesh = bound = alt;
    draw();
}

// Invalid serialized indices are fatal to UE2 before StaticLoadObject can return.
// Reject missing, truncated or mismatched model packages before enabling the row.
static bool ModelPackageReady(const char* file, std::streamoff size, uint32_t expected)
{
    auto path = std::filesystem::path(CIniReader("").GetIniPath()).parent_path().parent_path() / file;
    std::ifstream input(path, std::ios::binary | std::ios::ate);
    if (!input || input.tellg() != size)
        return false;
    input.seekg(0);
    uint32_t checksum = 2166136261u;
    char buffer[4096];
    while (input.read(buffer, sizeof buffer) || input.gcount())
        for (auto i = 0; i < input.gcount(); ++i)
            checksum = (checksum ^ static_cast<uint8_t>(buffer[i])) * 16777619u;
    return input.eof() && checksum == expected;
}

static void InitModels(HMODULE core, HMODULE engine)
{
    auto render = GetProcAddress(engine, "?Render@USkeletalMeshInstance@@UAEXPAVFDynamicActor@@PAVFLevelSceneNode@@PAV?$TList@PAVFLight@@@@PAVFRenderInterface@@@Z");
    loadMesh = reinterpret_cast<LoadMeshFn>(GetProcAddress(core, "?StaticLoadObject@UObject@@SAPAV1@PAVUClass@@PAV1@PBD2KPAVUPackageMap@@@Z"));
    // Only the retail XIII actor and mesh-instance layouts verified for this hook.
    auto getMesh = GetProcAddress(engine, "?GetMesh@ULodMeshInstance@@UAEPAVUMesh@@XZ");
    if (render && getMesh && loadMesh && pStaticFindObject && pGetName &&
        !std::memcmp(reinterpret_cast<const char*>(getMesh), "\x8b\x41\x5c\xc3", 4) &&
        !std::memcmp(reinterpret_cast<const char*>(render) + 0x8d, "\x8b\x8f\x38\x01\x00\x00", 6) &&
        ModelPackageReady("MFModels.u", 3801264, 0x0ff6d1b6u) &&
        ModelPackageReady("MFModelsG.u", 116363, 0x0723ef77u))
        modelRender = safetyhook::create_inline(render, RenderModel);
    LogInfo("Models: live switch available={}", !!modelRender);
}

// Canvas::Font is null after the interface pass, and a font found by name is not necessarily one
// the text path can use, so borrow the font the menus drew their help bar with.
static void* pGuiFont = nullptr;

export void MongooseMenuNoteFont(void* pFont)
{
    if (pFont)
        pGuiFont = pFont;
}

static void* MenuFont(void* pCanvas)
{
    return pGuiFont ? pGuiFont : Read<void*>(pCanvas, nOffsetFont);
}

// For the other modules that read script state by name (hudscale: the sixth sense positions).
export void* MongooseFindField(void* pObject, const char* szName)
{
    return Field(pObject, szName);
}

static void SetBool(void* pObject, const char* szName, bool bOn)
{
    auto pProperty = FindProperty(pObject, szName);
    if (!pProperty)
        return;

    auto pStorage = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(pObject)
        + Read<int32_t>(pProperty, nOffsetPropertyOffset));
    const auto nMask = Read<uint32_t>(pProperty, nOffsetBoolBitMask);

    if (bOn)
        *pStorage |= nMask;
    else
        *pStorage &= ~nMask;
}

// The interface is an Interaction on the viewport, so no sweep of the object table.
static void* RootWindow(void* pCanvas)
{
    auto pViewport = Read<void*>(pCanvas, nOffsetViewport);
    if (!pViewport)
        return nullptr;

    auto ppItems = Read<void**>(pViewport, nOffsetInteractions);
    const auto nCount = Read<int32_t>(pViewport, nOffsetInteractions + sizeof(void*));

    for (auto i = 0; i < nCount && ppItems; i++)
    {
        if (IsA(ppItems[i], "GUIController"))
            return ppItems[i];
    }

    return nullptr;
}

// The Options grid is not in array order, so the topmost control is found by WinTop, not index.
enum class Focus { None, Top, Middle, Bottom };

static Focus FocusPosition(void* pRoot)
{
    auto pPageField = Field(pRoot, "ActivePage");
    auto pPage = pPageField ? *reinterpret_cast<void**>(pPageField) : nullptr;
    auto pFocused = FocusedControl(pRoot);
    auto pControlsField = pPage ? Field(pPage, "Controls") : nullptr;

    if (!pFocused || !pControlsField)
        return Focus::None;

    auto ppControls = *reinterpret_cast<void***>(pControlsField);
    const auto nCount = Read<int32_t>(pControlsField, sizeof(void*));

    const auto Top = [](void* pControl) -> float
    {
        auto pField = Field(pControl, "WinTop");
        return pField ? *reinterpret_cast<float*>(pField) : 0.0f;
    };

    const auto fMine = Top(pFocused);
    auto fHighest = fMine;
    auto fLowest = fMine;

    for (auto i = 0; i < nCount && ppControls; i++)
    {
        if (!ppControls[i])
            continue;

        fHighest = (std::min)(fHighest, Top(ppControls[i]));
        fLowest = (std::max)(fLowest, Top(ppControls[i]));
    }

    if (fMine <= fHighest + 0.001f)
        return Focus::Top;

    return fMine >= fLowest - 0.001f ? Focus::Bottom : Focus::Middle;
}

static const char* ActivePageName(void* pRoot)
{
    auto pField = Field(pRoot, "ActivePage");
    if (!pField)
        return "";

    auto pPage = *reinterpret_cast<void**>(pField);
    return pPage ? MongooseObjectClassName(pPage) : "";
}

// Settings

enum class Kind { Toggle, Choice, Number, Scale, Gallery };

// Declared here: the page pointer, its list and the swallowed keys all key off it.
static bool bPageOpen = false;

// Interface screen space, where the mouse is reported.
static float fScreenW = 0.0f;
static float fScreenH = 0.0f;

// What the render resolution is a percentage of. Never the viewport: with an internal resolution
// live it carries the render size, so the percentage reads as 100 and writes back out as off.
// internalres scales from the render device's output size.
static float fOutputW = 0.0f;
static float fOutputH = 0.0f;

static void ReadOutputSize()
{
    const auto nX = GetDisplayOutputWidth();
    const auto nY = GetDisplayOutputHeight();

    if (nX > 0 && nY > 0)
    {
        fOutputW = static_cast<float>(nX);
        fOutputH = static_cast<float>(nY);
        return;
    }

    // Before the first SetRes there is no output size yet.
    auto hWindow = FindGameWindow();
    hWindow = hWindow ? GetAncestor(hWindow, GA_ROOT) : nullptr;

    RECT client{};
    if (hWindow && GetClientRect(hWindow, &client) && client.right > 0 && client.bottom > 0)
    {
        fOutputW = static_cast<float>(client.right);
        fOutputH = static_cast<float>(client.bottom);
    }
}

// The ini's documented 16384 per axis takes the device out at a 4K window; 8192 is the real ceiling.
static constexpr auto nScaleStep = 10;
static constexpr auto nScaleFloor = 20;
static constexpr auto nScaleCeiling = 200;
static constexpr auto nMinAxisX = 320;
static constexpr auto nMinAxisY = 240;
static constexpr auto nMaxAxis = 8192;

// Even pixels: a half resolution pass trips over an odd target.
static int ScalePixels(float fBase, float fPercent)
{
    return static_cast<int>(fBase * fPercent / 100.0f + 0.5f) & ~1;
}

static bool ScaleFits(float fPercent)
{
    if (fOutputW <= 0.0f || fOutputH <= 0.0f)
        return true;

    const auto nX = ScalePixels(fOutputW, fPercent);
    const auto nY = ScalePixels(fOutputH, fPercent);

    return nX >= nMinAxisX && nY >= nMinAxisY && nX <= nMaxAxis && nY <= nMaxAxis;
}

// The renderer is picked when the device is made, so a change is next launch's.
static bool bRestartNotice = false;

struct Choice
{
    float fValue;
    const char* szLabel;
};

struct Setting
{
    const char* szSection;
    const char* szKey;
    const char* szLabel;
    Kind eKind;
    const Choice* pChoices;
    int nChoices;
    float fMin;
    float fMax;
    float fStep;
    int nDecimals;
    float fDefault;
    float fValue;

    // Only what the player moved is written back, so a percentage derived under one output size
    // is never rewritten as pixels under another.
    bool bChanged;
};

static constexpr Choice aDisplayMode[]{ { 0, "Windowed" }, { 1, "Borderless" }, { 2, "Fullscreen" } };
static constexpr Choice aScalingFilter[]{ { 0, "Point" }, { 1, "Bilinear" } };
static constexpr Choice aMaxFrameRate[]{ { 0, "Unlocked" }, { 1, "Monitor" }, { 30, "30" }, { 60, "60" },
    { 72, "72" }, { 90, "90" }, { 120, "120" }, { 144, "144" }, { 165, "165" }, { 240, "240" }, { 360, "360" } };
static constexpr Choice aDirectX[]{ { 0, "DirectX 8" }, { 1, "DirectX 9" } };
static constexpr Choice aProfiles[]{
    { 0, graphics_profile::presets[0].name }, { 1, graphics_profile::presets[1].name },
    { 2, graphics_profile::presets[2].name }, { 3, graphics_profile::presets[3].name },
    { 4, graphics_profile::presets[4].name }, { 5, graphics_profile::presets[5].name }
};
static constexpr Choice aTextureMax[]{ { 0, "Auto" }, { 2048, "2048" }, { 4096, "4096" } };
static constexpr Choice aAniso[]{ { 0, "Off" }, { 2, "2x" }, { 4, "4x" }, { 8, "8x" }, { 16, "16x" } };
static constexpr Choice aMSAA[]{ { 0, "Off" }, { 2, "2x" }, { 4, "4x" }, { 8, "8x" } };
// Same order as aPostFXPresets in graphics/postfx_shaders.h: the ini stores the number.
static constexpr Choice aShader[]{ { 0, "Off" }, { 1, "Sharpen" }, { 2, "Vivid" }, { 3, "Comic Ink" }, { 4, "Bloom" },
    { 5, "Cinematic" }, { 6, "Noir" }, { 7, "Remaster" }, { 8, "Soft Ink" } };
static constexpr Choice aTexturePack[]{ { 0, "Classic" }, { 1, "AI Upscaling" }, { 2, "AI Generated" } };
static constexpr Choice aCutscenes[]{ { 0, "Classic" }, { 1, "AI Upscaled" } };
static constexpr Choice aLayout[]{ { 0, "Classic Halo" }, { 1, "Goofy Halo" }, { 2, "Classic XIII" }, { 3, "Goofy XIII" } };

#define CHOICE(a) a, static_cast<int>(std::size(a))

// Same order and wording as the ini.
static Setting aSettings[]
{
    { "Display", "DisplayMode", "Display Mode", Kind::Choice, CHOICE(aDisplayMode), 0, 0, 0, 0, 1, 1 },
    // A percentage of the window: the ini keeps both axes, the page keeps the percentage.
    { "Display", "InternalResolutionX", "Render Resolution", Kind::Scale, nullptr, 0, 0, 0, 0, 0, 100, 100 },
    { "Display", "ScalingFilter", "Scaling Filter", Kind::Choice, CHOICE(aScalingFilter), 0, 0, 0, 0, 1, 1 },
    { "Display", "VSync", "V-Sync", Kind::Toggle, nullptr, 0, 0, 1, 1, 0, 1, 1 },
    { "Display", "MaxFrameRate", "Max Frame Rate", Kind::Choice, CHOICE(aMaxFrameRate), 0, 0, 0, 0, 1, 1 },
    { "Graphics", "GraphicsProfile", "Graphics Profile", Kind::Choice, CHOICE(aProfiles), 0, 0, 0, 0, 0, 0 },
    { "Graphics", "DirectXVersion", "DirectX Version", Kind::Choice, CHOICE(aDirectX), 0, 0, 0, 0, 1, 1 },
    { "Graphics", "AnisotropicFiltering", "Anisotropic Filtering", Kind::Choice, CHOICE(aAniso), 0, 0, 0, 0, 16, 16 },
    { "Graphics", "MSAA", "MSAA", Kind::Choice, CHOICE(aMSAA), 0, 0, 0, 0, 0, 0 },
    { "Graphics", "CRTGamma", "CRT Gamma", Kind::Toggle, nullptr, 0, 0, 1, 1, 0, 0, 0 },
    { "Graphics", "Shader", "Shader", Kind::Choice, CHOICE(aShader), 0, 0, 0, 0, 0, 0 },
    { "Graphics", "EnhancedModels", "Enhanced Models", Kind::Toggle, nullptr, 0, 0, 1, 1, 0, 1, 1 },
    { "Graphics", "TextureMax", "Generated Detail", Kind::Choice, CHOICE(aTextureMax), 0, 0, 0, 0, 0, 0 },
    { "Graphics", "TexturePack", "Texture Pack", Kind::Choice, CHOICE(aTexturePack), 0, 0, 0, 0, 1, 1 },
    { "Graphics", "ProfileBackground", "Profile Background", Kind::Gallery, nullptr, 0, 0, 999, 1, 0, 0, 0 },
    { "Graphics", "Cutscenes", "Cutscenes", Kind::Choice, CHOICE(aCutscenes), 0, 0, 0, 0, 1, 1 },
    { "Lighting", "Temperature", "Temperature", Kind::Number, nullptr, 0, -20, 20, 5, 0, 0, 0 },
    { "Lighting", "Contrast", "Contrast", Kind::Number, nullptr, 0, 80, 120, 5, 0, 100, 100 },
    { "Lighting", "ToneCurve", "Midtones", Kind::Number, nullptr, 0, -20, 20, 5, 0, 0, 0 },
    { "Lighting", "GlowStrength", "Bloom Strength", Kind::Number, nullptr, 0, 0, 100, 5, 0, 0, 0 },
    { "Lighting", "GlowThreshold", "Bloom Threshold", Kind::Number, nullptr, 0, 50, 95, 5, 0, 80, 80 },
    { "Gameplay", "MouseLookSensitivity", "Mouse Look Sensitivity", Kind::Number, nullptr, 0, 0.1f, 20.0f, 0.1f, 2, 3.0f, 3.0f },
    { "Gameplay", "MouseSmoothing", "Mouse Smoothing", Kind::Toggle, nullptr, 0, 0, 1, 1, 0, 0, 0 },
    { "FieldOfView", "FieldOfView", "Field of View", Kind::Number, nullptr, 0, 45.0f, 145.0f, 1.0f, 2, 91.31f, 91.31f },
    { "FieldOfView", "HudScaling", "HUD Scaling", Kind::Toggle, nullptr, 0, 0, 1, 1, 0, 1, 1 },
    { "FieldOfView", "HudSize", "HUD Size", Kind::Number, nullptr, 0, 50, 100, 5, 0, 80, 80 },
    { "Controller", "ControllerLookSensitivity", "Controller Look Sensitivity", Kind::Number, nullptr, 0, 0.1f, 20.0f, 0.1f, 2, 2.5f, 2.5f },
    { "Controller", "Vibration", "Vibration", Kind::Toggle, nullptr, 0, 0, 1, 1, 0, 1, 1 },
    { "Controller", "Layout", "Controller Layout", Kind::Choice, CHOICE(aLayout), 0, 0, 0, 0, 0, 0 },
    { "General", "SkipIntro", "Skip Intro", Kind::Toggle, nullptr, 0, 0, 1, 1, 0, 1, 1 },
    { "General", "AllowCheats", "Allow Cheats", Kind::Toggle, nullptr, 0, 0, 1, 1, 0, 0, 0 },
    { "General", "TrophyPopups", "Trophy Pop-ups", Kind::Toggle, nullptr, 0, 0, 1, 1, 0, 1, 1 },
    { "General", "TrophySound", "Trophy Sound", Kind::Toggle, nullptr, 0, 0, 1, 1, 0, 1, 1 },
};

#undef CHOICE

static constexpr auto nRowCount = static_cast<int>(std::size(aSettings));

static std::string FormatValue(const Setting& s)
{
    char szText[64]{};

    if (s.eKind == Kind::Gallery)
        return GalleryFollow() ? "Progress" : GalleryTitle(GallerySelected());

    if (s.eKind == Kind::Toggle)
        return s.fValue != 0.0f ? "On" : "Off";

    if (s.eKind == Kind::Scale)
    {
        std::snprintf(szText, sizeof(szText), "%d%% (%dx%d)", static_cast<int>(s.fValue),
            ScalePixels(fOutputW, s.fValue), ScalePixels(fOutputH, s.fValue));
        return szText;
    }

    if (s.eKind == Kind::Choice)
    {
        for (auto i = 0; i < s.nChoices; i++)
        {
            if (std::abs(s.pChoices[i].fValue - s.fValue) < 0.5f)
                return s.pChoices[i].szLabel;
        }

        std::snprintf(szText, sizeof(szText), "%d", static_cast<int>(s.fValue));
        return szText;
    }

    std::snprintf(szText, sizeof(szText), "%.*f", s.nDecimals, s.fValue);
    return szText;
}

static void StepValue(Setting& s, int nDirection)
{
    if (s.eKind == Kind::Toggle)
    {
        s.fValue = nDirection > 0 ? 0.0f : 1.0f;
        return;
    }

    if (s.eKind == Kind::Number)
    {
        s.fValue = std::clamp(s.fValue + s.fStep * nDirection, s.fMin, s.fMax);
        return;
    }

    if (s.eKind == Kind::Scale)
    {
        const auto fNext = std::clamp(s.fValue + nScaleStep * nDirection,
            static_cast<float>(nScaleFloor), static_cast<float>(nScaleCeiling));

        if (ScaleFits(fNext))
            s.fValue = fNext;

        return;
    }

    // Nearest listed value first, so a hand edited ini still steps from where it sits.
    auto nIndex = 0;
    auto fBest = std::abs(s.pChoices[0].fValue - s.fValue);

    for (auto i = 1; i < s.nChoices; i++)
    {
        const auto fDistance = std::abs(s.pChoices[i].fValue - s.fValue);
        if (fDistance < fBest)
        {
            fBest = fDistance;
            nIndex = i;
        }
    }

    s.fValue = s.pChoices[std::clamp(nIndex + nDirection, 0, s.nChoices - 1)].fValue;
}

static void Step(Setting& s, int nDirection)
{
    const auto fWas = s.fValue;
    StepValue(s, nDirection);

    if (s.fValue == fWas)
        return;

    s.bChanged = true;

    const std::string_view key = s.szKey;
    if (key == graphics_profile::key && s.fValue > 0)
    {
        const auto& preset = graphics_profile::presets[static_cast<int>(s.fValue)];
        for (auto& row : aSettings)
        {
            const int field = graphics_profile::field(row.szKey);
            if (field < 0)
                continue;
            const float next = static_cast<float>(preset.values[field]);
            row.fValue = next;
            row.bChanged = true;
        }
    }
    else if (graphics_profile::field(key) >= 0 || key == graphics_profile::key)
    {
        // Materialise every value when leaving an INI-only preset.
        for (auto& row : aSettings)
        {
            if (row.szKey == graphics_profile::key)
                row.fValue = 0;
            if (row.szKey == graphics_profile::key || graphics_profile::field(row.szKey) >= 0)
                row.bChanged = true;
        }
    }

    if (s.eKind == Kind::Scale ||
        std::strcmp(s.szKey, "DirectXVersion") == 0 ||
        (std::strcmp(s.szKey, "TexturePack") == 0 && !CanSwitchOverlays()))
        bRestartNotice = true;
}

// Ini

static std::filesystem::path IniPath()
{
    return CIniReader("").GetIniPath();
}

static bool bDirty = false;
static bool bSaveFailed = false;

static void LoadValues()
{
    bDirty = bSaveFailed = false;
    CIniReader ini("");
    const auto profile = graphics_profile::parse(ini.ReadString("Graphics", graphics_profile::key, "0"));
    const auto graphics = graphics_profile::read(ini, profile);

    for (auto& s : aSettings)
    {
        const int field = graphics_profile::field(s.szKey);
        if (s.szKey == graphics_profile::key)
            s.fValue = static_cast<float>(profile);
        else if (field >= 0)
            s.fValue = static_cast<float>(graphics[field]);
        else
            s.fValue = ini.ReadFloat(s.szSection, s.szKey, s.fDefault);
        s.bChanged = false;

        if (s.eKind == Kind::Scale)
        {
            // 0 in the ini means the window, 100%.
            const auto fPercent = (s.fValue > 0.0f && fOutputW > 0.0f)
                ? std::round(s.fValue / fOutputW * 100.0f / nScaleStep) * nScaleStep
                : 100.0f;

            s.fValue = std::clamp(fPercent, static_cast<float>(nScaleFloor),
                static_cast<float>(nScaleCeiling));

            if (!ScaleFits(s.fValue))
                s.fValue = 100.0f;
        }
    }
}

// CIniReader::Write would rewrite the file from the parsed pairs and lose each value's comment,
// so only the number between the equals sign and the comment is replaced. Written once on the way
// out: the watcher re-applies every change, and a per keypress display mode resets the device.

static std::string ValueText(const Setting& s, bool bHeight = false)
{
    char szText[64]{};

    if (s.eKind == Kind::Number)
    {
        std::snprintf(szText, sizeof(szText), "%.*f", s.nDecimals, s.fValue);
        return szText;
    }

    if (s.eKind == Kind::Scale)
    {
        const auto fAxis = bHeight ? fOutputH : fOutputW;
        std::snprintf(szText, sizeof(szText), "%d",
            s.fValue == 100.0f ? 0 : ScalePixels(fAxis, s.fValue));
        return szText;
    }

    std::snprintf(szText, sizeof(szText), "%d", static_cast<int>(s.fValue));
    return szText;
}

// The scale row owns both axes, so the height key is matched by name, not by row.
static const Setting* ScaleForHeightKey(const std::string& sSection, const std::string& sKey)
{
    for (const auto& s : aSettings)
    {
        if (s.eKind == Kind::Scale && sSection == s.szSection && sKey == "InternalResolutionY")
            return &s;
    }

    return nullptr;
}

static bool WriteValues()
{

    const auto path = IniPath();

    std::ifstream in(path);
    if (!in)
        return false;

    std::vector<std::string> aLines;
    std::string sLine;
    while (std::getline(in, sLine))
    {
        if (!sLine.empty() && sLine.back() == '\r')
            sLine.pop_back();
        aLines.push_back(sLine);
    }
    if (in.bad() || !in.eof())
        return false;
    in.close();

    std::string sSection;

    // Rows whose key the ini already has. An ini written by an older version lacks the newer keys.
    std::vector<const Setting*> aFound;
    bool foundHeight = false;

    for (auto& line : aLines)
    {
        const auto nFirst = line.find_first_not_of(" \t");
        if (nFirst == std::string::npos)
            continue;

        if (line[nFirst] == '[')
        {
            const auto nEnd = line.find(']', nFirst);
            if (nEnd != std::string::npos)
                sSection = line.substr(nFirst + 1, nEnd - nFirst - 1);
            continue;
        }

        const auto nEquals = line.find('=');
        if (nEquals == std::string::npos)
            continue;

        auto sKey = line.substr(nFirst, nEquals - nFirst);
        const auto nKeyEnd = sKey.find_last_not_of(" \t");
        sKey = nKeyEnd == std::string::npos ? std::string() : sKey.substr(0, nKeyEnd + 1);

        const Setting* pSetting = nullptr;
        auto bHeight = false;

        for (const auto& s : aSettings)
        {
            if (sSection == s.szSection && sKey == s.szKey)
            {
                pSetting = &s;
                break;
            }
        }

        if (!pSetting)
        {
            pSetting = ScaleForHeightKey(sSection, sKey);
            bHeight = pSetting != nullptr;
        }

        foundHeight |= bHeight;
        if (pSetting && !bHeight)
            aFound.push_back(pSetting);

        if (!pSetting || !pSetting->bChanged)
            continue;

        // Whatever follows the value stays put, comment column included.
        const auto sValue = ValueText(*pSetting, bHeight);
        const auto nComment = line.find("//", nEquals + 1);
        const auto nStart = line.find_first_not_of(" \t", nEquals + 1);
        const auto nHead = (nStart != std::string::npos && (nComment == std::string::npos || nStart < nComment))
            ? nStart : nEquals + 1;

        std::string sNew(sValue);

        if (nComment != std::string::npos && nComment > nHead)
            sNew.append(nComment - nHead > sNew.size() ? nComment - nHead - sNew.size() : 1, ' ');

        line = line.substr(0, nHead) + sNew
            + (nComment == std::string::npos ? std::string() : line.substr(nComment));
    }

    // A changed row with no line of its own gets one, as the last line of its section (a new section
    // at the end of the file if that is missing too), so a setting newer than the ini still sticks.
    auto insertMissing = [&](const Setting& s, const char* key, bool height)
    {
        const auto sNewLine = std::string(key) + " = " + ValueText(s, height);
        auto nInsert = aLines.size();
        auto bInSection = false;
        auto bHaveSection = false;

        for (size_t i = 0; i < aLines.size(); ++i)
        {
            const auto nFirst = aLines[i].find_first_not_of(" \t");
            if (nFirst == std::string::npos)
                continue;

            if (aLines[i][nFirst] == '[')
            {
                const auto nEnd = aLines[i].find(']', nFirst);
                bInSection = nEnd != std::string::npos && aLines[i].substr(nFirst + 1, nEnd - nFirst - 1) == s.szSection;
                bHaveSection |= bInSection;
            }

            // After the last line of the section that is not blank.
            if (bInSection)
                nInsert = i + 1;
        }

        if (!bHaveSection)
        {
            aLines.push_back("");
            aLines.push_back(std::string("[") + s.szSection + "]");
            nInsert = aLines.size();
        }

        aLines.insert(aLines.begin() + static_cast<std::ptrdiff_t>(nInsert), sNewLine);
    };
    for (const auto& s : aSettings)
    {
        if (!s.bChanged)
            continue;
        if (std::find(aFound.begin(), aFound.end(), &s) == aFound.end())
            insertMissing(s, s.szKey, false);
        if (s.eKind == Kind::Scale && !foundHeight)
            insertMissing(s, "InternalResolutionY", true);
    }

    // Truncating in place lets the watcher read the ini half written and default the missing keys.
    // Written beside it and renamed over, so a reader sees either the old file or the new one.
    auto temp = path;
    temp += ".tmp";

    {
        std::ofstream out(temp, std::ios::trunc);
        if (!out)
            return false;

        for (const auto& line : aLines)
            out << line << "\n";

        out.close();
        if (!out)
        {
            DeleteFileW(temp.c_str());
            return false;
        }
    }

    if (MoveFileExW(temp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        return true;
    DeleteFileW(temp.c_str());
    return false;
}

static bool SaveValues()
{
    if (!bDirty)
        return true;
    bSaveFailed = !WriteValues();
    if (bSaveFailed)
        return false;
    bDirty = false;
    for (auto& row : aSettings)
    {
        if (row.bChanged && std::strcmp(row.szKey, "EnhancedModels") == 0)
            MongooseFixSettings.SetInt(PREF_MODELS, row.fValue != 0);
        row.bChanged = false;
    }
    return true;
}

// Drawing

struct Rect { float fX, fY, fW, fH; };

struct Draw
{
    void* pCanvas;
    float fRatioX;
    float fRatioY;
    void* pFondMenu;
    void* pFondNoir;

    // Canvas units to the screen the mouse is reported in: the interface box is centred, the
    // cursor is clamped against the whole screen, so the two differ by the pillarbox.
    float fPillarX;
    float fPillarY;
};

static FColour Colour(void* pCanvas)
{
    return Read<FColour>(pCanvas, nOffsetColour);
}

static void SetColour(void* pCanvas, FColour colour)
{
    *reinterpret_cast<FColour*>(static_cast<uint8_t*>(pCanvas) + nOffsetColour) = colour;
}

static void Tile(const Draw& d, void* pMaterial, float fX, float fY, float fW, float fH,
    FColour colour, int nStyle)
{
    if (!pMaterial || !pDrawTileStretched)
        return;

    auto pStyle = static_cast<uint8_t*>(d.pCanvas) + nOffsetStyle;
    const auto nOldStyle = *pStyle;
    const auto oldColour = Colour(d.pCanvas);

    *pStyle = static_cast<uint8_t>(nStyle);
    SetColour(d.pCanvas, colour);

    // Snap shared edges together, including the inner and outer box tiles.
    const float left = std::round(fX * d.fRatioX);
    const float top = std::round(fY * d.fRatioY);
    pDrawTileStretched(d.pCanvas, pMaterial, left, top,
        std::round((fX + fW) * d.fRatioX) - left, std::round((fY + fH) * d.fRatioY) - top);

    *pStyle = nOldStyle;
    SetColour(d.pCanvas, oldColour);
}

// The comic outline every menu box has: black texture two units proud on each side, laid first,
// as XIIIMenuAudioClientWindow frames its panel.
static constexpr auto fOutline = 2.0f;

static void Box(const Draw& d, float fX, float fY, float fW, float fH, FColour colour = White,
    int nStyle = nStyleNormal)
{
    Tile(d, d.pFondNoir, fX - fOutline, fY - fOutline, fW + fOutline * 2.0f, fH + fOutline * 2.0f,
        Black, nStyleNormal);

    Tile(d, d.pFondMenu, fX, fY, fW, fH, colour, nStyle);
}

// The interface pass nudges strings drawn over the in game objectives band left by the pillarbox.
// This page is laid out in the menu box, so it flags its own strings and skips that nudge.
static bool bOwnText = false;

export bool MongooseMenuOwnsText()
{
    return bOwnText;
}

// STY_None measures without drawing, the call execTextSize makes, so this agrees with the menus
// centring their own captions. Canvas units.
static void Measure(void* pCanvas, const char* szText, float& fW, float& fH)
{
    fW = 0.0f;
    fH = 0.0f;

    auto pFont = MenuFont(pCanvas);
    if (!pFont || !pWrappedPrint)
        return;

    auto pCurX = reinterpret_cast<float*>(static_cast<uint8_t*>(pCanvas) + nOffsetCurX);
    auto pCurY = reinterpret_cast<float*>(static_cast<uint8_t*>(pCanvas) + nOffsetCurY);
    const auto fSavedX = *pCurX;
    const auto fSavedY = *pCurY;
    // WrappedPrint includes the previous menu cursor in the measured line width.
    *pCurX = 0.0f;
    *pCurY = 0.0f;

    int nW = 0;
    int nH = 0;

    pWrappedPrint(pCanvas, nStyleNone, &nW, &nH, pFont, 0, szText);

    *pCurX = fSavedX;
    *pCurY = fSavedY;

    fW = static_cast<float>(nW);
    fH = static_cast<float>(nH);
}

// X and Y in authored 640x480 space; centring in canvas units, where the metrics are.
static void Text(const Draw& d, float fX, float fY, const char* szText, FColour colour, bool bCentre = false)
{
    auto pFont = MenuFont(d.pCanvas);
    if (!pFont || !pWrappedPrint)
        return;

    auto fLeft = fX * d.fRatioX;

    if (bCentre)
    {
        float fW = 0.0f, fH = 0.0f;
        Measure(d.pCanvas, szText, fW, fH);
        fLeft -= fW * 0.5f;
    }

    auto pCurX = reinterpret_cast<float*>(static_cast<uint8_t*>(d.pCanvas) + nOffsetCurX);
    auto pCurY = reinterpret_cast<float*>(static_cast<uint8_t*>(d.pCanvas) + nOffsetCurY);
    auto pStyle = static_cast<uint8_t*>(d.pCanvas) + nOffsetStyle;
    const auto nOldStyle = *pStyle;
    const auto oldColour = Colour(d.pCanvas);

    *pCurX = fLeft;
    *pCurY = fY * d.fRatioY;
    *pStyle = nStyleNormal;
    SetColour(d.pCanvas, colour);

    int nW = 0;
    int nH = 0;

    bOwnText = true;
    pWrappedPrint(d.pCanvas, nStyleNormal, &nW, &nH, pFont, 0, szText);
    bOwnText = false;

    *pStyle = nOldStyle;
    SetColour(d.pCanvas, oldColour);
}

// Help bar button

// Recomputed, not read: menuscale rewrites DisplayHelpBar's pixel figures live and they never
// reach script as values.
static Rect HelpBar(void* pCanvas)
{
    const auto fClipX = Read<float>(pCanvas, nOffsetClipX);
    const auto fClipY = Read<float>(pCanvas, nOffsetClipY);
    const auto fScale = fClipY / fAuthoredHeight;

    return { fBarInset * fScale, fClipY - (fBarHeight + fBarBottom) * fScale,
        fClipX - 2.0f * fBarInset * fScale, fBarHeight * fScale };
}

static constexpr auto szButtonText = "Mongoose Fix Settings";
static constexpr auto szWatermark = "Mongoose Fix " rsc_Version;

static Rect ButtonRect(void* pCanvas)
{
    const auto bar = HelpBar(pCanvas);

    float fW = 0.0f, fH = 0.0f;
    Measure(pCanvas, szButtonText, fW, fH);

    const auto fPad = bar.fH * 0.35f;
    const auto fWidth = fW + fPad * 2.0f;

    return { bar.fX + (bar.fW - fWidth) * 0.5f, bar.fY, fWidth, bar.fH };
}

static bool Inside(const Rect& r, float fX, float fY)
{
    return fX >= r.fX && fX <= r.fX + r.fW && fY >= r.fY && fY <= r.fY + r.fH;
}

// The interface updates MouseX and hit tests in its own key handler, not during its render, so
// nothing around the render stops the menu underneath following the cursor. The page swallows both
// mouse axes and tracks the pointer from the same deltas, with the sign per axis measured from one
// event each while the page is closed.
static float fOwnX = -1.0f;
static float fOwnY = -1.0f;
static float fSignX = 0.0f;
static float fSignY = 0.0f;

static void ReadMouse(void* pRoot, float& fX, float& fY)
{
    fX = -1.0f;
    fY = -1.0f;

    auto pX = Field(pRoot, "MouseX");
    auto pY = Field(pRoot, "MouseY");

    if (!pX || !pY)
        return;

    fX = static_cast<float>(*reinterpret_cast<int32_t*>(pX));
    fY = static_cast<float>(*reinterpret_cast<int32_t*>(pY));
}

static void MousePosition(void* pRoot, float& fX, float& fY)
{
    if (bPageOpen && fOwnX >= 0.0f)
    {
        fX = fOwnX;
        fY = fOwnY;
        return;
    }

    ReadMouse(pRoot, fX, fY);
}

// The page

static constexpr auto fPanelX = 40.0f;
static constexpr auto fPanelY = 20.0f;
static constexpr auto fPanelW = 560.0f;
static constexpr auto fPanelH = 440.0f;
static constexpr auto fTitleX = 200.0f;
static constexpr auto fTitleY = 2.0f;
static constexpr auto fTitleW = 240.0f;
static constexpr auto fTitleH = 30.0f;

// Row pitch and box heights are the Bot Challenge page's, the widest spaced list the game ships.
static constexpr auto fRowTop = 54.0f;
static constexpr auto fListBottom = fPanelY + fPanelH - 34.0f;
static constexpr auto fHeaderHeight = 28.0f;
static constexpr auto fSettingHeight = 38.0f;
static constexpr auto fControlY = 5.0f;
static constexpr auto fControlH = 26.0f;
static constexpr auto fTextInset = 5.0f;

static constexpr auto fHeaderX = 52.0f;
static constexpr auto fLabelX = 52.0f;
static constexpr auto fLabelW = 230.0f;
static constexpr auto fLabelTextX = 64.0f;
static constexpr auto fOnX = 372.0f;
static constexpr auto fOffX = 464.0f;
static constexpr auto fSmallW = 84.0f;
static constexpr auto fArrowLeftX = 352.0f;
static constexpr auto fValueX = 372.0f;
static constexpr auto fValueW = 176.0f;
static constexpr auto fArrowRightX = 556.0f;
static constexpr auto fArrowHitX = 344.0f;
static constexpr auto fArrowHitW = 36.0f;

// A caption for each ini section, then its settings. Headers are lines only, skipped by the focus.
struct Entry
{
    const char* szHeader;
    int nSetting;
};

static std::vector<Entry> aEntries;

static const char* CategoryName(const char* szSection)
{
    return std::strcmp(szSection, "FieldOfView") == 0 ? "Field of View" : szSection;
}

static void BuildEntries()
{
    if (!aEntries.empty())
        return;

    const char* szLast = nullptr;

    for (auto i = 0; i < nRowCount; i++)
    {
        if (aSettings[i].eKind == Kind::Gallery && GalleryCount() == 0)
            continue;
        auto category = CategoryName(aSettings[i].szSection);
        const std::string_view key = aSettings[i].szKey;
        if (key == "EnhancedModels" && !modelRender)
            continue;
        if (key == "TextureMax" || key == "TexturePack")
            category = "Textures";
        if (key == "ProfileBackground" || key == "Cutscenes")
            category = "Artwork";
        if (!szLast || std::strcmp(szLast, category) != 0)
        {
            szLast = category;
            aEntries.push_back({ szLast, -1 });
        }

        aEntries.push_back({ nullptr, i });
    }
}

static int nFocus = 0;
static int nTop = 0;

static int EntryCount()
{
    return static_cast<int>(aEntries.size());
}

static float EntryHeight(int nEntry)
{
    return aEntries[nEntry].szHeader ? fHeaderHeight : fSettingHeight;
}

static float RowY(int nRow)
{
    auto fY = fRowTop;

    for (auto i = nTop; i < nRow; i++)
        fY += EntryHeight(i);

    return fY;
}

// One past the last entry that still fits under the panel.
static int LastVisible()
{
    auto fY = fRowTop;
    auto i = nTop;

    for (; i < EntryCount(); i++)
    {
        const auto fHeight = EntryHeight(i);

        if (fY + fHeight > fListBottom)
            break;

        fY += fHeight;
    }

    return (std::max)(i, nTop + 1);
}

static Rect Authored(const Draw& d, float fX, float fY, float fW, float fH)
{
    return { fX * d.fRatioX + d.fPillarX, fY * d.fRatioY + d.fPillarY,
        fW * d.fRatioX, fH * d.fRatioY };
}

static int ClickDirection(const Draw& d, const Setting& s, float fRow, float fX, float fY)
{
    const auto fY0 = fRow + fControlY;

    if (s.eKind == Kind::Toggle)
    {
        if (Inside(Authored(d, fOnX, fY0, fSmallW, fControlH), fX, fY))
            return -1;

        return Inside(Authored(d, fOffX, fY0, fSmallW, fControlH), fX, fY) ? 1 : 0;
    }

    if (Inside(Authored(d, fArrowHitX, fY0, fArrowHitW, fControlH), fX, fY))
        return -1;

    return Inside(Authored(d, fArrowRightX - 10.0f, fY0, fArrowHitW, fControlH), fX, fY) ? 1 : 0;
}

static bool bMouseMoved = false;

// One more stop on the Options page: the keyboard reaches it off the ends of that page's grid.
static bool bButtonFocused = false;

// Arrow keys only; hover is decided fresh each frame, so a resting mouse cannot stick it on.
static bool bButtonKeyFocus = false;

// The three the menus use: MnCurseur as the highlight moves, MnValid on accept, MnAnnul on cancel.
static constexpr auto szSoundCursor = "XIIIsound.Interface.MnCurseur";
static constexpr auto szSoundAccept = "XIIIsound.Interface.MnValid";
static constexpr auto szSoundCancel = "XIIIsound.Interface.MnAnnul";

static void PlaySound(void* pCanvas, const char* szName);

// XIIIGUIBaseButton binds MouseEnter to OnActivate, so a control relights only on reactivation,
// not when the pointer crosses back. Dimming is undone by hand, so keep the control and its state.
static void* pDimmedControl = nullptr;
static auto bDimmedWasLit = false;

// XIIITextureButton::MouseEnter by hand: the flag, the onomatopoeia's zoom and the tick, none of
// which fire again for a control the page never deactivated.
static void Relight(void* pCanvas, void* pControl)
{
    SetBool(pControl, "bDisplayTex", true);
    SetBool(pControl, "bZoomIn", true);

    if (auto pZoom = Field(pControl, "zoom"))
        *reinterpret_cast<float*>(pZoom) = 0.0f;

    PlaySound(pCanvas, szSoundCursor);
}

// Relights only if the page still has the same control: the pad can move the focus with one
// dimmed, and lighting the old one back up would leave two lit.
static void Dim(void* pCanvas, void* pFocused, bool bWant)
{
    auto pControl = bWant ? pFocused : nullptr;

    if (pDimmedControl == pControl)
        return;

    if (pDimmedControl && bDimmedWasLit && pDimmedControl == pFocused)
        Relight(pCanvas, pDimmedControl);

    pDimmedControl = pControl;
    bDimmedWasLit = false;

    if (!pControl)
        return;

    if (auto pProperty = FindProperty(pControl, "bDisplayTex"))
    {
        const auto nMask = Read<uint32_t>(pProperty, nOffsetBoolBitMask);
        const auto nOffset = Read<int32_t>(pProperty, nOffsetPropertyOffset);
        bDimmedWasLit = (*reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(pControl) + nOffset) & nMask) != 0;
    }

    SetBool(pControl, "bDisplayTex", false);
}

static void DrawPage(const Draw& d, float fMouseX, float fMouseY)
{
    Box(d, fPanelX + 4, fPanelY + 4, fPanelW, fPanelH, Navy);
    Box(d, fPanelX, fPanelY, fPanelW, fPanelH, Ivory);
    Box(d, fTitleX, fTitleY, fTitleW, fTitleH, Gold);
    Text(d, fTitleX + fTitleW * 0.5f, fTitleY + fTextInset, szButtonText, Black, true);

    const auto nEnd = LastVisible();

    for (auto i = nTop; i < nEnd; i++)
    {
        const auto& entry = aEntries[i];
        const auto fY = RowY(i);

        if (entry.szHeader)
        {
            Box(d, fHeaderX, fY + 2, 536, 22, Navy);
            Text(d, fHeaderX + 10, fY + fTextInset, entry.szHeader, White);
            continue;
        }

        auto& s = aSettings[entry.nSetting];

        // Hover focuses a row, as the game's own controls do, but only once the mouse has moved:
        // a resting cursor would drag the focus back on every arrow press.
        if (bMouseMoved && Inside(Authored(d, fPanelX, fY, fPanelW, EntryHeight(i)), fMouseX, fMouseY))
            nFocus = i;

        if (i == nFocus)
            Tile(d, d.pFondNoir, fPanelX + 8.0f, fY, fPanelW - 16.0f, EntryHeight(i),
                { 255, 255, 255, 60 }, nStyleAlpha);

        const auto fRow = fY + fControlY;

        Box(d, fLabelX, fRow, fLabelW, fControlH, i == nFocus ? Gold : White);
        Text(d, fLabelTextX, fRow + fTextInset, s.szLabel, Black);

        if (s.eKind == Kind::Toggle)
        {
            const auto bOn = s.fValue != 0.0f;

            Box(d, fOnX, fRow, fSmallW, fControlH, bOn ? Gold : White);
            Text(d, fOnX + fSmallW * 0.5f, fRow + fTextInset, "On", Black, true);

            Box(d, fOffX, fRow, fSmallW, fControlH, bOn ? White : Gold);
            Text(d, fOffX + fSmallW * 0.5f, fRow + fTextInset, "Off", Black, true);
            continue;
        }

        Text(d, fArrowLeftX, fRow + fTextInset, "<", Black);
        Box(d, fValueX, fRow, fValueW, fControlH);
        if (std::strcmp(s.szKey, "HudSize") == 0)
        {
            const auto x = fValueX + 10;
            Tile(d, d.pFondNoir, x, fRow + 12, 104, 3, Black, nStyleNormal);
            Box(d, x + 104 * (s.fValue - 50) / 50 - 3, fRow + 6, 6, 14, Grey);
            Text(d, fValueX + 145, fRow + fTextInset, (FormatValue(s) + "%").c_str(), Black, true);
        }
        else
            Text(d, fValueX + fValueW * 0.5f, fRow + fTextInset, FormatValue(s).c_str(), Black, true);
        Text(d, fArrowRightX, fRow + fTextInset, ">", Black);
    }

    // Keep profile browsing uninterrupted. Compare to the active startup snapshot
    // so the reminder survives Apply, and disappears when changes are reverted.
    bool restart = false;
    for (const auto& row : aSettings)
    {
        const std::string_view key = row.szKey;
        if ((key == "MSAA" && row.fValue != MongooseFixSettings.GetInt(PREF_MSAA)) ||
            (key == "TextureMax" && row.fValue != MongooseFixSettings.GetInt(PREF_TEXTUREMAX)))
            restart = true;
    }
    const int focused = aEntries[nFocus].nSetting;
    const std::string_view key = focused >= 0 ? aSettings[focused].szKey : "";
    const char* help = "Arrows change settings, Enter applies, Esc closes";
    const char* benchmark = key == "GraphicsProfile" ? BenchmarkStatus() : nullptr;
    if (key == "GraphicsProfile")
        help = benchmark ? benchmark : "DX9: F10 in game, 6s warmup + 30s test";
    if (key == "InternalResolutionX") help = "Higher scales cost GPU time. Restart required";
    if (key == "DirectXVersion") help = "DX9 enables effects and HD. Restart required";
    if (key == "MSAA") help = "High GPU cost. Restart. Try 2x first";
    if (key == "TextureMax") help = "Generated only. 2K saves memory. Restart";
    if (key == "EnhancedModels") help = "76 character models. Live on Apply";
    if (key == "TexturePack") help = CanSwitchOverlays() ? "DX9: switch on Apply" : "Restart for texture changes";
    if (key == "AnisotropicFiltering") help = "Sharper distant detail. 4x is economical";
    if (key == "Shader" || key == "CRTGamma") help = "DX9 full screen pass. Off saves GPU time";
    if (key == "HudSize") help = "Requires HUD Scaling. Minimum is native size";
    if (focused >= 0 && std::string_view(aSettings[focused].szSection) == "Lighting")
        help = key.starts_with("Glow") ? "Extra DX9 glow. Strength 0 saves GPU time" : "DX9 colour pass. Neutral costs no extra pass";
    const auto hint = bSaveFailed ? "Save failed - Enter retries, Esc cancels" : restart && (!benchmark || bDirty)
        ? (bDirty ? "Enter to apply, then restart for MSAA or detail" : "Restart to update MSAA or texture detail")
        : help;
    Text(d, 320.0f, fPanelY + fPanelH - 24.0f, hint, Black, true);
}

static void DrawNotice(const Draw& d)
{
    static constexpr auto fNoticeX = 160.0f;
    static constexpr auto fNoticeY = 196.0f;
    static constexpr auto fNoticeW = 320.0f;
    static constexpr auto fNoticeH = 76.0f;

    Box(d, fNoticeX, fNoticeY, fNoticeW, fNoticeH);
    Text(d, fNoticeX + fNoticeW * 0.5f, fNoticeY + 14.0f, "Apply with Enter, then restart", Black, true);
    Text(d, fNoticeX + fNoticeW * 0.5f, fNoticeY + 44.0f, "Press any key to return", Grey, true);
}

// The interface draws its cursor before this page, so it would sit under the panel. The quad the
// controller drew is recorded and replayed on top, keeping the game's material, size and hot spot.
struct CursorTile
{
    void* pMaterial;
    float aArgs[8];
    float fZ;
    FPlane colour;
    FPlane fog;
    bool bValid;
};

static CursorTile cursorTile{};
static void* pCursorMaterial = nullptr;

// The interface hides its cursor while the pad is live, so the page's copy goes too.
static std::atomic<bool> bPadInput = false;

export void MongooseMenuNotePadInput(bool bPad)
{
    bPadInput = bPad;
}

// The quad's offset from the pointer, learned on any frame the mouse is not parked. Parked, only
// its corner is wrong.
static float fHotX = 0.0f;
static float fHotY = 0.0f;
static auto bHotKnown = false;

// Colour and fog come across as four floats each: the interface pass has its own FPlane and two of
// that name in one translation unit is ambiguous.
//
// The replay goes back through UCanvas::DrawTile, the call being suppressed, so it says so.
static bool bReplayingCursor = false;

export bool MongooseMenuSuppressTile(void* pMaterial)
{
    return (bPageOpen || bPadInput.load()) && !bReplayingCursor && pMaterial && pMaterial == pCursorMaterial;
}

export void MongooseMenuNoteTile(void* pMaterial, float fX, float fY, float fXL, float fYL,
    float fU, float fV, float fUL, float fVL, float fZ, const float* pColour, const float* pFog)
{
    if (!pMaterial || pMaterial != pCursorMaterial || !pColour || !pFog)
        return;

    cursorTile = { pMaterial, { fX, fY, fXL, fYL, fU, fV, fUL, fVL }, fZ,
        { pColour[0], pColour[1], pColour[2], pColour[3] },
        { pFog[0], pFog[1], pFog[2], pFog[3] }, true };
}

static void NoteHotSpot(const Draw& d, float fMouseX, float fMouseY)
{
    if (!cursorTile.bValid || fMouseX < 0.0f)
        return;

    fHotX = cursorTile.aArgs[0] - (fMouseX - d.fPillarX);
    fHotY = cursorTile.aArgs[1] - (fMouseY - d.fPillarY);
    bHotKnown = true;
}

static void DrawCursor(const Draw& d, float fMouseX, float fMouseY)
{
    if (!cursorTile.bValid || !bHotKnown || !pCanvasDrawTile || fMouseX < 0.0f || bPadInput.load())
        return;

    const auto& t = cursorTile;

    bReplayingCursor = true;

    pCanvasDrawTile(d.pCanvas, t.pMaterial, fMouseX - d.fPillarX + fHotX, fMouseY - d.fPillarY + fHotY,
        t.aArgs[2], t.aArgs[3], t.aArgs[4], t.aArgs[5], t.aArgs[6], t.aArgs[7], t.fZ, t.colour, t.fog);

    bReplayingCursor = false;
}

static Draw lastDraw{};
#include "gallery.inl"

static Setting* pDrag = nullptr;

static void DragHud(const Draw& d, float x)
{
    const auto bar = Authored(d, fValueX + 10, 0, 104, 3);
    if (bar.fW <= 0)
        return;
    const auto value = 50.0f + 5.0f * std::round(10.0f * std::clamp((x - bar.fX) / bar.fW, 0.0f, 1.0f));
    if (value != pDrag->fValue)
    {
        pDrag->fValue = value;
        pDrag->bChanged = bDirty = true;
    }
}

static bool ClickPage(const Draw& d, float fX, float fY)
{

    for (auto i = nTop; i < LastVisible(); i++)
    {
        const auto& entry = aEntries[i];

        if (entry.szHeader)
            continue;

        const auto fRow = RowY(i);

        if (!Inside(Authored(d, fPanelX, fRow, fPanelW, EntryHeight(i)), fX, fY))
            continue;

        nFocus = i;

        auto& s = aSettings[entry.nSetting];
        if (s.eKind == Kind::Gallery)
        {
            OpenGallery(s, false);
            return true;
        }
        if (std::strcmp(s.szKey, "HudSize") == 0 &&
            Inside(Authored(d, fValueX, fRow + fControlY, 124, fControlH), fX, fY))
        {
            pDrag = &s;
            DragHud(d, fX);
            return true;
        }
        const auto nDirection = ClickDirection(d, s, fRow, fX, fY);

        if (nDirection == 0)
            return false;

        Step(s, nDirection);
        bDirty = true;
        return true;
    }

    return false;
}

// The tick the menus play as the highlight moves. AActor::PlayMenu is native final, so it is
// called as its exec does, arguments already resolved.
//
//   AActor::GetLevel   actor  +0x80
//   AActor::execPlayMenu      level +0x40, then +0x50 is the subsystem, whose vtable slot 0xA0 is
//                             PlayMenu(Actor, Actor, Sound, Type) with Type 32 for a menu sound.
static constexpr auto nOffsetActorLevel = 0x80;
static constexpr auto nOffsetLevelOwner = 0x40;
static constexpr auto nOffsetLevelAudio = 0x50;
static constexpr auto nAudioPlayMenuSlot = 0xA0 / sizeof(void*);
static constexpr auto nSoundTypeMenu = 32;

static void* const pAnyPackage = reinterpret_cast<void*>(static_cast<intptr_t>(-1));

static void* FindSound(const char* szName)
{
    static std::map<std::string, void*> aSounds;

    auto it = aSounds.find(szName);
    if (it != aSounds.end())
        return it->second;

    auto pSound = pStaticFindObject ? pStaticFindObject(nullptr, pAnyPackage, szName, 0) : nullptr;

    aSounds.emplace(szName, pSound);
    return pSound;
}

static void PlaySound(void* pCanvas, const char* szName)
{
    auto pSound = FindSound(szName);

    auto pViewport = pCanvas ? Read<void*>(pCanvas, nOffsetViewport) : nullptr;
    auto pField = pViewport ? Field(pViewport, "Actor") : nullptr;
    auto pActor = pField ? *reinterpret_cast<void**>(pField) : nullptr;

    if (!pSound || !pActor)
        return;

    auto pLevel = Read<void*>(pActor, nOffsetActorLevel);
    auto pOwner = pLevel ? Read<void*>(pLevel, nOffsetLevelOwner) : nullptr;
    auto pAudio = pOwner ? Read<void*>(pOwner, nOffsetLevelAudio) : nullptr;

    if (!pAudio)
        return;

    auto ppVtable = *reinterpret_cast<void***>(pAudio);
    reinterpret_cast<PlayMenuSound_t>(ppVtable[nAudioPlayMenuSlot])(pAudio, pActor, pActor, pSound,
        nSoundTypeMenu);
}

// Frame entry points

// What the last frame saw, so a key event hit tests the same geometry.
static Rect lastButton{};
// Both the Options page and the pause menu carry the caption. The pause menu is a plain vertical
// list, not a grid, so Down reaches the caption only off its genuine bottom.
static bool bOnPause = false;
static bool bOnHost = false;

static Draw MakeDraw(void* pCanvas, void* pRoot)
{
    Draw d{};
    d.pCanvas = pCanvas;

    const auto fClipX = Read<float>(pCanvas, nOffsetClipX);
    const auto fClipY = Read<float>(pCanvas, nOffsetClipY);

    d.fRatioX = fClipX / fAuthoredWidth;
    d.fRatioY = fClipY / fAuthoredHeight;

    if (auto pViewport = Read<void*>(pCanvas, nOffsetViewport))
    {
        const auto fScreenX = static_cast<float>(Read<int32_t>(pViewport, nOffsetViewportSizeX));
        const auto fScreenY = static_cast<float>(Read<int32_t>(pViewport, nOffsetViewportSizeY));

        d.fPillarX = (std::max)((fScreenX - fClipX) * 0.5f, 0.0f);
        d.fPillarY = (std::max)((fScreenY - fClipY) * 0.5f, 0.0f);

        fScreenW = fScreenX;
        fScreenH = fScreenY;
    }

    ReadOutputSize();

    if (auto pField = Field(pRoot, "FondMenu"))
        d.pFondMenu = *reinterpret_cast<void**>(pField);

    if (auto pField = Field(pRoot, "tFondNoir"))
        d.pFondNoir = *reinterpret_cast<void**>(pField);

    if (auto pField = Field(pRoot, "MouseCursors"))
    {
        auto ppCursors = *reinterpret_cast<void***>(pField);
        pCursorMaterial = ppCursors ? ppCursors[0] : nullptr;
    }

    return d;
}

static std::string NativeProfile();
#include "journey_engine.inl"
#include "journey_ui.inl"
#include "campaign.inl"

using DossierCard = StoryProgress::Card;
static DossierCard dossier = DossierCard::Closed;

#include "profile_delete.inl"

static bool CanRenameProfile(void* root)
{
    return ProfileDelete::pending.empty() && !ProfileDelete::Editing(root) &&
        !jSelectedProfile.empty() && !ProfileDelete::Removed(jSelectedProfile) &&
        SelectedProfile(root) == jSelectedProfile;
}

static int StoryMap(void* page)
{
    auto field = Field(page, "NbMap");
    return field ? Read<int>(field, 0) : -1;
}

// Limit the native animation before Paint chooses its case. Timer and
// InternalOnKeyEvent both advance ImageNb, including when skipping panels.
export void MongooseStoryProgress(void* canvas)
{
    auto page = MenuPage(RootWindow(canvas));
    const int number = IsA(page, "XIIIMenuStory3") ? 3 :
                       IsA(page, "XIIIMenuStory4") ? 4 : 0;
    if (!number) return;
    auto step = static_cast<int*>(Field(page, "ImageNb"));
    if (!step) return;
    const int native = StoryMap(page);
    const int map = StoryProgress::storyMap(native, CurrentStoryChapter());
    // Keep the native timer and Enter handler on the same transient page map.
    if (map != native) *static_cast<int*>(Field(page, "NbMap")) = map;
    const int last = StoryProgress::lastStep(number, map);
    static int previousPage = 0, previousMap = -1;
    if (previousPage != number || previousMap != map)
    {
        LogInfo("Story: page={} native={} map={} limit={}", number, native, map, last);
        previousPage = number;
        previousMap = map;
    }
    if (last >= 0 && *step >= last)
    {
        *step = last;
        SetBool(page, "bPageShowNext", false);
    }
}

static bool OnBoard(const char* page)
{
    return !std::strcmp(page, "XIIIMenuConspiracy");
}

static DossierCard BoardHit(const Draw& d, float x, float y)
{
    if (d.fRatioX <= 0 || d.fRatioY <= 0) return DossierCard::Closed;
    return StoryProgress::hit((x-d.fPillarX)/d.fRatioX, y/d.fRatioY);
}

// Paint uses tBackGround. tHighlight already contains the identities of
// locked slots. Never consult it for access, even on keyboard activation.
static DossierCard Revealed(void* page, DossierCard card)
{
    const int i = StoryProgress::index(card);
    if (!page || i < 0 || i >= StoryProgress::count || !pGetName) return DossierCard::Closed;
    auto images = Field(page, "tBackGround");
    auto image = images ? Read<void*>(images, i*sizeof(void*)) : nullptr;
    auto name = image ? pGetName(image) : nullptr;
    if (name && i == 0 && !_stricmp(name, StoryProgress::veiled.portrait))
        return DossierCard::VeiledI;
    return name && !_stricmp(name, StoryProgress::files[i].portrait) ? StoryProgress::at(i) : DossierCard::Closed;
}

static DossierCard FocusCard(void* page, void* root)
{
    auto buttons = page ? Field(page, "DocXButton") : nullptr;
    auto focus = buttons ? FocusedControl(root) : nullptr;
    if (focus)
        for (int i=0; i<StoryProgress::count; ++i)
            if (focus == Read<void*>(buttons, i*sizeof(void*))) return StoryProgress::at(i);
    return DossierCard::Closed;
}

static bool OnClose(const Draw& d, float x, float y)
{
    return Inside(Authored(d, 90, 317, 150, 25), x, y);
}

// Keep the native combo's bounds, focus and input handling. Paint the two
// available directions like the other comic controls on the 640x480 page.
static void ProfileArrows(const Draw& d, void* root, float mouseX, float mouseY)
{
    auto field = Field(MenuPage(root), "ProfileCombo");
    auto combo = field ? Read<void*>(field, 0) : nullptr;
    if (!IsA(combo, "XIIIComboControl")) return;
    auto items = Field(combo, "Items");
    auto index = Field(combo, "Index");
    if (!items || !index) return;
    const int count = Read<int>(items, 4), selected = Read<int>(index, 0);
    if (count < 2 || selected < 0 || selected >= count) return;
    auto arrow = [&](float x, const char* symbol) {
        const bool hot = Inside(Authored(d, x, 201, 20, 30), mouseX, mouseY);
        Box(d, x, 201, 20, 30, hot ? Gold : White);
        Text(d, x + 10, 207, symbol, Black, true);
    };
    if (selected > 0) arrow(283, "<");
    if (selected + 1 < count) arrow(496, ">");
}

export void MongooseMenuDraw(void* pCanvas)
{
    if (!pCanvas || !pDrawTileStretched)
        return;

    auto pRoot = RootWindow(pCanvas);

    if (!pRoot)
        return;

    const auto szPage = ActivePageName(pRoot);
    if (std::strcmp(szPage, "XIIIMenuSelectProfile")) ProfileDelete::pending.clear();
    if (!OnBoard(szPage)) dossier = DossierCard::Closed;
    TrackCampaign(pCanvas,pRoot,!std::strcmp(szPage,"XIIIMenuSelectProfile"));

    BuildEntries();

    const auto d = MakeDraw(pCanvas, pRoot);

    if (d.fRatioX <= 0.0f || d.fRatioY <= 0.0f)
        return;

    lastDraw = d;
    JTick(pCanvas, pRoot);
    onProfile = MongooseFixSettings.GetInt(PREF_TEXTUREPACK) == 2 && GalleryCount() > 0 &&
        std::strcmp(szPage, "XIIIMenuSelectProfile") == 0 && !ProfileDelete::Editing(pRoot);
    bOnPause = std::strcmp(szPage, "XIIIMenuInGame") == 0;
    // The pause menu carries the settings as a list entry now (KA-30).
    bOnHost = std::strcmp(szPage, "XIIIMenuOptions") == 0;

    float fMouseX = -1.0f, fMouseY = -1.0f;
    MousePosition(pRoot, fMouseX, fMouseY);

    static auto fWasX = -1.0f;
    static auto fWasY = -1.0f;
    bMouseMoved = !bPadInput && (fMouseX != fWasX || fMouseY != fWasY);
    fWasX = fMouseX;
    fWasY = fMouseY;

    if (!bPageOpen && !bPadInput)
        NoteHotSpot(d, fMouseX, fMouseY);

    // v2.4 pages, menu entries and notifications.
    {
        auto viewport = Read<void*>(pCanvas, nOffsetViewport);
        auto level = JGet<void*>(JGet<void*>(viewport, "Actor"), "Level");
        if (JMainVisible(szPage) && jPage == JPage::None) {
            if (js.openSelection) { js.openSelection = false; jFromPause = false; JOpen(JPage::Locations); }
            if (js.pendingContinue) {
                js.pendingContinue = false;
                uint32_t ok = 0, force = 0;
                JCall(pRoot, "LoadAtCheckpoint", {{"ForceLoadAtMapStart", &force, 4}}, &ok, 4);
            }
        }
        if (jPage != JPage::None && !bPageOpen) {
            if (bMouseMoved) JourneyKey(pCanvas, 0, fMouseX, fMouseY, true);
            JourneyDrawPage(d);
            JDrawNotices(d, level);
            if (*szPage) DrawCursor(d, fMouseX, fMouseY);
            return;
        }
        JDrawNotices(d, level);
        if (bOnPause && !bPageOpen) {
            JDrawPause(d, pRoot, fMouseX, fMouseY);
            DrawCursor(d, fMouseX, fMouseY);
            return;
        }
        if (JMainVisible(szPage) && !bPageOpen) JDrawMain(d, fMouseX, fMouseY);
        if (!std::strcmp(szPage, "XIIIMenuSelectProfile") && !bPageOpen && CanRenameProfile(pRoot))
            JDrawProfile(d, fMouseX, fMouseY);
    }

    static auto nLastFocus = -1;

    if (bPageOpen && nFocus != nLastFocus)
    {
        if (nLastFocus >= 0)
            PlaySound(pCanvas, szSoundCursor);

        nLastFocus = nFocus;
    }
    else if (!bPageOpen)
    {
        nLastFocus = -1;
    }

    if (bPageOpen)
    {
        if (galleryRow)
            DrawGallery(d, fMouseX, fMouseY);
        else
            DrawPage(d, fMouseX, fMouseY);

        if (bRestartNotice)
            DrawNotice(d);

        DrawCursor(d, fMouseX, fMouseY);
        return;
    }

    if (std::strcmp(szPage, "XIIIMenuStory4") == 0)
    {
        auto page = MenuPage(pRoot);
        auto step = static_cast<int*>(Field(page, "ImageNb"));
        if (StoryMap(page) >= 14 && step && *step >= 0)
        {
            Box(d, 210, 282, 116, 22, Black);
            Box(d, 211, 283, 114, 20, White);
            Text(d, 268, 284, "Dr. Johansson", Black, true);
        }
        return;
    }

    if (OnBoard(szPage))
    {
        auto page = MenuPage(pRoot);
        const int map = StoryMap(page);
        dossier = Revealed(page, dossier);
        if (dossier != DossierCard::Closed)
        {
            Box(d, 22, 185, 292, 174, Black);
            Box(d, 19, 182, 290, 172, Navy);
            Box(d, 22, 185, 284, 166, Ivory);
            Box(d, 22, 185, 284, 27, Gold);
            const bool original = dossier == DossierCard::XIII && !StoryProgress::replacementKnown(map);
            const auto& file = dossier == DossierCard::VeiledI ? StoryProgress::veiled :
                StoryProgress::files[StoryProgress::index(dossier)];
            Text(d, 164, 190, file.title, Black, true);
            if (!original)
            {
                Text(d, 34, 222, file.name, Navy);
                Text(d, 34, 246, file.first, Black);
                Text(d, 34, 267, file.second, Black);
                Text(d, 34, 288, file.third, Black);
            }
            else
            {
                Text(d, 34, 222, "Identity unknown", Navy);
                Text(d, 34, 246, "Found on Brighton Beach.", Black);
                Text(d, 34, 267, "No memory of his past.", Black);
                Text(d, 34, 288, "One clue: a tattoo of XIII.", Black);
            }
            Box(d, 90, 317, 150, 25, OnClose(d, fMouseX, fMouseY) ? Gold : White);
            Text(d, 165, 321, "Close [Esc]", Black, true);
            // Keep the native card underneath if the optional HD artwork is missing.
            if (original && fScreenW > 0 && fScreenH > 0)
                GalleryPreview(OnClose(d, fMouseX, fMouseY) ? DossierHover : DossierNormal,
                    {(19*d.fRatioX+d.fPillarX)/fScreenW, (182*d.fRatioY+d.fPillarY)/fScreenH,
                     290*d.fRatioX/fScreenW, 172*d.fRatioY/fScreenH,
                     bPadInput ? -1.0f : fMouseX/fScreenW, fMouseY/fScreenH});
            DrawCursor(d, fMouseX, fMouseY);
        }
        else
        {
            const auto hover = Revealed(page, BoardHit(d, fMouseX, fMouseY));
            if (hover != DossierCard::Closed)
                Text(d, 94, 210, StoryProgress::files[StoryProgress::index(hover)].hint, Navy, true);
        }
        return;
    }

    const auto bar = HelpBar(pCanvas);

    // The name editor uses the left of the bar for its native Back hint.
    if (std::strcmp(szPage, "XIIIMenuSelectProfile") == 0)
    {
        if (ProfileDelete::Editing(pRoot)) return;
        ProfileArrows(d, pRoot, fMouseX, fMouseY);
        ProfileDelete::Paint(d, pRoot, fMouseX, fMouseY);
        if (onProfile && !ProfileDelete::Removed(SelectedProfile(pRoot)))
        {
            const bool hot = Inside(Authored(d, 242, 445, 156, 26), fMouseX, fMouseY);
            Box(d, 242, 445, 156, 26, hot ? Grey : White);
            Text(d, 320, 448, "Background [B]", Black, true);
        }
        Text(d, bar.fX / d.fRatioX, (bar.fY + bar.fH * 0.25f) / d.fRatioY, szWatermark, Grey);
        // Replay the native pointer above every custom profile control.
        DrawCursor(d, fMouseX, fMouseY);
        return;
    }

    if (!bOnHost)
        return;

    // The in-game pause window leaves the top comic strip free. Use the full
    // viewport width, including the wings outside the centered 4:3 canvas.
    if (bOnPause && MongooseFixSettings.GetInt(PREF_TEXTUREPACK) == 2 && GalleryCount() && fScreenW > 0 && fScreenH > 0)
        GalleryPreview(PauseBanner, {0, 0, 1, (116.0f*d.fRatioY + d.fPillarY)/fScreenH,
            bPadInput ? -1.0f : fMouseX/fScreenW, fMouseY/fScreenH});

    lastButton = ButtonRect(pCanvas);

    if (lastButton.fW <= bar.fH)
        return;

    const auto bHover = !bPadInput && Inside(lastButton, fMouseX - d.fPillarX, fMouseY - d.fPillarY);

    if (bMouseMoved)
        bButtonKeyFocus = false;

    if (bHover && !bButtonFocused)
        PlaySound(d.pCanvas, szSoundCursor);

    bButtonFocused = bHover || bButtonKeyFocus;

    // Every frame, not just on focus: the page keeps its control lit through SetFocus, so the
    // pointer leaving is not enough to put it out.
    Dim(d.pCanvas, FocusedControl(pRoot), bButtonFocused);

    Box(d, lastButton.fX / d.fRatioX, lastButton.fY / d.fRatioY,
        lastButton.fW / d.fRatioX, lastButton.fH / d.fRatioY, bButtonFocused ? Grey : White);

    Text(d, (lastButton.fX + lastButton.fW * 0.5f) / d.fRatioX,
        (lastButton.fY + lastButton.fH * 0.25f) / d.fRatioY, szButtonText,
        Black, true);

    // The caption is drawn after the interface's cursor, so the cursor goes back on top.
    DrawCursor(d, fMouseX, fMouseY);
}

static void FollowFocus(int nStep)
{
    // Headers are lines, not stops.
    for (auto i = 0; i < EntryCount(); i++)
    {
        nFocus = std::clamp(nFocus, 0, EntryCount() - 1);

        if (!aEntries[nFocus].szHeader)
            break;

        nFocus += nStep;

        if (nFocus < 0 || nFocus >= EntryCount())
            nFocus -= nStep * 2;
    }

    nFocus = std::clamp(nFocus, 0, EntryCount() - 1);

    // One line of context above the focus so its category caption stays visible.
    nTop = (std::min)(nTop, (std::max)(0, nFocus - 1));

    while (nFocus >= LastVisible() && nTop < EntryCount() - 1)
        nTop++;
}

// IK_MouseX and IK_MouseY, the pair Interactions.uc numbers 0xE4 and 0xE5.
static constexpr auto nMouseAxisX = 0xE4;
static constexpr auto nMouseAxisY = 0xE5;

static bool IsMouseAxis(int nKey)
{
    return nKey == nMouseAxisX || nKey == nMouseAxisY;
}

// True swallows the key. Codes are the ones XIDInterf tests for: 0x01 left mouse, 0x0D enter,
// 0x1B escape, 0x08 backspace, 0x25 to 0x28 the arrows, 0xEC and 0xED the wheel.
static void OpenSettingsPage(void* pRoot)
{
    LoadValues();
    nFocus = 0;
    nTop = 0;
    FollowFocus(1);
    ReadMouse(pRoot, fOwnX, fOwnY);
    bPageOpen = true;
}

static bool HandleKey(void* pCanvas, int nKey, int nAction, float fDelta)
{
    static constexpr auto nPress = 1;
    static constexpr auto nHold = 2;
    static constexpr auto nWheelUp = 0xEC;
    static constexpr auto nWheelDown = 0xED;

    // Only the arrows repeat; a held Accept or Cancel would fire over and over.
    const auto bRepeats = nKey == 0x25 || nKey == 0x26 || nKey == 0x27 || nKey == 0x28;

    auto pRoot = pCanvas ? RootWindow(pCanvas) : nullptr;

    if (!bPageOpen && jPage == JPage::None && pRoot && !IsMouseAxis(nKey) &&
        !std::strcmp(ActivePageName(pRoot), "XIIIMenuSelectProfile") &&
        ProfileDelete::Key(pRoot, nKey, nAction == nPress))
        return true;

    if (!bPageOpen && pRoot && !IsMouseAxis(nKey) && OnBoard(ActivePageName(pRoot)))
    {
        float x = -1, y = -1;
        if (nKey == 1) MousePosition(pRoot, x, y);
        if (dossier != DossierCard::Closed)
        {
            if (nAction == nPress && (nKey == 0x1B || nKey == 0x08 || nKey == 0x58 || nKey == 0x4B ||
                nKey == 'M' || nKey == 'J' ||
                nKey == 0x0D || (nKey == 1 && OnClose(lastDraw, x, y))))
                dossier = DossierCard::Closed;
            return true;
        }
        auto page = MenuPage(pRoot);
        const auto requested = nKey == 1 ? BoardHit(lastDraw, x, y) :
            nKey == 13 ? FocusCard(page, pRoot) : StoryProgress::shortcut(nKey);
        const auto choice = Revealed(page, requested);
        if (choice != DossierCard::Closed)
        {
            if (nAction == nPress) dossier = choice;
            return true;
        }
    }

    // v2.4 pages take every key while open; the pause list, the main menu
    // entries and the profile rename take theirs.
    if (!bPageOpen && pRoot)
    {
        const char* szActive = ActivePageName(pRoot);
        float mx = -1, my = -1;
        MousePosition(pRoot, mx, my);
        if (jPage != JPage::None)
        {
            // In game, without a menu, the camera must not turn under the page.
            if (IsMouseAxis(nKey))
                return !*szActive;
            if (nAction == nPress || (bRepeats && nAction == nHold))
                JourneyKey(pCanvas, nKey, mx, my, false);
            return true;
        }
        if (nAction == nPress && !IsMouseAxis(nKey))
        {
            if (!std::strcmp(szActive, "XIIIMenuInGame") && JPauseKey(pCanvas, pRoot, nKey, mx, my))
                return true;
            if (JMainVisible(szActive) && JMainKey(pCanvas, pRoot, nKey, mx, my))
                return true;
            if (!std::strcmp(szActive, "XIIIMenuSelectProfile") && CanRenameProfile(pRoot) &&
                JProfileKey(pCanvas, nKey, mx, my))
                return true;
        }
    }

    if (nKey == 1 && nAction != nHold)
        pDrag = nullptr;
    if (bPageOpen && IsMouseAxis(nKey))
    {
        const auto fSign = nKey == nMouseAxisX ? fSignX : fSignY;
        auto& fOwn = nKey == nMouseAxisX ? fOwnX : fOwnY;
        const auto fLimit = nKey == nMouseAxisX ? fScreenW : fScreenH;

        if (fOwn >= 0.0f && fSign != 0.0f)
            fOwn = std::clamp(fOwn + fDelta * fSign, 0.0f, (std::max)(fLimit - 1.0f, 0.0f));

        if (pDrag && fOwnX >= 0)
            DragHud(lastDraw, fOwnX);
        return true;
    }

    if (nAction != nPress && !(bRepeats && nAction == nHold))
    {
        if (!bPageOpen)
            return false;

        if (galleryRow)
        {
            if (nKey == nWheelUp || nKey == nWheelDown)
                return GalleryKey(nKey == nWheelUp ? 0x21 : 0x22, 0, 0);
            return nKey == 1 || nKey == 0x0D || nKey == 0x1B || nKey == 0x08;
        }
        if (bRestartNotice)
            return true;

        if (nKey == nWheelUp || nKey == nWheelDown)
        {
            const auto nStep = nKey == nWheelUp ? -1 : 1;
            nFocus += nStep;
            FollowFocus(nStep);
            return true;
        }

        return nKey == 0x01;
    }

    float fMouseX = -1.0f, fMouseY = -1.0f;
    if (pRoot)
        MousePosition(pRoot, fMouseX, fMouseY);

    const auto fCanvasX = fMouseX - lastDraw.fPillarX;
    const auto fCanvasY = fMouseY - lastDraw.fPillarY;

    if (galleryRow)
        return GalleryKey(nKey, fMouseX, fMouseY);
    if (!bPageOpen && onProfile && (nKey == 0x42 ||
        (nKey == 1 && Inside(Authored(lastDraw, 242, 445, 156, 26), fMouseX, fMouseY))))
    {
        LoadValues();
        ReadMouse(pRoot, fOwnX, fOwnY);
        for (auto& row : aSettings)
            if (row.eKind == Kind::Gallery)
                OpenGallery(row, true);
        return true;
    }
    if (!bPageOpen)
    {
        // Options control order: 0 is the parental lock across the top, 1 to 3 the row under it,
        // so up off the top and down off the bottom both land on the caption.
        if (bOnHost && !bButtonFocused && (nKey == 0x26 || nKey == 0x28))
        {
            const auto position = FocusPosition(pRoot);
            const auto bOffTheEnd = bOnPause ? position == Focus::Bottom : position != Focus::Top;

            if ((nKey == 0x26 && position == Focus::Top) || (nKey == 0x28 && bOffTheEnd))
            {
                bButtonFocused = true;
                bButtonKeyFocus = true;
                PlaySound(pCanvas, szSoundCursor);
                return true;
            }
        }

        if (bOnHost && bButtonFocused)
        {
            // Off the caption, and the page's grid takes the key from where it left off.
            if (nKey == 0x26 || nKey == 0x28)
            {
                bButtonFocused = false;
                bButtonKeyFocus = false;
                Dim(pCanvas, pRoot ? FocusedControl(pRoot) : nullptr, false);
                PlaySound(pCanvas, szSoundCursor);
                return true;
            }

            if (nKey != 0x0D && nKey != 0x01)
                return false;
        }
        else if (nKey != 0x01 || !bOnHost || !Inside(lastButton, fCanvasX, fCanvasY))
        {
            return false;
        }

        bButtonFocused = false;
        bButtonKeyFocus = false;
        Dim(pCanvas, pRoot ? FocusedControl(pRoot) : nullptr, false);
        PlaySound(pCanvas, szSoundAccept);
        LoadValues();
        nFocus = 0;
        nTop = 0;
        FollowFocus(1);
        ReadMouse(pRoot, fOwnX, fOwnY);
        bPageOpen = true;
        return true;
    }

    if (bRestartNotice)
    {
        bRestartNotice = false;
        PlaySound(pCanvas, szSoundAccept);
        return true;
    }

    switch (nKey)
    {
    // Enter and the pad's A keep the changes, Escape and B throw them away, as the game's other
    // option pages do.
    case 0x0D:
        if (SaveValues())
            PlaySound(pCanvas, szSoundAccept);
        return true;
    case 0x1B:
    case 0x08:
        bDirty = false;
        LoadValues();
        PlaySound(pCanvas, szSoundCancel);
        pDrag = nullptr;
        bPageOpen = false;
        return true;
    case 0x26:
        nFocus--;
        FollowFocus(-1);
        return true;
    case 0x28:
        nFocus++;
        FollowFocus(1);
        return true;
    case 0x25:
    case 0x27:
        if (!aEntries[nFocus].szHeader)
        {
            auto& s = aSettings[aEntries[nFocus].nSetting];
            if (s.eKind == Kind::Gallery)
            {
                OpenGallery(s, false);
                return true;
            }
            Step(s, nKey == 0x25 ? -1 : 1);
            PlaySound(pCanvas, szSoundCursor);
            bDirty = true;
        }
        return true;
    case 0x01:
        if (ClickPage(lastDraw, fMouseX, fMouseY))
            PlaySound(pCanvas, szSoundCursor);

        return true;
    default:
        // Anything else carries on: a pad button is still a Joy key here, and controller.ixx can
        // only turn it into its keyboard equivalent further down while the key is travelling.
        return false;
    }
}

// The pad never reaches MasterProcessKeyEvent: controller.ixx turns a button into its keyboard
// equivalent, hands it to UGUIController::NativeKeyEvent, and offers it here first.
export bool MongooseMenuPadKey(int nKey, int nAction)
{
    return lastDraw.pCanvas && HandleKey(lastDraw.pCanvas, nKey, nAction, 0.0f);
}

static int __fastcall KeyEvent(void* pMaster, void*, int nKey, int nAction, float fDelta, void* pViewport)
{
    static constexpr auto nOffsetViewportCanvas = 0x68;

    auto pCanvas = pViewport ? Read<void*>(pViewport, nOffsetViewportCanvas) : nullptr;

    if (pCanvas && HandleKey(pCanvas, nKey, nAction, fDelta))
        return 1;

    // One event per axis gives the sign the controller applies.
    const auto bCalibrate = pCanvas && IsMouseAxis(nKey) && fDelta != 0.0f
        && (nKey == nMouseAxisX ? fSignX : fSignY) == 0.0f;

    auto pRoot = bCalibrate ? RootWindow(pCanvas) : nullptr;

    float fWasX = -1.0f, fWasY = -1.0f;
    if (pRoot)
        ReadMouse(pRoot, fWasX, fWasY);

    const auto nResult = shKeyEvent.thiscall<int>(pMaster, nKey, nAction, fDelta, pViewport);

    if (pRoot && fWasX >= 0.0f)
    {
        float fNowX = 0.0f, fNowY = 0.0f;
        ReadMouse(pRoot, fNowX, fNowY);

        const auto fMoved = nKey == nMouseAxisX ? fNowX - fWasX : fNowY - fWasY;

        if (fMoved != 0.0f)
        {
            auto& fSign = nKey == nMouseAxisX ? fSignX : fSignY;
            fSign = fMoved / fDelta > 0.0f ? 1.0f : -1.0f;
        }
    }

    return nResult;
}

static void Init()
{
    auto hCore = GetModuleHandleW(L"Core.dll");
    auto hEngine = GetModuleHandleW(L"Engine.dll");

    if (!hCore || !hEngine)
        return;

    const bool objects = InitMenuObjects(hCore);
    pWrappedPrint = reinterpret_cast<WrappedPrint_t>(GetProcAddress(hEngine, "?WrappedPrint@UCanvas@@AAAXW4ERenderStyle@@AAH1PAVUFont@@HPBD@Z"));
    pDrawTileStretched = reinterpret_cast<DrawTileStretched_t>(GetProcAddress(hEngine, "?DrawTileStretched@UCanvas@@UAEXPAVUMaterial@@MMMM@Z"));
    pCanvasDrawTile = reinterpret_cast<DrawTile_t>(GetProcAddress(hEngine, "?DrawTile@UCanvas@@UAEXPAVUMaterial@@MMMMMMMMMVFPlane@@1@Z"));
    pStaticFindObject = reinterpret_cast<StaticFindObject_t>(GetProcAddress(hCore, "?StaticFindObject@UObject@@SAPAV1@PAVUClass@@PAV1@PBDH@Z"));

    auto pKeyEvent = GetProcAddress(hEngine, "?MasterProcessKeyEvent@UInteractionMaster@@QAEHW4EInputKey@@W4EInputAction@@MPAVUViewport@@@Z");

    if (!objects || !pWrappedPrint || !pDrawTileStretched || !pKeyEvent)
    {
        pDrawTileStretched = nullptr;
        return;
    }

    InitModels(hCore, hEngine);
    JInitEngine();
    shKeyEvent = safetyhook::create_inline(pKeyEvent, KeyEvent);

    if (!shKeyEvent)
    {
        pDrawTileStretched = nullptr;
        return;
    }

    LoadValues();
}

class MongooseMenu
{
public:
    MongooseMenu()
    {
        MongooseFix::onEngineInitEvent() += []() { Init(); };
    }
} MongooseMenu;
