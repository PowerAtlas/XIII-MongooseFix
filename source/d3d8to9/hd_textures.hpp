#pragma once
#include <functional>
#include "profile_store.hpp"

#include <cstdint>
#include <string>

struct IDirect3DTexture9;
struct IDirect3DDevice9;

// HD texture replacement by content: a texture the game uploads is identified by a hash of its first
// level, and when <folder>\<hash>.dds exists that file is drawn in its place. The game keeps its own
// copy, sizes and texture coordinates (Direct3D's are 0..1 whatever the size), so a 4x replacement of a
// HUD icon, a font page or a sprite is drawn at exactly the same place and size, only sharper. That is
// what replacing the texture inside its package cannot do: there the size is read by script and by the
// font and sprite code.
//
// Hash: 64 bit FNV-1a over the width and height (u32 little endian each) and then the level 0 rows as
// stored, without row padding (DXT: rows of 4x4 blocks). For DXT textures these are the package's bytes.

using HDTexturesLogFn = void (*)(const char *szMessage);

// An empty folder turns replacement off. bLogUploads writes every hashed upload to the log.
void HDTexturesConfigure(const std::wstring &folder, bool bLogUploads, HDTexturesLogFn pLog, UINT textureMax);

// Wrappers keep only a content key. Cached GPU resources may be evicted at any bind.
uint64_t HDTexturesOnUpload(IDirect3DTexture9 *pTexture, const void *pBits, int nPitch);
void ReleaseTextureCaches(IDirect3DDevice9 *device);

size_t HDTexturesIndexed();

// Opt-in frame and texture cache diagnostics for the D3D9 wrapper.
void RecordPresent(IDirect3DDevice9 *device, HRESULT result);
void BenchmarkSettings(bool limited, bool economy);
const char *BenchmarkStatus();
void ProbeScene(IDirect3DDevice9 *device);

// Generated DDS use a bounded, on-demand cache. Wrappers keep only a content key.
void SetTextureMode(int choice, bool independent);
size_t IndexGenerated(const std::wstring &folder);
HRESULT BindReplacement(IDirect3DDevice9 *device, DWORD stage, uint64_t key, IDirect3DTexture9 *original);

// Profile artwork is selected independently from world textures. Entries are
// numbered in display order, zero keeps the game's original (or HD) artwork.
inline constexpr int PauseBanner = -10;
inline constexpr int DossierNormal = -20;
inline constexpr int DossierHover = -21;
// Normalised screen rectangle plus cursor position for one gallery thumbnail.
struct GalleryPreviewArea { float x, y, w, h, mouseX, mouseY; };
void ConfigureGallery(const std::wstring &system);
int GalleryCount();
const char *GalleryTitle(int index);
void GalleryPreview(int index, const GalleryPreviewArea &area);
void PresentGallery(IDirect3DDevice9 *device);

CampaignStep CampaignFrame(const char* map, const char* profile, bool selecting, bool replay);
// v2.4 profile record of the active profile (MF2) and its native save path.
const ProfileStore::Progress& JourneyRecord();
std::filesystem::path JourneySave();
bool JourneyEdit(const std::function<void(ProfileStore::Progress&)>& change);
bool JourneyRename(const std::string& from, const std::string& to, std::string& error);
bool GalleryUnlocked(int id);
int CurrentStoryChapter();
bool ArchiveProfile(const std::string& name);
int GallerySelected();
bool GalleryFollow();
bool GalleryChoose(bool follow, int fixed);
