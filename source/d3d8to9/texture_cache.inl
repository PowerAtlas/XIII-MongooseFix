#pragma once

#include <cstdint>
#include <string>
#include <unordered_map>

// Device-thread cache. The caller serialises Lookup through binding, and
// calls Clear before Reset. Entries keep their index across device changes.
template<class Texture>
struct TextureCache
{
	struct Entry
	{
		std::wstring path;
		size_t fileBytes;
		size_t bytes = 0;
		Entry *older = nullptr, *newer = nullptr;
		uint64_t lastFrame = 0, retryAt = 0;
		Texture *loaded = nullptr;
		bool failed = false, evicted = false;
		unsigned demandFrames = 0;
	};

	// The current and preceding frame are protected from eviction; a refused
	// reservation is retried after this many frames without reopening the file.
	static constexpr uint64_t protectedFrames = 1, retryBackoffFrames = 4;
	static constexpr unsigned readmitFrames = 3;

	std::unordered_map<uint64_t, Entry> files;
	size_t budget;
	size_t resident = 0;
	uint64_t frame = 0, deferred = 0;
	uint64_t hits = 0, misses = 0, evictions = 0, failures = 0, failedBinds = 0;

	explicit TextureCache(size_t limit) : budget(limit) {}
	TextureCache(const TextureCache &) = delete;
	TextureCache &operator=(const TextureCache &) = delete;

private:
	// unordered_map nodes keep their addresses across rehash. Clear before erasing.
	// Only resident entries are linked, in order of last successful bind.
	Entry *oldest = nullptr, *newest = nullptr;

	void Unlink(Entry &slot)
	{
		if (slot.older) slot.older->newer = slot.newer;
		else oldest = slot.newer;
		if (slot.newer) slot.newer->older = slot.older;
		else newest = slot.older;
		slot.older = slot.newer = nullptr;
	}

	void Append(Entry &slot)
	{
		slot.older = newest;
		if (newest) newest->newer = &slot;
		else oldest = &slot;
		newest = &slot;
	}

public:
	void Clear()
	{
		for (auto &[key, entry] : files)
		{
			if (entry.loaded)
				entry.loaded->Release();
			entry.loaded = nullptr;
			entry.older = entry.newer = nullptr;
			entry.failed = entry.evicted = false;
			entry.retryAt = 0;
		}
		oldest = newest = nullptr;
		resident = 0;
	}

	// Protect the current and preceding frame. If the visible working set
	// exceeds the budget, prefer a temporary fallback over cyclic disk I/O.
	void NextFrame() { ++frame; }

	void Evict(Entry &slot)
	{
		Unlink(slot);
		resident -= slot.bytes;
		slot.loaded->Release();
		slot.loaded = nullptr;
		slot.evicted = true;
		slot.demandFrames = 0;
		++evictions;
	}

	// Limit the work per Present. The cutoff is a snapshot from an earlier
	// interval, not a frame count that would expire faster on fast hardware.
	size_t TrimIdle(uint64_t cutoff, size_t target, unsigned limit)
	{
		const auto before = resident;
		while (limit && resident > target && oldest && oldest->lastFrame < cutoff
			&& frame - oldest->lastFrame > protectedFrames)
		{
			Evict(*oldest);
			--limit;
		}
		return before - resident;
	}

	// Evict only what the request needs, and only when enough unprotected
	// bytes exist at all: an impossible reservation must not evict entries.
	bool MakeRoom(size_t bytes)
	{
		if (bytes > budget)
			return false;
		const size_t target = budget - bytes;
		if (resident <= target) return true;
		// Check the entire reservation first. A protected entry means that
		// all newer entries are protected as well.
		size_t needed = resident - target;
		for (auto *entry = oldest; ; entry = entry->newer)
		{
			if (!entry || frame - entry->lastFrame <= protectedFrames) return false;
			if (entry->bytes >= needed) break;
			needed -= entry->bytes;
		}
		while (resident > target) Evict(*oldest);
		return true;
	}

	template<class Load>
	Texture *Lookup(uint64_t key, Load load)
	{
		auto it = files.find(key);
		if (it == files.end())
			return nullptr;
		auto &slot = it->second;
		if (slot.failed)
		{
			++failedBinds;
			return nullptr;
		}
		// A sweep just larger than the budget would evict the next texture
		// on every bind. Admit a displaced texture under pressure only after
		// sustained demand. A long idle interval alone cannot distinguish a slow
		// sweep from a scene change. Free space still permits immediate reuse.
		if (slot.evicted)
		{
			const auto gap = frame - slot.lastFrame;
			slot.lastFrame = frame;
			if (gap)
				slot.demandFrames = gap == 1 ? slot.demandFrames + 1 : 1;
			if ((slot.bytes > budget || resident > budget - slot.bytes) && slot.demandFrames < readmitFrames)
			{
				if (gap) ++deferred;
				return nullptr;
			}
			slot.evicted = false;
		}
		if (slot.retryAt > frame)
			return nullptr;
		slot.lastFrame = frame;
		if (slot.loaded)
		{
			if (&slot != newest)
			{
				Unlink(slot);
				Append(slot);
			}
			++hits;
			return slot.loaded;
		}

		// Once the required size is known, retry without reopening the DDS
		// until the working set has changed.
		if (slot.retryAt && !MakeRoom(slot.bytes))
		{
			slot.retryAt = frame + retryBackoffFrames;
			++deferred;
			return nullptr;
		}
		slot.retryAt = 0;
		++misses;
		slot.loaded = load(slot, [&](size_t bytes) {
			if (!bytes || bytes > slot.fileBytes || bytes > budget)
				return false;
			slot.bytes = bytes;
			if (!MakeRoom(bytes))
			{
				slot.retryAt = frame + retryBackoffFrames;
				++deferred;
				return false;
			}
			return true;
		});
		if (slot.loaded)
		{
			Append(slot);
			resident += slot.bytes;
		}
		else if (!slot.retryAt)
		{
			slot.failed = true;
			++failures;
		}
		return slot.loaded;
	}
};
