#include "benchmark.hpp"
#include "beach_material.hpp"
#include <atomic>
#include <chrono>
#include "frame_window.hpp"
#include "texture_cache.inl"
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

// See hd_textures.hpp.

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
static Cache hd{ {}, 128u << 20 }, generated{ {}, 1024u << 20 };
static IDirect3DDevice9 *cacheDevice = nullptr;
static std::atomic_bool generatedEnabled{false}, discardGenerated{false};

void SetGeneratedEnabled(bool enabled)
{
	if (generatedEnabled.exchange(enabled) && !enabled)
		discardGenerated.store(true);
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

#include "benchmark.inl"

static unsigned materialsSeen = 0;
static bool Diagnostics()
{
    static const bool enabled = GetEnvironmentVariableA("MONGOOSE_SCENE_PROBE", nullptr, 0) > 0;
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

void RecordPresent(IDirect3DDevice9 *device, HRESULT result)
{
	// Settings may change on the watcher thread. Retire GPU objects here only.
	{
		std::lock_guard lock(mHD);
		hd.NextFrame();
		generated.NextFrame();
		if (discardGenerated.exchange(false) && !generatedEnabled.load())
			generated.Clear();
	}

	static const bool enabled = [] {
		char value[2]{};
		return GetEnvironmentVariableA("MONGOOSE_PERF_LOG", value, sizeof(value)) == 1 && value[0] == '1';
	}();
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
		route.Sample(hd.resident, generated.resident, hd.failures + generated.failures != startFailures ||
			hd.deferred + generated.deferred != startDeferred);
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

size_t IndexGenerated(const std::wstring &folder)
{
	std::lock_guard lock(mHD);
	IndexFiles(folder, true);
	return generated.files.size();
}

size_t HDTexturesIndexed()
{
	std::lock_guard lock(mHD);
	return hd.files.size();
}

// Use existing DDS levels only. Keep single-level art and gallery images intact.
static UINT maxGeneratedEdge = 4096;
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
	IDirect3DSurface9 *back = nullptr;
	if (FAILED(device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &back)) || !back)
		return 4096;
	D3DSURFACE_DESC desc{};
	const auto hr = back->GetDesc(&desc);
	back->Release();
	return SUCCEEDED(hr) && (std::max)(desc.Width, desc.Height) <= 1920 ? 2048 : 4096;
}

// Keep gallery images managed. World textures live in the default pool with
// only a temporary upload surface, released immediately after UpdateTexture.
template<class Reserve>
static IDirect3DTexture9 *LoadDDS(IDirect3DDevice9 *pDevice, const std::wstring &path,
	size_t expected, UINT maxEdge, Reserve reserve)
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
	} input{ CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr) };
	LARGE_INTEGER size{};
	uint32_t header[32]{};
	if (input.file == INVALID_HANDLE_VALUE || !GetFileSizeEx(input.file, &size) ||
		size.QuadPart <= 128 || size.QuadPart >= (256 << 20) || (expected && size.QuadPart != expected) ||
		!input.Read(header, sizeof(header)) || header[0] != MAKEFOURCC('D','D','S',' ') || header[1] != 124)
		return nullptr;

	auto U32 = [&](size_t offset) { return header[offset / 4]; };
	const UINT Height = U32(12), Width = U32(16);
	const UINT nMips = (std::max)(1u, U32(28));
	const auto nPixelFlags = U32(80), nFourCC = U32(84), nBits = U32(88);

	D3DFORMAT Format;
	if (nPixelFlags & 0x4)   // DDPF_FOURCC
	{
		if (nFourCC == MAKEFOURCC('D', 'X', 'T', '1')) Format = D3DFMT_DXT1;
		else if (nFourCC == MAKEFOURCC('D', 'X', 'T', '3')) Format = D3DFMT_DXT3;
		else if (nFourCC == MAKEFOURCC('D', 'X', 'T', '5')) Format = D3DFMT_DXT5;
		else return nullptr;
	}
	else if (nBits == 32 && U32(92) == 0x00FF0000 && U32(96) == 0x0000FF00 && U32(100) == 0x000000FF)
		Format = (nPixelFlags & 0x1) ? D3DFMT_A8R8G8B8 : D3DFMT_X8R8G8B8;
	else
		return nullptr;

	if (Width == 0 || Height == 0 || Width > 8192 || Height > 8192)
		return nullptr;

	if (nMips > 14 || ((std::max)(Width, Height) >> (nMips - 1)) == 0)
		return nullptr;

	// Validate the full chain before allocating anything from an untrusted header.
	size_t total = 128, skip = 0;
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
			skip = total - 128;
		}
	}
	if (total > size.QuadPart || !reserve(total - skip))
		return nullptr;
	if (skip && SetFilePointer(input.file, static_cast<LONG>(skip), nullptr, FILE_CURRENT) == INVALID_SET_FILE_POINTER)
		return nullptr;

	IDirect3DTexture9 *pTexture = nullptr;
	const UINT w = (std::max)(1u, Width >> first), h = (std::max)(1u, Height >> first);
	const auto pool = expected ? D3DPOOL_SYSTEMMEM : D3DPOOL_MANAGED;
	if (FAILED(pDevice->CreateTexture(w, h, nMips - first, 0, Format, pool, &pTexture, nullptr)))
		return nullptr;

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
			ok = input.Read(rect.pBits, bytes * rows);
		else
			for (UINT y = 0; ok && y < rows; ++y)
				ok = input.Read(static_cast<uint8_t *>(rect.pBits) + size_t(y) * rect.Pitch, bytes);
		if (FAILED(pTexture->UnlockRect(level - first)) || !ok)
		{
			pTexture->Release();
			return nullptr;
		}
	}

	if (expected)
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

void MarkShore(IDirect3DTexture9 *texture, uint64_t key);
static IDirect3DTexture9 *Lookup(Cache &cache, IDirect3DDevice9 *device, uint64_t key)
{
	return cache.Lookup(key, [&](const Cache::Entry &slot, auto reserve) {
		auto image = LoadDDS(device, slot.path, slot.fileBytes, &cache == &generated ? maxGeneratedEdge : 8192, reserve);
		if (&cache == &generated) MarkShore(image, key);
		if (!slot.retryAt && (!image || bLogUploads))
			Log("%s: %016llX %s", &cache == &generated ? "Generated" : "HD Textures",
				key, image ? "loaded" : "load failed, using fallback");
		return image;
	});
}

HRESULT BindReplacement(IDirect3DDevice9 *device, DWORD stage, uint64_t key, IDirect3DTexture9 *original)
{
	std::lock_guard lock(mHD);
	if (device != cacheDevice)
	{
		hd.Clear();
		generated.Clear();
		cacheDevice = device;
		maxGeneratedEdge = GeneratedEdge(device);
		Log("Generated: maximum mip edge %u (single-level assets unchanged)", maxGeneratedEdge);
	}

	if (Diagnostics())
        materialsSeen |= 1u << static_cast<unsigned>(MaterialFor(key));
    const int part = ProfilePart(key);
	try
	{
		IDirect3DTexture9 *image = nullptr;
		if (part < 0 && generatedEnabled.load(std::memory_order_relaxed))
			image = Lookup(generated, device, key);
		if (!image)
			image = Lookup(hd, device, key);
		if (!image)
			image = original;
		if (part >= 0)
			return BindProfile(device, stage, part, image);
		return device->SetTexture(stage, image);
	}
	catch (const std::bad_alloc &)
	{
		return device->SetTexture(stage, original);
	}
}
