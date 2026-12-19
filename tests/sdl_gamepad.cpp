#ifdef NDEBUG
#undef NDEBUG
#endif
#include <windows.h>
#include <xinput.h>
#include <filesystem>
#include <cstdint>
#include <cassert>
#include <cstdio>
#include "../source/input/gamepad.inl"

// The isolated test DLL must not have a physical pad attached. SDL3 3.2 ABI.
struct VirtualDevice {
    uint32_t size = sizeof(VirtualDevice);
    uint16_t type = 1, reserved{}, vendor{}, product{}, axes = 6, buttons = 15;
    uint16_t balls{}, hats{}, touch{}, sensors{}, pad[2]{};
    uint32_t buttonMask = 0x7fff, axisMask = 63;
    const char* name = "Mongoose Test";
    void* slots[11]{};
};

int main(int argc, char** argv) {
    OptionalGamepad pad;
    XINPUT_GAMEPAD input{};
    assert(!pad.Start("SDL3.dll"));
    assert(!pad.Read(input, 0));
    if (argc < 2) { puts("missing SDL fallback passed"); return 0; }
    auto path = std::filesystem::absolute(argv[1]);
    // Keep virtual assertions deterministic with an actual controller connected.
    for (auto key : {"SDL_XINPUT_ENABLED", "SDL_DIRECTINPUT_ENABLED", "SDL_JOYSTICK_HIDAPI",
                     "SDL_JOYSTICK_RAWINPUT", "SDL_JOYSTICK_WGI", "SDL_JOYSTICK_GAMEINPUT"})
        SetEnvironmentVariableA(key, "0");
    assert(pad.Start(path));
    auto lib = GetModuleHandleW(L"SDL3.dll");
    assert(lib);
    auto attach = reinterpret_cast<uint32_t(*)(const VirtualDevice*)>(GetProcAddress(lib,"SDL_AttachVirtualJoystick"));
    auto detach = reinterpret_cast<bool(*)(uint32_t)>(GetProcAddress(lib,"SDL_DetachVirtualJoystick"));
    auto open = reinterpret_cast<void*(*)(uint32_t)>(GetProcAddress(lib,"SDL_OpenJoystick"));
    auto close = reinterpret_cast<void(*)(void*)>(GetProcAddress(lib,"SDL_CloseJoystick"));
    auto setButton = reinterpret_cast<bool(*)(void*,int,bool)>(GetProcAddress(lib,"SDL_SetJoystickVirtualButton"));
    auto setAxis = reinterpret_cast<bool(*)(void*,int,int16_t)>(GetProcAddress(lib,"SDL_SetJoystickVirtualAxis"));
    assert(attach && detach && open && close && setButton && setAxis);
    for (unsigned attempt=0;attempt<2;attempt++){
        VirtualDevice spec;
        auto id = attach(&spec);
        assert(id);
        auto joy = open(id);
        assert(joy);
        assert(pad.Read(input,1000+attempt*2000));
        assert(setButton(joy,0,true) && setButton(joy,14,true));
        assert(setAxis(joy,0,18000) && setAxis(joy,1,-32768) && setAxis(joy,2,-20000) && setAxis(joy,3,11111));
        assert(setAxis(joy,4,-32768) && setAxis(joy,5,32767));
        assert(pad.Read(input,1100+attempt*2000));
        assert(input.wButtons==(XINPUT_GAMEPAD_A|XINPUT_GAMEPAD_DPAD_RIGHT));
        assert(input.sThumbLX==18000 && input.sThumbLY==32767);
        assert(input.sThumbRX==-20000 && input.sThumbRY==-11111);
        assert(input.bLeftTrigger==0 && input.bRightTrigger==255);
        assert(setButton(joy,0,false));
        assert(pad.Read(input,1200+attempt*2000));
        assert(input.wButtons==XINPUT_GAMEPAD_DPAD_RIGHT);
        close(joy);
        assert(detach(id));
        assert(!pad.Read(input,1300+attempt*2000));
    }
    pad.Disconnect();
    puts("SDL3 virtual pad, buttons, axes, triggers and reconnect passed");
}
