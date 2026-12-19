"""Emit a Windows test of startup and cache behavior with a fake network."""
from pathlib import Path
src = (Path(__file__).resolve().parents[1] / 'source/core/updatecheck.ixx').read_text()
print(r'''
#include <windows.h>
#include <fstream>
#include <filesystem>
#include <ctime>
#include <string>
#include <cassert>
#include <atomic>
#include <array>
static constexpr auto szInstalledVersion = "2.0.0";
static constexpr auto nCacheTTLSeconds = 86400;
static std::filesystem::path GetCachePath(){ return L"test-update.tmp"; }
static const wchar_t szTitle[] = L"test";
static std::atomic<int> calls{}, prompts{};
static HANDLE gate;
static bool success;
static bool QueryLatestVersion(std::string& latest){
    ++calls;
    WaitForSingleObject(gate, 4000);
    if (!success) return false;
    latest = "3.0";
    return true;
}
static void ShowUpdateMessage(std::string, std::string, bool&){ ++prompts; }
''')
print(src[src.index('static std::array<unsigned, 3> ParseVersion'):src.index('static std::filesystem::path GetCachePath')])
print(src[src.index('static bool LoadCache'):src.index('// Every failure')])
print(src[src.index('static DWORD WINAPI RefreshCache'):src.index('// Main thread, so the game')])
print(r'''
int main(){
    assert(CompareVersion("v2.3.10","2.3.9") > 0);
    assert(CompareVersion("2.3.147","2.4.0") < 0);
    assert(CompareVersion("V1","1.0.0") == 0);
    assert(FormatVersion("2.3.12")==L"v2.3.12");
    assert(!std::filesystem::exists(GetCachePath()));
    gate = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    assert(gate);
    for (int attempt=1; attempt<=2; ++attempt){
        success = attempt == 2;
        ResetEvent(gate);
        auto now = GetTickCount64();
        CheckForUpdates();
        assert(GetTickCount64()-now < 2000);
        SetEvent(gate);
        bool fresh = false;
        std::string a,b,c;
        for(int i=0;i<200 && !fresh;i++) {
            Sleep(10);
            LoadCache(a,b,fresh,c);
        }
        assert(fresh && calls==attempt && prompts==0);
        CheckForUpdates();
        CheckForUpdates();
        assert(calls==attempt && prompts==(success ? 1 : 0));
        if(!success) std::ofstream(GetCachePath()) << "1\n" << time(nullptr)-1900 << "\n\n2.0.0\n\nretry\n";
    }
    CloseHandle(gate);
    std::filesystem::remove(GetCachePath());
}
''')
