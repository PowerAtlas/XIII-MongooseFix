#undef NDEBUG
#include <cassert>
#include <string_view>
#include "../source/d3d8to9/texture_headroom.inl"

int main()
{
    using namespace TextureHeadroom;
    constexpr auto pool = 16 * 1024 * MiB;
    static_assert(!Tight(0, 0) && !Tight(pool, pool+1));
    static_assert(Tight(pool, pool) && !Tight(pool, pool-512*MiB));
    uint64_t host = pool-200*MiB, local = pool-128*MiB;
    auto read = [&](unsigned card, std::string_view key) -> uint64_t {
        if (card != 1) return 0;
        if (key == "vendor") return 0x1002;
        if (key == "device") return 0x7590;
        if (key == "mem_info_gtt_used") return host;
        if (key == "mem_info_vram_used") return local;
        return pool;
    };
    assert(!Constrained(0, read) && !Constrained(0x7591, read));
    assert(Constrained(0x7590, read));
    host = 0;
    assert(!Constrained(0x7590, read));
    host = pool;
    local = pool-1024*MiB;
    assert(!Constrained(0x7590, read));
}
