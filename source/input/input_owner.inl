#pragma once
#include <cstdint>

// Game thread only. Sticks are already dead-zone corrected. Re-arm each
// stick independently so a held direction cannot steal the pointer back.
struct InputOwner
{
    bool left = false, right = false;
    uint16_t buttons = 0, suppressed = 0;
    float dx = 0, dy = 0;
    uint64_t since = 0;

    static bool gesture(bool& active, float x, float y)
    {
        const float magnitude = x*x + y*y;
        if (magnitude < .0004f) active = false;
        if (active || magnitude < .0025f) return false;
        return active = true;
    }

    bool pad(float lx, float ly, float rx, float ry, uint16_t down)
    {
        const bool startLeft = gesture(left, lx, ly);
        const bool startRight = gesture(right, rx, ry);
        const bool pressed = (down & ~buttons) != 0;
        buttons = down;
        suppressed &= down;
        if (!pressed && !startLeft && !startRight) return false;
        dx = dy = 0;
        return true;
    }

    // A stick or button is in the player's hand right now.
    bool held() const { return left || right || buttons; }

    void mouse()
    {
        suppressed = buttons;
        dx = dy = 0;
    }

    bool movement(bool horizontal, float value, uint64_t now)
    {
        if (now - since > 100)
        {
            since = now;
            dx = dy = 0;
        }
        (horizontal ? dx : dy) += value;
        return dx*dx + dy*dy >= 9;
    }
};
