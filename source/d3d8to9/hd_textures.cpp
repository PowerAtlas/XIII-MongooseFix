#include "benchmark.hpp"
#include "beach_material.hpp"
#include <atomic>
#include <chrono>
#include "frame_window.hpp"
#include "texture_cache.inl"
#include "texture_headroom.inl"
#include <charconv>
#include "strand_uniform.hpp"
#include <filesystem>
#include <fstream>
#include "d3d8to9.hpp"
#include "hd_textures.hpp"

#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <unordered_map>
#include <vector>
#include "dds_reader.inl"
#include "comic_coverage.inl"
#include "campaign.hpp"

// See hd_textures.hpp.

extern "C" unsigned MongooseAmmoVariant();
static constexpr uint64_t ammoBase = 0x4D4649434F4E0000ull;
static std::mutex mHD;
static bool bLogUploads = false;
static HDTexturesLogFn pfnLog = nullptr;

static void Log(const char *szFormat, ...)
{
	if (!pfnLog)
		return;

	char szBuffer[512];
	va_list args;
	va_start(args, szFormat);
	vsnprintf(szBuffer, sizeof(szBuffer), szFormat, args);
	va_end(args);
	pfnLog(szBuffer);
}

// Bytes per stored row and number of rows of one level, or false for formats not hashed.
static bool RowLayout(D3DFORMAT Format, UINT Width, UINT Height, UINT &nRowBytes, UINT &nRows)
{
	switch (Format)
	{
	case D3DFMT_DXT1:
		nRowBytes = ((Width + 3) / 4) * 8;
		nRows = (Height + 3) / 4;
		return true;
	case D3DFMT_DXT2:
	case D3DFMT_DXT3:
	case D3DFMT_DXT4:
	case D3DFMT_DXT5:
		nRowBytes = ((Width + 3) / 4) * 16;
		nRows = (Height + 3) / 4;
		return true;
	case D3DFMT_A8R8G8B8:
	case D3DFMT_X8R8G8B8:
		nRowBytes = Width * 4;
		nRows = Height;
		return true;
	case D3DFMT_R5G6B5:
	case D3DFMT_A1R5G5B5:
	case D3DFMT_X1R5G5B5:
	case D3DFMT_A4R4G4B4:
		nRowBytes = Width * 2;
		nRows = Height;
		return true;
	default:
		return false;
	}
}

static uint64_t Fnv(uint64_t nHash, const uint8_t *p, size_t n)
{
	for (size_t i = 0; i < n; ++i)
		nHash = (nHash ^ p[i]) * 0x100000001B3ull;
	return nHash;
}

using Cache = TextureCache<IDirect3DTexture9>;
static Cache hd{ 128u << 20 }, generated{ 1024u << 20 };
static IDirect3DDevice9 *cacheDevice = nullptr;
// One atomic snapshot per bind prevents mixing the two packs on a watcher update.
enum class TextureMode { Classic, Upscale, Generated, LegacyCombined };
#ifdef MONGOOSE_FRAME_POLICY
extern "C" uint32_t __cdecl mongoose_grace_ms(uint64_t, uint64_t, uint64_t);
extern "C" uint32_t __cdecl mongoose_hitch_class(double);
#endif
static std::atomic<TextureMode> textureMode{TextureMode::Classic};

void SetTextureMode(int choice, bool independent)
{
    const auto mode = choice == 2 ? (independent ? TextureMode::Generated : TextureMode::LegacyCombined)
        : choice == 1 ? TextureMode::Upscale : TextureMode::Classic;
    textureMode.store(mode);
}

void ReleaseTextureCaches(IDirect3DDevice9 *device)
{
	std::lock_guard lock(mHD);
	if (device == cacheDevice)
	{
		hd.Clear();
		generated.Clear();
		cacheDevice = nullptr;
	}
}

static UINT maxGeneratedEdge = 4096;
#include "benchmark.inl"

static unsigned materialsSeen = 0;
static bool Diagnostics()
{
    static const bool enabled = EnvSet("MONGOOSE_SCENE_PROBE");
    return enabled;
}

void ShoreEvidence(unsigned kind, DWORD fvf, DWORD lit, DWORD stage, bool wave, bool tinted)
{
    static unsigned seen = 0;
    const unsigned bit = 1u << (kind + (wave ? 8 : 0) + (tinted ? 16 : 0));
    if (!(seen & bit))
    {
        seen |= bit;
        Log("Material probe: kind=%u FVF=%lX lit=%lu stage1=%lu wave=%d tint=%d",kind,fvf,lit,stage,wave,tinted);
    }
}

void ProbeScene(IDirect3DDevice9 *device)
{
    if (!Diagnostics())
        return;
    static unsigned samples = 0;
    if (++samples != 1 && samples % 120 != 0)
        return;
    IDirect3DSurface9 *depth = nullptr;
    D3DSURFACE_DESC desc{};
    IDirect3DTexture9 *texture = nullptr;
    if (SUCCEEDED(device->GetDepthStencilSurface(&depth)) && depth)
    {
        depth->GetDesc(&desc);
        depth->GetContainer(__uuidof(IDirect3DTexture9), reinterpret_cast<void **>(&texture));
        depth->Release();
    }
    D3DCAPS9 caps{};
    device->GetDeviceCaps(&caps);
    IDirect3DSurface9 *second = nullptr;
    if (caps.NumSimultaneousRTs > 1)
        device->GetRenderTarget(1, &second);
    Log("Scene probe: depth=%u size=%ux%u samples=%u texture=%d rt1=%d materials=0x%X",
        desc.Format, desc.Width, desc.Height, desc.MultiSampleType, !!texture, !!second, materialsSeen);
    if (second) second->Release();
    if (texture) texture->Release();
}

static bool ManagedUploads();

// GlobalMemoryStatusEx can report nearly 4 GiB available even when much of
// the Win32 address range is already mapped. Count free regions explicitly.
struct FreeSpace { uint64_t bytes, largest; };
static FreeSpace SampleAddressSpace()
{
	SYSTEM_INFO info{};
	GetSystemInfo(&info);
	const auto end = reinterpret_cast<uintptr_t>(info.lpMaximumApplicationAddress);
	uint64_t freeBytes = 0, largest = 0;
	uintptr_t address = reinterpret_cast<uintptr_t>(info.lpMinimumApplicationAddress);
	while (address < end)
	{
		MEMORY_BASIC_INFORMATION region{};
		if (!VirtualQuery(reinterpret_cast<void*>(address), &region, sizeof(region))) return {};
		auto next = reinterpret_cast<uintptr_t>(region.BaseAddress) + region.RegionSize;
		if (next <= address) return {};
		if (region.State == MEM_FREE)
		{
			freeBytes += next - address;
			largest = (std::max)(largest, uint64_t(next - address));
		}
		address = next;
	}
	Log("Wine memory: free_va_mib=%llu largest_mib=%llu generated_mib=%zu hd_mib=%zu",
		freeBytes >> 20, largest >> 20, generated.resident >> 20, hd.resident >> 20);
	return {freeBytes, largest};
}

// Keep the active scene, but retire old managed copies from previous maps.
// Sample once per interval and amortize releases over several frames.
static void MaintainManagedCache()
{
	using namespace std::chrono;
	static auto next = steady_clock::now() + seconds(8);
	static uint64_t previous = 0, cutoff = 0;
	const auto now = steady_clock::now();
	if (now >= next)
	{
		next = now + seconds(8);
		cutoff = previous;
		previous = generated.frame;
		SampleAddressSpace();
	}
	if (cutoff && !generated.TrimIdle(cutoff, 192u << 20, 2))
		cutoff = 0;
}

// Delay release only for a quick round trip through the pack selector.
// Never sample VA in the steady-state bind path. A reset still drops all resources.
static void RetireGenerated(TextureMode mode, HRESULT result)
{
#ifdef MONGOOSE_FRAME_POLICY
    static ULONGLONG deadline = 0;
    if (!generated.resident || (mode != TextureMode::Classic && mode != TextureMode::Upscale))
    {
        if (deadline && generated.resident)
            Log("Texture cache: resumed %zu MiB", generated.resident >> 20);
        deadline = 0;
        return;
    }
    const auto now = GetTickCount64();
    if (!deadline && SUCCEEDED(result))
    {
        const auto available = SampleAddressSpace();
        const auto grace = mongoose_grace_ms(generated.resident, available.bytes, available.largest);
        Log("Texture cache: grace_ms=%u", grace);
        deadline = now + grace;
    }
    if (SUCCEEDED(result) && now < deadline) return;
    deadline = 0;
    generated.Clear();
#else
    if (generated.resident && (mode == TextureMode::Classic || mode == TextureMode::Upscale))
        generated.Clear();
#endif
}

void RecordPresent(IDirect3DDevice9 *device, HRESULT result)
{
	// Settings may change on the watcher thread. Retire GPU objects here only.
	{
		std::lock_guard lock(mHD);
		hd.NextFrame();
		generated.NextFrame();
		if (ManagedUploads() && generated.resident && SUCCEEDED(result))
			MaintainManagedCache();
		const auto mode = textureMode.load();
		RetireGenerated(mode, result);
		if (hd.resident && (mode == TextureMode::Classic || mode == TextureMode::Generated))
			hd.Clear();
	}

	static const bool enabled = EnvOn("MONGOOSE_PERF_LOG");
	const bool reset = UpdateBenchmark(device, result);

	using Clock = std::chrono::steady_clock;
	static Clock::time_point previous{};
	static FrameWindow window;
	if (reset || FAILED(result) || (!enabled && !running))
	{
		previous = {};
		window.Reset();
		return;
	}

	if (running)
	{
		std::lock_guard lock(mHD);
		route.Sample(hd.resident, generated.resident, startHD.Since(hd), startGenerated.Since(generated));
	}
	const auto now = Clock::now();
	const auto last = previous;
	previous = now;
	if (last == Clock::time_point{} || !window.Add(std::chrono::duration<double, std::milli>(now - last).count()))
		return;

	std::lock_guard lock(mHD);
	MEMORYSTATUSEX memory{ sizeof(MEMORYSTATUSEX) };
	GlobalMemoryStatusEx(&memory);
	Log("Perf: frames=%zu fps=%.2f mean_ms=%.2f p95_ms=%.2f p99_ms=%.2f max_ms=%.2f "
		"hd_dds_bytes=%zu generated_dds_bytes=%zu hd_hits=%llu hd_misses=%llu hd_evictions=%llu "
		"gen_hits=%llu gen_misses=%llu gen_evictions=%llu failures=%llu deferred=%llu free_va_bytes=%llu",
		window.count, 1000.0 * window.count / window.elapsed, window.elapsed / window.count,
		window.Percentile(95), window.Percentile(99), window.Percentile(100),
		hd.resident, generated.resident, hd.hits, hd.misses, hd.evictions,
		generated.hits, generated.misses, generated.evictions, hd.failures + generated.failures,
		hd.deferred + generated.deferred, memory.ullAvailVirtual);
	if (running && route.Window(window.elapsed, window.count, window.Percentile(95), window.Percentile(100)))
        FinishBenchmark();
    window.Reset();
}

static void IndexFiles(const std::wstring &folder, bool stream)
{
	if (folder.empty())
		return;

	WIN32_FIND_DATAW data{};
	const auto hFind = FindFirstFileW((folder + L"\\*.dds").c_str(), &data);
	if (hFind == INVALID_HANDLE_VALUE)
		return;

	do
	{
		// <16 hex digits>.dds, anything else in the folder is ignored
		if (wcslen(data.cFileName) != 20)
			continue;

		wchar_t *pEnd = nullptr;
		const auto nHash = wcstoull(data.cFileName, &pEnd, 16);
		if (pEnd != data.cFileName + 16 || _wcsicmp(pEnd, L".dds") != 0)
			continue;

		const auto path = folder + L"\\" + data.cFileName;
		auto &cache = stream ? generated : hd;
		if (!data.nFileSizeHigh && data.nFileSizeLow > 128 && data.nFileSizeLow <= cache.budget &&
			data.nFileSizeLow < ((stream ? 32u : 128u) << 20))
			cache.files.emplace(nHash, Cache::Entry{path, data.nFileSizeLow});
	} while (FindNextFileW(hFind, &data));

	FindClose(hFind);
}

static UINT configuredEdge = 0;

void HDTexturesConfigure(const std::wstring &folder, bool bLog, HDTexturesLogFn pLog, UINT textureMax)
{
	std::lock_guard lock(mHD);
	hd.Clear();
	hd.files.clear();
	bLogUploads = bLog;
	pfnLog = pLog;
	configuredEdge = textureMax;

	IndexFiles(folder, false);
}

enum class Cast { Default, Bank, Beach };
static std::atomic<Cast> activeCast{Cast::Default};
static constexpr uint64_t castBase = 0x4D4642414E4B0000ull;
static constexpr struct { uint64_t key; bool enemy; } castKeys[] = {
    {0x469040CB1F6CB974ull, false}, // XIIITex
    {0x0972E46EB977E6A8ull, false}, // AmosTex
    {0x119120C94ED3423Eull, false}, // WinslowTex
    {0x43D16B860F11FE17ull, false}, // Bank1Tex
    {0x20B4880D96ACF787ull, false}, // Bank2Tex
    {0x80F69F0FA31A2EABull, true}, // Tueur4Tex
    {0x148831219FC2794Full, true}, // Tueur2Tex
    {0x563DBFBF28E1A578ull, true}, // Tueur1Tex
    {0xE2EDE6AB0DFB3C98ull, false}, // Employee1Tex
    {0xC8E398716D24D13Full, true}, // SPADSTex
    {0x09CC2471DCE584A5ull, false}, // FBITex
    {0x9506E845447B9A51ull, false}, // GardienTex
    {0x2C6C06AAF8D95A97ull, false}, // JessicaTex
    {0xB0A576993D6853F4ull, false}, // JonesTex
    {0x7E31E517E8615133ull, true}, // MangousteTex
};

void SelectCast(const char* map)
{
    activeCast.store(!std::strcmp(map, "banque01") ? Cast::Bank :
                     !std::strcmp(map, "plage01") ? Cast::Beach : Cast::Default);
}

// Stock textures that share one generated picture: the key on the left draws the file of the key
// on the right, so the picture ships once. Video Options shows the Difficulty Jones; its shadow
// tile is cut differently (256x256 against 256x128) and ships as its own file.
static constexpr struct { uint64_t key, source; } generatedAliases[] = {
    {0x9E3B1C4F7F91B7C1ull, 0xF77888BA8C96F42Dull}, // videojones01A -> difficultyjones01A
    {0x4839C82CED98B23Eull, 0xDD54227D6831C644ull}, // videojones02A -> difficultyjones02A
    {0x2E4A0CF5A8E5B444ull, 0x1AA1E2BC4E469F45ull}, // XIIIVignettes.Johansson -> storyline4image4
};

size_t IndexGenerated(const std::wstring &folder)
{
	std::lock_guard lock(mHD);
	IndexFiles(folder, true);
	for (const auto &alias : generatedAliases)
		if (const auto it = generated.files.find(alias.source); it != generated.files.end())
			generated.files.insert_or_assign(alias.key, it->second);
	const auto count = generated.files.size();
    for (unsigned i = 0; i < std::size(castKeys); ++i)
    {
        wchar_t name[40]{};
        swprintf_s(name, L"\\Banque01\\%016llX.dds", castKeys[i].key);
        const auto path = folder + name;
        WIN32_FILE_ATTRIBUTE_DATA data{};
        if (GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &data) &&
            !data.nFileSizeHigh && data.nFileSizeLow > 128 && data.nFileSizeLow < (32u << 20))
            generated.files.emplace(castBase + i, Cache::Entry{path, data.nFileSizeLow});
    }
    for (unsigned i = 1; i <= 10; ++i)
    {
        const auto path = folder + L"\\Icons\\" + std::to_wstring(i) + L".dds";
        WIN32_FILE_ATTRIBUTE_DATA data{};
        if (GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &data) &&
            !data.nFileSizeHigh && data.nFileSizeLow > 128 && data.nFileSizeLow < 1048576)
            generated.files.emplace(ammoBase + i, Cache::Entry{path, data.nFileSizeLow});
    }
    return count;
}

size_t HDTexturesIndexed()
{
	std::lock_guard lock(mHD);
	return hd.files.size();
}

// Use existing DDS levels only. Keep single-level art and gallery images intact.
// The Wine/DXVK crash in the 32-bit pilot occurred inside UpdateTexture.
// Use lockable managed resources there, avoiding the explicit staging copy.
static bool ManagedUploads()
{
    static const bool wine = GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "wine_get_version") != nullptr;
    return wine;
}

// Probe once on the first replacement bind after device creation/reset.
// Wine usually maps the Linux root to Z:. Ignore absent sysfs and other GPUs.
static bool LowUploadHeadroom(IDirect3DDevice9 *device)
{
    D3DDEVICE_CREATION_PARAMETERS creation{};
    IDirect3D9 *api = nullptr;
    D3DADAPTER_IDENTIFIER9 adapter{};
    if (FAILED(device->GetCreationParameters(&creation)) ||
        FAILED(device->GetDirect3D(&api)) || !api)
        return false;
    auto hr = api->GetAdapterIdentifier(creation.AdapterOrdinal, 0, &adapter);
    api->Release();
    if (FAILED(hr) || adapter.VendorId != 0x1002) return false;

    return TextureHeadroom::Constrained(adapter.DeviceId,
        [](unsigned card, const char* key) -> uint64_t {
            char path[128], data[40]{};
            snprintf(path, sizeof(path), R"(Z:\sys\class\drm\card%u\device\%s)", card, key);
            auto f = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (f == INVALID_HANDLE_VALUE) return 0;
            DWORD length = 0;
            const auto ok = ReadFile(f, data, sizeof(data), &length, nullptr);
            CloseHandle(f);
            if (!ok || !length) return 0;
            uint64_t value = 0;
            const bool hex = length >= 2 && data[0] == '0' && data[1] == 'x';
            auto result = std::from_chars(data + (hex ? 2 : 0), data + length, value, hex ? 16 : 10);
            return result.ec == std::errc{} ? value : 0;
        });
}

static UINT GeneratedEdge(IDirect3DDevice9 *device)
{
	char value[8]{};
	if (GetEnvironmentVariableA("MONGOOSE_TEXTURE_MAX", value, sizeof(value)) == 4)
	{
		if (!std::strcmp(value, "4096")) return 4096;
		if (!std::strcmp(value, "2048")) return 2048;
	}
	if (configuredEdge == 2048 || configuredEdge == 4096)
		return configuredEdge;
	// Leave address space for managed backing storage. Explicit choices win.
	if (ManagedUploads())
    {
        if (LowUploadHeadroom(device))
        {
            Log("Wine: low VRAM and GTT headroom, using 1024 for Auto mip chains");
            return 1024;
        }
        return 2048;
    }
	IDirect3DSurface9 *back = nullptr;
	if (FAILED(device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &back)) || !back)
		return 4096;
	D3DSURFACE_DESC desc{};
	const auto hr = back->GetDesc(&desc);
	back->Release();
	return SUCCEEDED(hr) && (std::max)(desc.Width, desc.Height) <= 1920 ? 2048 : 4096;
}

// Native Windows streams world textures through a temporary upload surface.
template<class Reserve>
static IDirect3DTexture9 *LoadDDS(IDirect3DDevice9 *pDevice, const std::wstring &path,
	size_t expected, UINT maxEdge, Reserve reserve, uint64_t generatedKey = 0)
{
	struct Input
	{
		HANDLE file;
		~Input() { if (file != INVALID_HANDLE_VALUE) CloseHandle(file); }
		bool Read(void *dst, DWORD bytes)
		{
			DWORD got = 0;
			return ReadFile(file, dst, bytes, &got, nullptr) && got == bytes;
		}
	} input{ CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr) };
	LARGE_INTEGER size{};
	uint32_t header[32]{};
	// DDS header field offsets in 32-bit words, per the DDS layout.
	constexpr size_t ddsHeight = 12, ddsWidth = 16, ddsMipMapCount = 28;
	constexpr size_t ddsPixelFlags = 80, ddsFourCC = 84, ddsRGBBitCount = 88;
	constexpr size_t ddsMaskR = 92, ddsMaskG = 96, ddsMaskB = 100;
	constexpr size_t ddsHeaderBytes = 128;
	constexpr uint64_t ddsMaxFileBytes = 256ull << 20;	// sanity cap for an untrusted header
	if (input.file == INVALID_HANDLE_VALUE || !GetFileSizeEx(input.file, &size) ||
		size.QuadPart <= ddsHeaderBytes || size.QuadPart >= ddsMaxFileBytes || (expected && size.QuadPart != expected) ||
		!input.Read(header, sizeof(header)) || header[0] != MAKEFOURCC('D','D','S',' ') || header[1] != 124)
		return nullptr;

	auto U32 = [&](size_t offset) { return header[offset / 4]; };
	const UINT Height = U32(ddsHeight), Width = U32(ddsWidth);
	const auto nMips = (std::max)(1u, U32(ddsMipMapCount));
	const auto nPixelFlags = U32(ddsPixelFlags), nFourCC = U32(ddsFourCC), nBits = U32(ddsRGBBitCount);

	D3DFORMAT Format;
	if (nPixelFlags & 0x4)   // DDPF_FOURCC
	{
		if (nFourCC == MAKEFOURCC('D', 'X', 'T', '1')) Format = D3DFMT_DXT1;
		else if (nFourCC == MAKEFOURCC('D', 'X', 'T', '3')) Format = D3DFMT_DXT3;
		else if (nFourCC == MAKEFOURCC('D', 'X', 'T', '5')) Format = D3DFMT_DXT5;
		else return nullptr;
	}
	else if (nBits == 32 && U32(ddsMaskR) == 0x00FF0000 && U32(ddsMaskG) == 0x0000FF00 && U32(ddsMaskB) == 0x000000FF)
		Format = (nPixelFlags & 0x1) ? D3DFMT_A8R8G8B8 : D3DFMT_X8R8G8B8;
	else
		return nullptr;

	if (Width == 0 || Height == 0 || Width > 8192 || Height > 8192)
		return nullptr;

	if (nMips > 14 || ((std::max)(Width, Height) >> (nMips - 1)) == 0)
		return nullptr;

	// Validate the full chain before allocating anything from an untrusted header.
	size_t total = ddsHeaderBytes, skip = 0;
	UINT first = 0;
	for (UINT level = 0; level < nMips; ++level)
	{
		UINT bytes, rows;
		if (!RowLayout(Format, (std::max)(1u, Width >> level), (std::max)(1u, Height >> level), bytes, rows))
			return nullptr;
		total += size_t(bytes) * rows;
		if (level + 1 < nMips && ((std::max)(Width, Height) >> level) > maxEdge)
		{
			first = level + 1;
			skip = total - ddsHeaderBytes;
		}
	}
	if (total > size.QuadPart || !reserve(total - skip))
		return nullptr;
	if (skip && SetFilePointer(input.file, static_cast<LONG>(skip), nullptr, FILE_CURRENT) == INVALID_SET_FILE_POINTER)
		return nullptr;

	IDirect3DTexture9 *pTexture = nullptr;
	const UINT w = (std::max)(1u, Width >> first), h = (std::max)(1u, Height >> first);
	const auto pool = expected && !ManagedUploads() ? D3DPOOL_SYSTEMMEM : D3DPOOL_MANAGED;
	if (FAILED(pDevice->CreateTexture(w, h, nMips - first, 0, Format, pool, &pTexture, nullptr)))
		return nullptr;

	// LoadDDS is serialized under mHD, including gallery loads.
	static unsigned char scratch[65536];
	auto read = [&](void* dst, size_t bytes) { return input.Read(dst, static_cast<DWORD>(bytes)); };
	DdsReader<decltype(read)> payload{read, total - skip - ddsHeaderBytes, scratch};
	for (UINT level = first; level < nMips; ++level)
	{
		UINT bytes, rows;
		RowLayout(Format, (std::max)(1u, Width >> level), (std::max)(1u, Height >> level), bytes, rows);
		D3DLOCKED_RECT rect{};
		if (FAILED(pTexture->LockRect(level - first, &rect, nullptr, 0)))
		{
			pTexture->Release();
			return nullptr;
		}
		bool ok = rect.pBits && rect.Pitch >= static_cast<int>(bytes);
		if (ok && rect.Pitch == bytes)
			ok = payload.copy(rect.pBits, bytes * rows);
		else
			for (UINT y = 0; ok && y < rows; ++y)
				ok = payload.copy(static_cast<uint8_t *>(rect.pBits) + size_t(y) * rect.Pitch, bytes);
		if (ok && generatedKey && (Format == D3DFMT_DXT5 || Format == D3DFMT_DXT1))
			ComicCoverage::apply(generatedKey, rect.pBits, rect.Pitch, bytes, rows, Format == D3DFMT_DXT5);
		if (ok && generatedKey == StrandUniform::key && Format == D3DFMT_DXT1 && Width == 4096 && Height == Width && nMips == 13)
			StrandUniform::bindCloth(rect.pBits, rect.Pitch, Width >> level);
		if (FAILED(pTexture->UnlockRect(level - first)) || !ok)
		{
			pTexture->Release();
			return nullptr;
		}
	}

	if (pool == D3DPOOL_SYSTEMMEM)
	{
		IDirect3DTexture9 *gpu = nullptr;
		auto hr = pDevice->CreateTexture(w, h, nMips - first, 0, Format, D3DPOOL_DEFAULT, &gpu, nullptr);
		if (SUCCEEDED(hr))
			hr = pDevice->UpdateTexture(pTexture, gpu);
		pTexture->Release();
		if (FAILED(hr))
		{
			if (gpu) gpu->Release();
			return nullptr;
		}
		pTexture = gpu;
	}
	return pTexture;
}

static IDirect3DTexture9 *LoadDDS(IDirect3DDevice9 *device, const std::wstring &path)
{
	return LoadDDS(device, path, 0, 8192, [](size_t) { return true; });
}

#include "gallery.inl"

uint64_t HDTexturesOnUpload(IDirect3DTexture9 *pTexture, const void *pBits, int nPitch)
{
	if (!pBits || nPitch <= 0)
		return 0;

	std::lock_guard lock(mHD);

	if (hd.files.empty() && generated.files.empty() && !GalleryCount() && !bLogUploads)
		return 0;

	D3DSURFACE_DESC desc{};
	UINT nRowBytes, nRows;
	// Include 4K package uploads in diagnostic hashes only.
	const UINT nMaxSize = bLogUploads ? 4096u : 2048u;
	if (FAILED(pTexture->GetLevelDesc(0, &desc)) || desc.Width > nMaxSize || desc.Height > nMaxSize ||
		!RowLayout(desc.Format, desc.Width, desc.Height, nRowBytes, nRows) || nRowBytes > UINT(nPitch))
		return 0;

	uint64_t nHash = 0xCBF29CE484222325ull;
	const uint32_t aSize[2] = { desc.Width, desc.Height };
	nHash = Fnv(nHash, reinterpret_cast<const uint8_t *>(aSize), sizeof(aSize));
	for (UINT y = 0; y < nRows; ++y)
		nHash = Fnv(nHash, static_cast<const uint8_t *>(pBits) + size_t(y) * nPitch, nRowBytes);

	const auto it = hd.files.find(nHash);

	if (bLogUploads)
		Log("HD Textures: upload %016llX %ux%u format 0x%X%s", static_cast<unsigned long long>(nHash), desc.Width, desc.Height,
			static_cast<unsigned>(desc.Format), it != hd.files.end() ? " (replaced)" : "");

	return it != hd.files.end() || generated.files.count(nHash) || ProfilePart(nHash) >= 0 ? nHash : 0;
}

void SetMarbleCandidate(bool enabled);
void MakeMarbleMap(IDirect3DDevice9*, IDirect3DTexture9*);
static bool IsMarble(uint64_t key) { return key == 0x9C7F68FE63C49D9Aull || key == 0x2EF1D7291BC140D5ull; }
void MarkShore(IDirect3DTexture9 *texture, uint64_t key);
// The cache decides admission before repeating a synchronous DDS read.
static IDirect3DTexture9 *Lookup(Cache &cache, IDirect3DDevice9 *device, uint64_t key)
{
	return cache.Lookup(key, [&](const Cache::Entry &slot, auto reserve) {
		auto image = LoadDDS(device, slot.path, slot.fileBytes, &cache == &generated ? maxGeneratedEdge : 8192, reserve,
			&cache == &generated ? key : 0);
		if (&cache == &generated) MarkShore(image, key);
        if (&cache == &generated && IsMarble(key)) MakeMarbleMap(device,image);
		if (!slot.retryAt && (!image || bLogUploads))
			Log("%s: %016llX %s", &cache == &generated ? "Generated" : "HD Textures",
				key, image ? "loaded" : "load failed, using fallback");
		return image;
	});
}

bool BindSshPortal(IDirect3DDevice9*,DWORD,uint64_t);
HRESULT BindReplacement(IDirect3DDevice9 *device, DWORD stage, uint64_t key, IDirect3DTexture9 *original)
{
	std::lock_guard lock(mHD);
    if(BindSshPortal(device,stage,key))return D3D_OK;
	if (device != cacheDevice)
	{
		hd.Clear();
		generated.Clear();
		cacheDevice = device;
		maxGeneratedEdge = GeneratedEdge(device);
		Log("DDS uploads: %s", ManagedUploads() ? "managed (Wine)" : "staged");
		Log("Generated: maximum mip edge %u (single-level assets unchanged)", maxGeneratedEdge);
	}

	if (Diagnostics())
        materialsSeen |= 1u << static_cast<unsigned>(MaterialFor(key));
    const int part = ProfilePart(key);
	try
	{
		IDirect3DTexture9 *image = nullptr;
		const auto mode = textureMode.load();
		const bool artwork = mode == TextureMode::Generated || mode == TextureMode::LegacyCombined;
		if (artwork && key == 0x2083390848C554C3ull)
            if (const auto variant = MongooseAmmoVariant())
                image = Lookup(generated, device, ammoBase + variant);
        const auto cast = activeCast.load();
        if (!image && part < 0 && artwork && cast != Cast::Default)
            for (unsigned i = 0; i < std::size(castKeys); ++i)
                if (castKeys[i].key == key && (cast == Cast::Bank || castKeys[i].enemy))
                {
                    image = Lookup(generated, device, castBase + i);
                    break;
                }
        if (!image && artwork && (part < 0 || selectedBackground.load() == 0))
			image = Lookup(generated, device, key);
		if (!image && (mode == TextureMode::Upscale || mode == TextureMode::LegacyCombined))
			image = Lookup(hd, device, key);
		if (!image)
			image = original;
		if (part >= 0 && artwork)
			return BindProfile(device, stage, part, image);
        if (!stage) SetMarbleCandidate(artwork && IsMarble(key) && image != original);
		return device->SetTexture(stage, image);
	}
	catch (const std::bad_alloc &)
	{
		return device->SetTexture(stage, original);
	}
}
