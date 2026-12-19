#pragma once
#include <cstdint>
#include <cstring>

// Generated lifeguard atlas only. Remap the split hip and mirrored thigh
// islands to opaque suit material on upload, without touching shared models.
namespace StrandUniform
{
    constexpr std::uint64_t key = 0x318AB160747C9E1Full;

    struct Point { float u, v; };

    // In the 480-unit atlas, the same front edge appears on the torso
    // and mirrored leg at wedges 15, 58 and 1. Follow their actual UVs.
    // The rear opening keeps its authored contour.
    constexpr Point front[] = {{210,54},{221,53},{241,64},{269,66},
                               {269,85},{241,90},{220,101},{210,99}};
    constexpr Point seam[] = {{417,86},{452,104},{480,109},{480,119},
                              {470,117},{448,112},{423,93}};
    // The remastered thigh has a second painted contour below that edge.
    // Sample neutral material only in this strip, never across the whole leg.
    constexpr Point crease[] = {{420,91},{448,109},{480,113},{476,131},
                                {453,128},{431,115},{418,100}};

    template<unsigned N>
    inline bool inside(const Point (&polygon)[N], float x, float y)
    {
        bool hit = false;
        auto a = polygon[N - 1];
        for (auto b : polygon)
        {
            if ((a.v > y) != (b.v > y) && x < a.u + (y - a.v) * (b.u - a.u) / (b.v - a.v))
                hit = !hit;
            a = b;
        }
        return hit;
    }

    inline void bindCloth(void* bits, unsigned pitch, unsigned edge)
    {
        if (edge < 128 || edge > 4096 || edge % 4 || !bits || pitch < edge * 2)
            return;
        // Reuse a complete BC1 block of flat cloth, including its palette.
        const auto data = static_cast<unsigned char*>(bits);
        const auto block = [&](unsigned x, unsigned y) { return data + y * pitch + x * 8; };
        const auto cloth = block(edge * 138 / 1920, edge * 135 / 1920);
        const auto neutral = block(edge * 423 / 1920, edge * 137 / 1920);
        const float step = 1920.0f / edge;
        for (unsigned j = 0; j < edge / 4; ++j)
        {
            const float y = (j + .5f) * step;
            if (y > 132) break;
            for (unsigned i = edge / 10; i < edge / 4; ++i)
            {
                const float x = (i + .5f) * step;
                if (inside(front,x,y) || inside(seam,x,y))
                    std::memcpy(block(i,j), cloth, 8);
                else if (inside(crease,x,y))
                    std::memcpy(block(i,j), neutral, 8);
            }
        }
    }
}
