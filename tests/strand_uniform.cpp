#ifdef NDEBUG
#undef NDEBUG
#endif
#include "../source/d3d8to9/strand_uniform.hpp"
#include <cassert>
#include <cstdio>
#include <vector>

int main()
{
    for (unsigned edge : {4096u, 2048u, 1024u, 512u, 256u, 128u})
    {
        const unsigned pitch = edge * 2 + 32;
        std::vector<unsigned char> data(pitch * edge / 4, 0x55);
        auto at = [&](unsigned x, unsigned y) {
            return data.data() + (edge * y / 1920) * pitch + (edge * x / 1920) * 8;
        };
        std::memset(at(138,135), 0x4a, 8);
        std::memset(at(423,137), 0x33, 8);
        StrandUniform::bindCloth(data.data(),pitch,edge);
        assert(*at(230,75)==0x4a);
        for (unsigned y=edge/12; y<edge/4; ++y)
            for (unsigned x=0; x<edge/4; ++x)
                assert(data[y*pitch+x*8]==0x55);
        if (edge >= 512)
        {
            assert(*at(294,148)==0x55 && *at(478,114)==0x4a);
            assert(*at(265,70)==0x4a && *at(291,211)==0x55);
            assert(*at(436,109)==0x33 && *at(450,117)==0x33);
            assert(*at(241,206)==0x55 && *at(271,223)==0x55);
        }
        // Keep the high leg opening and the original uncovered thigh.
        assert(*at(411,145)==0x55 && *at(355,172)==0x55 && *at(245,150)==0x55);
        assert(*at(176,106)==0x55 && *at(290,306)==0x55 && *at(394,231)==0x55);
        for (unsigned y=0; y<edge/4; ++y)
            for (unsigned i=edge*2; i<pitch; ++i) assert(data[y*pitch+i]==0x55);
        auto snapshot = data;
        StrandUniform::bindCloth(data.data(),pitch,edge);
        StrandUniform::bindCloth(data.data(),pitch,64);
        StrandUniform::bindCloth(data.data(),edge,edge);
        assert(snapshot==data);
    }
    puts("Strand suit UV coverage and pitch passed");
}
