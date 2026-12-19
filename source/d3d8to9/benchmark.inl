// Device thread only, except for invalidation by the settings watcher.
static BeachBenchmark route;
static bool running = false;
static std::atomic<bool> changed{false}, capped{true}, economical{false};
static constexpr size_t summaryBytes = 96;			// one short line for the menu footer
static constexpr ULONGLONG autoStartDelayMs = 5000;	// MONGOOSE_BENCHMARK waits this long after launch
static char summary[summaryBytes]{};
struct CacheBaseline
{
    uint64_t deferred, failures, failedBinds;
    explicit CacheBaseline(const Cache& cache)
        : deferred(cache.deferred), failures(cache.failures), failedBinds(cache.failedBinds) {}
    BeachBenchmark::CacheEvents Since(const Cache& cache) const
    {
        return {cache.deferred != deferred, cache.failures != failures || cache.failedBinds != failedBinds};
    }
};
static CacheBaseline startHD(hd), startGenerated(generated);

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
    static bool autoStart = EnvOn("MONGOOSE_BENCHMARK");  // cleared once it fires
    static const ULONGLONG first = GetTickCount64();
    const bool pressed = (down && !held) || (autoStart && GetTickCount64() - first >= autoStartDelayMs);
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
        startHD = CacheBaseline(hd);
        startGenerated = CacheBaseline(generated);
    }
    running = true;
    Status("Running - 60 FPS + 25% reserve. F10 stops");
    return true;
}

static void FinishBenchmark()
{
    running = false;
    const auto fps = 1000 * route.frames / route.elapsed;
    auto advice = route.Advice(hd.budget, generated.budget, economical.load(), maxGeneratedEdge <= 2048);
#ifdef MONGOOSE_FRAME_POLICY
    if (mongoose_hitch_class(route.peak) && std::strcmp(advice, "Keep current settings") == 0)
    {
        snprintf(summary, sizeof(summary), "%.0f FPS - %.0f ms spike, repeat test", fps, route.peak);
    }
    else
#endif
        snprintf(summary, sizeof(summary), "%.0f FPS - %s", fps, advice);
    if (route.worst95 > BeachBenchmark::p95TargetMs || route.elapsed > BeachBenchmark::p95TargetMs * route.frames)
        Log("Benchmark: If already using Performance, disable extra lighting and reduce render resolution");
    Log("Benchmark cache: hd_deferred=%d hd_load_error=%d generated_deferred=%d generated_load_error=%d",
        route.hdEvents.deferred, route.hdEvents.failed, route.generatedEvents.deferred, route.generatedEvents.failed);
    Log("Benchmark: %s, seconds=%.2f worst_p95_ms=%.2f max_ms=%.2f hd_bytes=%zu generated_bytes=%zu pressure=%d",
        summary, route.elapsed / 1000, route.worst95, route.peak, route.hdPeak, route.generatedPeak, route.Pressure());
}
