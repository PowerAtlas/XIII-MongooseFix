// Device thread only, except for invalidation by the settings watcher.
static BeachBenchmark route;
static bool running = false;
static std::atomic<bool> changed{false}, capped{true}, economical{false};
static char summary[96]{};
static uint64_t startDeferred = 0, startFailures = 0;

void BenchmarkSettings(bool limited, bool economy)
{
    economical = economy;
    capped = limited;
    changed = true;
}

const char *BenchmarkStatus() { return summary[0] ? summary : nullptr; }

static void Status(const char *text)
{
    snprintf(summary, sizeof(summary), "%s", text);
    Log("Benchmark: %s", summary);
}

static bool UpdateBenchmark(IDirect3DDevice9 *device, HRESULT result)
{
    static bool held = false;
    const bool down = (GetAsyncKeyState(VK_F10) & 0x8000) != 0;
    // Optional unattended start for an explicit map launch. Never repeat.
    static bool autoStart = [] {
        char value[2]{};
        return GetEnvironmentVariableA("MONGOOSE_BENCHMARK", value, 2) == 1 && value[0] == '1';
    }();
    static const ULONGLONG first = GetTickCount64();
    const bool pressed = (down && !held) || (autoStart && GetTickCount64() - first >= 5000);
    if (pressed)
        autoStart = false;
    held = down;
    const bool invalid = changed.exchange(false);
    if (invalid && !running)
        summary[0] = 0;
    if (!running && !pressed)
        return false;
    DWORD pid = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &pid);
    const bool active = pid == GetCurrentProcessId() && SUCCEEDED(result);
    if (running && (pressed || invalid || !active))
    {
        running = false;
        Status("Cancelled - F10 to retry");
        return true;
    }
    if (!pressed || !active)
        return false;
    if (capped)
    {
        Status("Disable VSync and FPS limit first");
        return false;
    }
    D3DDEVICE_CREATION_PARAMETERS creation{};
    IDirect3D9 *api = nullptr;
    D3DADAPTER_IDENTIFIER9 adapter{};
    if (SUCCEEDED(device->GetCreationParameters(&creation)) &&
        SUCCEEDED(device->GetDirect3D(&api)) && api)
    {
        if (SUCCEEDED(api->GetAdapterIdentifier(creation.AdapterOrdinal, 0, &adapter)))
            Log("Benchmark: reported D3D adapter %s", adapter.Description);
        api->Release();
    }
    route = {};
    {
        std::lock_guard lock(mHD);
        startDeferred = hd.deferred + generated.deferred;
        startFailures = hd.failures + generated.failures;
    }
    running = true;
    Status("Running - 60 FPS + 25% reserve. F10 stops");
    return true;
}

static void FinishBenchmark()
{
    running = false;
    const auto fps = 1000 * route.frames / route.elapsed;
    snprintf(summary, sizeof(summary), "%.0f FPS - %s", fps, route.Advice(hd.budget, generated.budget, economical.load()));
    if (route.worst95 > 12.5 || route.elapsed > 12.5 * route.frames)
        Log("Benchmark: If already using Performance, disable extra lighting and reduce render resolution");
    Log("Benchmark: %s, seconds=%.2f worst_p95_ms=%.2f max_ms=%.2f hd_bytes=%zu generated_bytes=%zu pressure=%d",
        summary, route.elapsed / 1000, route.worst95, route.peak, route.hdPeak, route.generatedPeak, route.pressure);
}
