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
		uint64_t lastUse = 0, lastFrame = 0, retryAt = 0;
		Texture *loaded = nullptr;
		bool failed = false;
	};

	std::unordered_map<uint64_t, Entry> files;
	size_t budget;
	size_t resident = 0;
	uint64_t serial = 0, frame = 0, deferred = 0;
	uint64_t hits = 0, misses = 0, evictions = 0, failures = 0;

	void Clear()
	{
		for (auto &[key, entry] : files)
		{
			if (entry.loaded)
				entry.loaded->Release();
			entry.loaded = nullptr;
			entry.failed = false;
			entry.retryAt = 0;
		}
		resident = 0;
	}

	// Protect the current and preceding frame. If the visible working set
	// exceeds the budget, prefer a temporary fallback over cyclic disk I/O.
	void NextFrame() { ++frame; }

	bool MakeRoom(size_t bytes)
	{
		if (bytes > budget)
			return false;
		while (resident > budget - bytes)
		{
			Entry *oldest = nullptr;
			for (auto &[key, entry] : files)
				if (entry.loaded && frame - entry.lastFrame > 1 && (!oldest || entry.lastUse < oldest->lastUse))
					oldest = &entry;
			if (!oldest)
				return false;
			resident -= oldest->bytes;
			oldest->loaded->Release();
			oldest->loaded = nullptr;
			++evictions;
		}
		return true;
	}

	template<class Load>
	Texture *Lookup(uint64_t key, Load load)
	{
		auto it = files.find(key);
		if (it == files.end() || it->second.failed)
			return nullptr;
		auto &slot = it->second;
		if (slot.retryAt > frame)
			return nullptr;
		slot.lastUse = ++serial;
		slot.lastFrame = frame;
		if (slot.loaded)
		{
			++hits;
			return slot.loaded;
		}

		// Once the required size is known, retry without reopening the DDS
		// until the working set has changed.
		if (slot.retryAt && !MakeRoom(slot.bytes))
		{
			slot.retryAt = frame + 4;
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
				slot.retryAt = frame + 4;
				++deferred;
				return false;
			}
			return true;
		});
		if (slot.loaded)
			resident += slot.bytes;
		else if (!slot.retryAt)
		{
			slot.failed = true;
			++failures;
		}
		return slot.loaded;
	}
};
