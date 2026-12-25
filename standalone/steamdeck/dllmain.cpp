#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <filesystem>
#include <mutex>

import common;
import settings;
import logging;
import display;
import fov;
import rawmouse;
import controller;
import mongoosemenu;

// The full Mongoose Fix has all of this built in, and hooking twice would double every input.
static bool MongooseFixInstalled(HMODULE self)
{
    wchar_t path[MAX_PATH]{};
    GetModuleFileNameW(self, path, MAX_PATH);
    std::error_code error;
    const auto folder = std::filesystem::path(path).parent_path();
    for (const auto& place : { folder, folder / L"plugins", folder.parent_path() })
        if (std::filesystem::exists(place / L"XIIIMongooseFix.asi", error)) return true;
    return false;
}

static HMODULE hSelf = nullptr;

extern "C" void __declspec(dllexport) InitializeASI()
{
    std::call_once(CallbackHandler::flag, []()
    {
        if (MongooseFixInstalled(hSelf))
        {
            LogWarn("XIII Mongoose Fix found, it already contains the Steam Deck fix. Nothing to do.");
            return;
        }

        CallbackHandler::RegisterCallback([]()
        {
            CSettings::ReadIniSettings();
            MongooseFix::onInitEvent().executeAll();
        });
        CallbackHandler::RegisterCallback(L"Engine.dll", []() { MongooseFix::onEngineInitEvent().executeAll(); });
        CallbackHandler::RegisterCallback(L"GUI.dll", []() { MongooseFix::onGUIInitEvent().executeAll(); });
        CallbackHandler::RegisterCallback(L"Core.dll", []() { MongooseFix::onCoreInitEvent().executeAll(); });
        CallbackHandler::RegisterCallback(L"WinDrv.dll", []() { MongooseFix::onWinDrvInitEvent().executeAll(); });
    });
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID)
{
    if (reason == DLL_PROCESS_ATTACH)
    {
        hSelf = hModule;
        // Ultimate ASI Loader calls InitializeASI itself. Nothing else does.
        if (!IsUALPresent()) InitializeASI();
    }
    if (reason == DLL_PROCESS_DETACH)
        MongooseFix::onShutdownEvent().executeAll();
    return TRUE;
}
