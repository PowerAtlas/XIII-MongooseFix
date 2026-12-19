"""Emit a standalone C++20 test for the actual game binding commands."""
from pathlib import Path

source = (Path(__file__).resolve().parents[1] / 'source/input/controller.ixx').read_text()
start = source.index('static constexpr const char* aButtonBindings')
end = source.index('static PadState DecodePad', start)
print(r'''
#include <algorithm>
#include <cassert>
#include <format>
#include <string>
#include <vector>
static int selectedLayout;
constexpr int PREF_PADLAYOUT = 0;
struct { int GetInt(int) { return selectedLayout; } } MongooseFixSettings;
static std::vector<std::string> calls;
static void *logObject, **ppGLog = &logObject;
static void (*pStaticExec)(const char*, void*);
static int optimized;
static void (*pOptimizeInputBindings)(void*) = [](void*) { ++optimized; };
''')
print(source[start:end])
print(r'''
int main() {
    int first, second;
    ApplyBindings(&first, &first);
    assert(appliedLayout == -1);
    pStaticExec = [](const char* command, void*) { calls.emplace_back(command); };
    ApplyBindings(nullptr, &first);
    assert(calls.empty());
    for (int i = 0; i < 4; ++i) {
        selectedLayout = i;
        calls.clear();
        ApplyBindings(&first, &first);
        auto has = [](const char* s) { return std::count(calls.begin(), calls.end(), s) == 1; };
        assert(has(i & 1 ? "SET Input JoyX Axis aTurn" : "SET Input JoyX Axis aStrafe"));
        assert(has(i & 1 ? "SET Input JoyU Axis aStrafe" : "SET Input JoyU Axis aTurn"));
        assert(has(i < 2 ? "SET Input Joy1 Jump" : "SET Input Joy1 Grab"));
        assert(has("SET Input JoyV Axis aLookup"));
        assert(has("SET Input JoyY Axis aBaseY"));
        calls.clear();
        ApplyBindings(&first, &first);
        assert(calls.empty() && optimized == i + 1);
    }
    ApplyBindings(&second, &first);
    assert(optimized == 5 && boundViewport == &second);
    ApplyBindings(&second, &second);
    assert(optimized == 6 && boundPlayer == &second);
    selectedLayout = -5;
    ApplyBindings(&second, &first);
    assert(appliedLayout == 0 && optimized == 7);
}
''')
# Check the actual DirectAxis feed as well as the SET commands. Movement
# compensation must follow the horizontal axis when switching layouts.
start = source.index('    const auto fLookScale = fInputRange')
end = source.index('    for (size_t i = 0; i < nButtonCount;', start)
print(r'''
struct TestAxes {
    TestAxes() {
        int viewport;
        auto pViewport = &viewport;
        boundViewport = pViewport;
        void* pInput = nullptr;
        constexpr int nKeyJoyX=0, nKeyJoyY=1, nKeyJoyU=2, nKeyJoyV=3;
        constexpr float fInputRange=100, fEngineAxisScale=10, fFrameFactor=.25f, fFrameDelta=1.f/240;
        for (int layout=0; layout<4; layout++) {
            appliedLayout = layout;
            for (int stick=0; stick<4; stick++) {
                float axes[4]{};
                auto pDirectAxis = [&](void*, int axis, float value, float dt) {
                    assert(dt == fFrameDelta);
                    axes[axis] = value;
                };
                struct { float fLeftX, fLeftY, fRightX, fRightY; } state{
                    float(stick==0),float(stick==1),float(stick==2),float(stick==3)};
''')
print(source[start:end])
print(r'''
                const bool goofy = layout % 2;
                float expected[] = { goofy ? 10.f : 40.f, 40.f, goofy ? 40.f : 10.f, -10.f };
                for(int i=0; i<4; ++i)
                    assert(axes[i] == (i == stick ? expected[i] : 0));
            }
        }
        boundViewport = nullptr;
        appliedLayout = -1;
    }
} testAxes;
''')
