#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <cstdio>
#include "../source/graphics/profiles.h"

namespace gp = graphics_profile;

struct Ini
{
    gp::Values values{ 2, 2, 1, 6, 4096 };
    int reads = 0;
    int ReadInteger(std::string_view section, std::string_view key, int)
    {
        assert(section == "Graphics" && gp::field(key) >= 0);
        ++reads;
        return values[gp::field(key)];
    }
};

int main()
{
    Ini ini;
    const gp::Values expected[]{
        ini.values, {0, 0, 0, 0, 0}, {2, 0, 0, 0, 2048}, {4, 0, 1, 0, 2048},
        {8, 0, 1, 8, 2048}, {16, 4, 1, 8, 4096}
    };
    for (int i = 1; i <= 5; ++i)
    {
        char number[]{static_cast<char>('0' + i), 0};
        assert(gp::parse(number) == i && gp::parse(gp::presets[i].name) == i);
        assert(gp::read(ini, i) == expected[i]);
    }
    assert(!ini.reads && gp::parse("3   // Balanced") == 3);
    for (auto bad : {"", "0", "ClassicX", "Custom", "42", "-1", "3.5", "Unknown"})
        assert(!gp::parse(bad) && gp::read(ini, gp::parse(bad)) == ini.values);
    for (auto other : {"TexturePack", "DirectXVersion", "HudSize", "Cutscenes", "ProfileBackground",
                       "InternalResolutionX", "MaxFrameRate", "VSync"})
        assert(gp::field(other) == -1);
    ini.values[4] = 123;
    assert(gp::read(ini, 0)[4] == 0 && gp::read(ini, 100)[4] == 0);
    puts("Graphics profile tests passed");
}
