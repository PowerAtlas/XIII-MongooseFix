// Standalone Win32 test: cl /std:c++20 /EHsc tests\frame_window.cpp
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <cstdio>
#include "../source/d3d8to9/frame_window.hpp"

int main()
{
    FrameWindow w;
    assert(!w.Add(0) && !w.Add(-1) && w.count == 0);
    for (int i = 1; i <= 120; ++i)
        assert(w.Add(25) == (i == 120));
    assert(w.elapsed == 3000 && 1000 * w.count / w.elapsed == 40);
    assert(w.Percentile(99) == 25);
    w.Reset();
    for (int i = 0; i < 100; ++i)
        assert(w.Add(i == 99 ? 1500 : (i < 5 ? 20 : 15)) == (i == 99));
    assert(w.Percentile(95) == 20 && w.Percentile(99) == 20 && w.Percentile(100) == 1500);
    w.Reset();
    assert(w.Add(3500) && w.Percentile(95) == 3500);
    w.Reset();
    for (int i = 1; i <= 2048; ++i)
        assert(w.Add(1) == (i == 2048));
    assert(w.count == 2048 && w.elapsed == 2048);
    assert(w.Add(1) && w.count == 2048);  // full window reports complete without writing past the end
    puts("Frame windows passed");
}
