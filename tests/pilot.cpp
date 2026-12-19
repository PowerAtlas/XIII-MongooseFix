#undef NDEBUG
#include <cassert>
#include <string_view>
#include "../source/d3d8to9/benchmark.hpp"
#include "../source/d3d8to9/beach_material.hpp"
using namespace std::literals;
int main()
{
    BeachBenchmark b;
    for (int i = 0; i < 2; ++i)
        assert(!b.Window(3000, 20, 200, 300));
    for (int i = 0; i < 10; ++i)
        assert(b.Window(3000, 240, 12.5, 14) == (i == 9));
    assert(b.frames == 2400 && b.peak == 14 && b.worst95 == 12.5);
    b.Sample(96, 768, {}, {});
    assert(b.Advice(128, 1024) == "Keep current settings"sv);
    b.Sample(88, 769, {}, {});
    assert(b.Advice(128, 1024) == "Try Balanced, 2K detail"sv);
    assert(b.Advice(128, 1024, false, true) == "Try AI Upscaling"sv);
    b = {};
    b.worst95 = 12.51;
    assert(b.Advice(128, 1024) == "Try Performance, MSAA off"sv);
    assert(b.Advice(128, 1024, true) == "Lower render resolution"sv);
    b.Sample(97, 0, {}, {});
    assert(b.Advice(128, 1024) == "Try Classic textures"sv);
    b = {};
    b.Sample(0, 0, {}, {true, false});
    assert(b.Pressure() && b.Advice(128, 1024) == "Try Balanced, 2K detail"sv);
    b.Sample(0, 0, {}, {false, true});
    assert(b.Advice(128, 1024) == "Check Generated DDS loads"sv);
    b.Sample(0, 0, {false, true}, {});
    assert(b.Advice(128, 1024) == "Check HD and Generated DDS loads"sv);
    b = {};
    b.Sample(0, 0, {false, true}, {});
    assert(b.Advice(128, 1024) == "Check HD DDS loads"sv);
    b = {};
    b.Sample(0, 0, {true, false}, {});
    assert(b.Advice(128, 1024) == "Try Classic textures"sv);
    static_assert(MaterialFor(0xED8C00B1C7EE24BAull)==BeachMaterial::Wood);
    static_assert(MaterialFor(0x5AD25B497A874ABBull)==BeachMaterial::Rock);
    static_assert(MaterialFor(0x156FB4B3208358BBull)==BeachMaterial::Metal);
    static_assert(MaterialFor(0xCBDF8EEA1C44E46Eull)==BeachMaterial::GlassReflection);
    static_assert(MaterialFor(0xCE56D365E912A225ull)==BeachMaterial::Water);
    static_assert(MaterialFor(0x668A846AE2663163ull)==BeachMaterial::Sky);
    static_assert(MaterialFor(0x5A9CDDC515488D45ull)==BeachMaterial::Original);
    static_assert(MaterialFor(0)==BeachMaterial::Original);
}
