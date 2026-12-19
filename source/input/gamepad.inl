#pragma once

// Only an explicitly installed private SDL3 is considered. No DLL search
// through the working directory. XInput stays available when SDL is absent.
class OptionalGamepad
{
    struct Gamepad;
    using ID = uint32_t;
    using Axis = int;
    using Button = int;
    HMODULE library = nullptr;
    Gamepad* pad = nullptr;
    uint64_t nextSearch = 0;
    bool (__cdecl *init)(uint32_t) = nullptr;
    void (__cdecl *update)() = nullptr;
    void (__cdecl *events)(bool) = nullptr;
    void (__cdecl *joystickEvents)(bool) = nullptr;
    ID* (__cdecl *list)(int*) = nullptr;
    void (__cdecl *release)(void*) = nullptr;
    Gamepad* (__cdecl *open)(ID) = nullptr;
    void (__cdecl *close)(Gamepad*) = nullptr;
    bool (__cdecl *connected)(Gamepad*) = nullptr;
    int16_t (__cdecl *axis)(Gamepad*, Axis) = nullptr;
    bool (__cdecl *button)(Gamepad*, Button) = nullptr;
    bool (__cdecl *rumble)(Gamepad*, uint16_t, uint16_t, uint32_t) = nullptr;

    template<class T>
    bool Resolve(T& fn, const char* name)
    {
        fn = reinterpret_cast<T>(GetProcAddress(library, name));
        return fn != nullptr;
    }

public:
    bool Start(const std::filesystem::path& path)
    {
        if (library) return true;
        if (!path.is_absolute() || GetModuleHandleW(L"SDL3.dll")) return false;
        library = LoadLibraryExW(path.c_str(), nullptr,
            LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (!library) return false;
        constexpr uint32_t gamepadSubsystem = 0x2000;
        if (!Resolve(init, "SDL_InitSubSystem") || !Resolve(update, "SDL_UpdateGamepads")
            || !Resolve(events, "SDL_SetGamepadEventsEnabled") || !Resolve(joystickEvents, "SDL_SetJoystickEventsEnabled")
            || !Resolve(list, "SDL_GetGamepads") || !Resolve(release, "SDL_free")
            || !Resolve(open, "SDL_OpenGamepad") || !Resolve(close, "SDL_CloseGamepad")
            || !Resolve(connected, "SDL_GamepadConnected") || !Resolve(axis, "SDL_GetGamepadAxis")
            || !Resolve(button, "SDL_GetGamepadButton") || !Resolve(rumble, "SDL_RumbleGamepad")
            || !init(gamepadSubsystem))
        {
            FreeLibrary(library);
            library = nullptr;
            return false;
        }
        // XIII has no SDL event loop. Poll state explicitly.
        events(false);
        joystickEvents(false);
        return true;
    }

    bool Read(XINPUT_GAMEPAD& out, uint64_t now)
    {
        if (!library) return false;
        update();
        if (pad && !connected(pad))
        {
            close(pad);
            pad = nullptr;
            nextSearch = 0;
        }
        if (!pad && now >= nextSearch)
        {
            nextSearch = now + 500;
            int count = 0;
            auto ids = list(&count);
            for (int i = 0; ids && i < count && !pad; ++i) pad = open(ids[i]);
            release(ids);
        }
        if (!pad) return false;

        // SDL_GamepadButton from SOUTH through DPAD_RIGHT. Guide is reserved.
        static constexpr WORD buttons[] = {
            XINPUT_GAMEPAD_A, XINPUT_GAMEPAD_B, XINPUT_GAMEPAD_X, XINPUT_GAMEPAD_Y,
            XINPUT_GAMEPAD_BACK, 0, XINPUT_GAMEPAD_START, XINPUT_GAMEPAD_LEFT_THUMB,
            XINPUT_GAMEPAD_RIGHT_THUMB, XINPUT_GAMEPAD_LEFT_SHOULDER, XINPUT_GAMEPAD_RIGHT_SHOULDER,
            XINPUT_GAMEPAD_DPAD_UP, XINPUT_GAMEPAD_DPAD_DOWN, XINPUT_GAMEPAD_DPAD_LEFT, XINPUT_GAMEPAD_DPAD_RIGHT
        };
        out = {};
        for (int i = 0; i < static_cast<int>(std::size(buttons)); ++i)
            if (buttons[i] && button(pad, i)) out.wButtons |= buttons[i];
        const auto up = [](int v) { return static_cast<SHORT>(v == -32768 ? 32767 : -v); };
        const auto trigger = [](int v) { return static_cast<BYTE>(v < 0 ? 0 : v * 255 / 32767); };
        out.sThumbLX = axis(pad, 0);
        out.sThumbLY = up(axis(pad, 1));
        out.sThumbRX = axis(pad, 2);
        out.sThumbRY = up(axis(pad, 3));
        out.bLeftTrigger = trigger(axis(pad, 4));
        out.bRightTrigger = trigger(axis(pad, 5));
        return true;
    }

    bool Vibrate(WORD left, WORD right, DWORD duration)
    {
        if (!pad) return false;
        rumble(pad, left, right, duration);
        return true;
    }

    void Disconnect()
    {
        if (pad) close(pad);
        pad = nullptr;
    }
};
