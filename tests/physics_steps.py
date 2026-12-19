"""Compile the patch's actual motion loop using a deterministic physics stub."""
from pathlib import Path
src = (Path(__file__).resolve().parents[1] / 'source/fixes/fpsfixes.ixx').read_text()
print('#include <cmath>\n#include <cassert>\n#include <cstdint>')
print(src[src.index('static constexpr auto fFixedStep'):src.index('static SafetyHookInline shPhysWalking')])
print(src[src.index('struct FVector'):src.index('static void Step(void*')])
print('''
static int steps, stop;
static void Step(void* pawn, float dt, int) {
    ++steps;
    Location(pawn).X += dt;
    if (steps == stop) static_cast<uint8_t*>(pawn)[nOffsetPhysics] = 3;
}
''')
print(src[src.index('static void Advance('):src.index('// startNewPhysics')])
print('''
#include <initializer_list>
int main() {
    alignas(float) uint8_t a[256]{}, b[256]{};
    a[nOffsetPhysics] = b[nOffsetPhysics] = nPhysWalking;
    Advance(a, .01f, 0);
    stop = steps + 1;
    Advance(a, .12f, 0);
    assert(steps == stop && Physics(a) == 3);
    Location(b) = Location(a);
    Advance(b, .005f, 0);
    assert(steps == stop + 1);
    Advance(b, 8.5f * fFixedStep, 0);
    assert(steps == stop + 9);
    Advance(b, .6f * fFixedStep, 0);
    assert(steps == stop + 10);
    for (int fps : {30, 60, 120, 240}) {
        int base = steps;
        for(int i=0; i<fps; ++i) Advance(b, 1.f / fps, 0);
        assert(steps - base == 30);
    }
}
''')
