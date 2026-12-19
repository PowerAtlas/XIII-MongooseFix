#pragma once
#include <cstddef>
#include <cstring>

// Read tightly packed large levels directly into D3D. Combine small mips
// and padded rows without reading past the validated payload.
template<class Read>
struct DdsReader
{
    Read read;
    size_t remaining;
    unsigned char* scratch;
    static constexpr size_t capacity = 65536;
    size_t cursor = 0, available = 0;

    bool copy(void* output, size_t count)
    {
        if (count > remaining) return false;
        auto dst = static_cast<unsigned char*>(output);
        while (count)
        {
            if (!available)
            {
                if (count >= capacity)
                {
                    if (!read(dst, count)) return false;
                    remaining -= count;
                    return true;
                }
                const auto bytes = remaining < capacity ? remaining : capacity;
                if (!read(scratch, bytes)) return false;
                available = bytes;
                cursor = 0;
            }
            const auto part = count < available ? count : available;
            std::memcpy(dst, scratch + cursor, part);
            dst += part;
            cursor += part;
            available -= part;
            remaining -= part;
            count -= part;
        }
        return true;
    }
};
