module;

#include <common.hxx>

export module display;

import common;

// Stands in for source/display/display.ixx. The game keeps its own renderer and display mode; the
// mouse and field of view modules only need the picture's size, read off the window.
export std::atomic<int> nBackBufferWidth = 0;
export std::atomic<int> nBackBufferHeight = 0;

export MongooseFix::Event<>& onDeviceResetEvent()
{
    static MongooseFix::Event<> e;
    return e;
}

static std::atomic<bool> bStop = false;

static void WatchWindow()
{
    for (; !bStop; Sleep(250))
    {
        RECT rect{};
        auto hWindow = FindGameWindow();
        if (!hWindow || !GetClientRect(hWindow, &rect) || rect.right < 320 || rect.bottom < 240)
            continue;

        if (nBackBufferWidth.exchange(rect.right) != rect.right | nBackBufferHeight.exchange(rect.bottom) != rect.bottom)
            onDeviceResetEvent().executeAll();
    }
}

class Display
{
public:
    Display()
    {
        MongooseFix::onWinDrvInitEvent() += []() { std::thread(WatchWindow).detach(); };
        MongooseFix::onShutdownEvent() += []() { bStop = true; };
    }
} Display;
