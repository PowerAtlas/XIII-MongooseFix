#pragma once
#include <vector>

// Single producer and game-thread consumer, serialised by the caller.
// Keep per-packet cursor motion until pressure, reserving room for buttons.
struct RawQueue
{
    struct Event { int nKey, nAction; float fDelta; };
    static constexpr int limit = 512, axis = 4, press = 1, release = 3;
    std::vector<Event> events;
    unsigned held = 0, delivered = 0;
    RawQueue() { events.reserve(limit); }

    void motion(int key, float delta)
    {
        if (events.size() >= limit - 32)
        {
            for (auto it = events.rbegin(); it != events.rend(); ++it)
            {
                if (it->nAction != axis) break;
                if (it->nKey == key) { it->fDelta += delta; return; }
            }
        }
        if (events.size() < limit - 3) events.push_back({key, axis, delta});
    }

    // Mouse buttons are the bit values 1, 2 and 4. A press must always
    // leave enough slots for releasing every held button, even across drains.
    void button(int key, bool down)
    {
        if (down == bool(held & key) || (down && events.size() >= limit - 3)) return;
        if (down) held |= key;
        else held &= ~key;
        events.push_back({key, down ? press : release, 0});
    }
    void wheel(int key)
    {
        if (events.size() > limit - 5) return;
        events.push_back({key, press, 0});
        events.push_back({key, release, 0});
    }
    void drain(std::vector<Event>& pending, bool focused)
    {
        pending.clear();
        if (!focused)
        {
            events.clear();
            for (int k : {1, 2, 4}) if (delivered & k) events.push_back({k, release, 0});
            held = 0;
        }
        delivered = held;
        pending.swap(events);
    }
};
