"""Emit a stand-alone C++ test for HUD marker and comic portal scaling."""
from pathlib import Path

src = (Path(__file__).resolve().parents[1] / "source/ui/hudscale.ixx").read_text()


def section(start, end):
    pos = src.index(start)
    return src[pos:src.index(end, pos)]


print(r"""
#undef NDEBUG
#include <algorithm>
#include <atomic>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>

#ifndef _MSC_VER
#define __fastcall
#endif

enum { PREF_HUDSCALING, PREF_HUDSIZE };
struct {
    int size;
    int GetInt(int key) const { return key == PREF_HUDSIZE ? size : 1; }
} MongooseFixSettings{};

struct SafetyHookInline {
    void (*render)(uint8_t*);
    template<class T> void thiscall(uint8_t* canvas, void*, void*) { render(canvas); }
    template<class T> void thiscall(uint8_t*, uint8_t* canvas) { render(canvas); }
};
static SafetyHookInline shHudPostRender{};
""")
print(section("static constexpr auto nOffsetOrgX", "// __thiscall:"))
print(section("static std::atomic<bool> bHudPass", "static bool bStringRun"))
print(section("struct CanvasBox", "static CanvasBox ClampToMenuBox"))
print(section("static SafetyHookInline shDrawPortalExec", "// The loading thread"))
print(section("static constexpr auto nSixSenseSlots", "static float* SixSensePositions"))
print(r"""
float markers[nSixSenseSlots * nVectorFloats]{};
static float* SixSensePositions(uint8_t* hud) { return hud ? markers : nullptr; }
""")
print(section("static void __fastcall HudPostRender", "// UGUIController::NativePostRender"))
print(r"""
static bool nearValue(float a, float b) { return std::abs(a - b) < 0.001f; }

static float expectedScale;
static bool insidePortal;
static int portalsRendered;

static void RenderPortal(uint8_t* canvas)
{
    // A picture-in-picture camera renders its own HUD at a different size.
    WriteBox(canvas, {1280, 720, 1280, 720});
    insidePortal = true;
    HudPostRender(nullptr, nullptr, canvas);
    insidePortal = false;
}

static void RenderHud(uint8_t* canvas)
{
    assert(bHudPass.load());
    const auto box = SaveBox(canvas);
    const auto scale = fHudScale.load();
    if (insidePortal) {
        assert(nearValue(box.fClipY * scale, 720));
        assert(nearValue(box.fClipX * scale, 1280));
        ++portalsRendered;
        return;
    }
    assert(nearValue(scale, expectedScale));
    assert(nearValue(box.fClipY * scale, 2160));
    assert(nearValue(box.fClipX * scale, 3840));
    DrawPortalExec(canvas, nullptr, nullptr, nullptr);
    assert(bHudPass.load());
    assert(nearValue(fHudScale.load(), scale));
    assert(nearValue(SaveBox(canvas).fClipX, box.fClipX));
    assert(nearValue(SaveBox(canvas).fClipY, box.fClipY));
    // The full-screen pass continues with all five projected marker positions.
    for (int i = 0; i < nSixSenseSlots; ++i) {
        assert(nearValue(markers[3*i] * fHudScale.load(), 3600.0f - i * 120.0f));
        assert(nearValue(markers[3*i+1] * fHudScale.load(), 2100.0f - i * 60.0f));
        assert(markers[3*i+2] == i);
    }
}

int main()
{
    shHudPostRender.render = RenderHud;
    shDrawPortalExec.render = RenderPortal;
    alignas(8) uint8_t canvas[128]{};
    WriteBox(canvas, {3840, 2160, 3840, 2160});
    for (int i = 0; i < nSixSenseSlots; ++i) {
        markers[3*i] = 3600.0f - i * 120.0f;
        markers[3*i+1] = 2100.0f - i * 60.0f;
        markers[3*i+2] = static_cast<float>(i);
    }
    float before[sizeof(markers)/sizeof(float)];
    std::memcpy(before, markers, sizeof(markers));
    for (int size : {50, 80, 100}) {
        MongooseFixSettings.size = size;
        expectedScale = 4.5f * size / 100;
        portalsRendered = 0;
        HudPostRender(canvas, nullptr, canvas);
        assert(portalsRendered == 1);
        assert(!bHudPass.load());
        assert(SaveBox(canvas).nSizeX == 3840 && SaveBox(canvas).nSizeY == 2160);
        assert(std::memcmp(before, markers, sizeof(markers)) == 0);
    }
    puts("4K HUD, nested portal and marker restore passed at 50, 80 and 100 percent");
}
""")
