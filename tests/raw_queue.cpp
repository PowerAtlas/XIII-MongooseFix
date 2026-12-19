#include "../source/input/raw_queue.inl"
#include <cassert>

int main()
{
    RawQueue q;
    std::vector<RawQueue::Event> p;
    p.reserve(q.limit);
    for (int i = 0; i < 8192; ++i) {
        q.motion(228, 1);
        q.motion(229, -2);
    }
    q.button(1, true);
    q.button(2, true);
    q.button(4, true);
    for (int i = 0; i < 200; ++i) q.wheel(236);
    for (int k : {1, 2, 4}) q.button(k, false);
    q.drain(p, true);
    assert(p.size() <= q.limit);
    float x = 0, y = 0;
    int mask = 0;
    for (auto e : p) {
        if (e.nKey == 228) x += e.fDelta;
        else if (e.nKey == 229) y += e.fDelta;
        else if (e.nKey == 236) mask ^= 8;
        else mask ^= e.nKey;
    }
    assert(x == 8192 && y == -16384 && mask == 0);
    q.button(1, true);
    q.drain(p, true);
    q.motion(228, 100);
    q.button(1, false);
    q.drain(p, false);
    assert(p.size() == 1 && p[0].nKey == 1 && p[0].nAction == q.release);
    for (int i = 0; i < 2000; ++i) {
        q.button(1, true);
        q.button(1, false);
        q.wheel(237);
    }
    q.drain(p, true);
    assert(p.size() <= q.limit && p.size() % 2 == 0);
    for (unsigned i = 0; i < p.size(); i += 2)
        assert(p[i].nKey == p[i+1].nKey && p[i].nAction == 1 && p[i+1].nAction == 3);
}
