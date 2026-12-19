#pragma once
#include <cstdint>

// These are global amdgpu pools, not the game's virtual address space.
// Missing or inconsistent readings must not downgrade an unrelated device.
namespace TextureHeadroom
{
    constexpr uint64_t MiB = 1ull << 20;
    constexpr bool Tight(uint64_t total, uint64_t used)
    {
        return total >= 512 * MiB && used <= total && total - used < 512 * MiB;
    }

    template<class Read>
    bool Constrained(unsigned device, Read read)
    {
        if (!device) return false;
        for (unsigned card = 0; card < 16; ++card)
        {
            if (read(card, "vendor") != 0x1002 || read(card, "device") != device)
                continue;
            return Tight(read(card, "mem_info_vram_total"), read(card, "mem_info_vram_used"))
                && Tight(read(card, "mem_info_gtt_total"), read(card, "mem_info_gtt_used"));
        }
        return false;
    }
}
