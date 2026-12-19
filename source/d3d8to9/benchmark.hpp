#pragma once
#include <algorithm>
#include <cstddef>

// A route is measured in wall time, even if a very fast machine fills
// the interval buffer before reaching three seconds.
struct BeachBenchmark
{
    // 60 FPS with 25% reserve: p95 frame time at or below 12.5 ms, each texture
    // cache at or below 75% of its budget. The Python tools parse these same
    // values from the log; tests/test_shared_constants.py guards the coupling.
    static constexpr double warmupMs = 6000, measureMs = 30000;
    static constexpr double p95TargetMs = 12.5, cacheReserve = .75;

    double warmup = 0, elapsed = 0, worst95 = 0, peak = 0;
    size_t frames = 0, hdPeak = 0, generatedPeak = 0;
    struct CacheEvents
    {
        bool deferred = false, failed = false;
        void Observe(CacheEvents events)
        {
            deferred |= events.deferred;
            failed |= events.failed;
        }
    };
    CacheEvents hdEvents{}, generatedEvents{};
    bool Pressure() const { return hdEvents.deferred || generatedEvents.deferred || hdEvents.failed || generatedEvents.failed; }

    void Sample(size_t hd, size_t generated, CacheEvents hdStatus, CacheEvents generatedStatus)
    {
        hdPeak = (std::max)(hdPeak, hd);
        generatedPeak = (std::max)(generatedPeak, generated);
        hdEvents.Observe(hdStatus);
        generatedEvents.Observe(generatedStatus);
    }

    bool Window(double ms, size_t count, double p95, double maximum)
    {
        if (warmup < warmupMs)
        {
            warmup += ms;
            return false;
        }
        elapsed += ms;
        frames += count;
        worst95 = (std::max)(worst95, p95);
        peak = (std::max)(peak, maximum);
        return elapsed >= measureMs;
    }

    const char* Advice(size_t hdBudget, size_t generatedBudget, bool economy = false, bool at2K = false) const
    {
        if (hdEvents.failed && generatedEvents.failed)
            return "Check HD and Generated DDS loads";
        if (hdEvents.failed)
            return "Check HD DDS loads";
        if (generatedEvents.failed)
            return "Check Generated DDS loads";
        if (hdEvents.deferred || hdPeak > hdBudget * cacheReserve)
            return "Try Classic textures";
        if (generatedEvents.deferred || generatedPeak > generatedBudget * cacheReserve)
            return at2K ? "Try AI Upscaling" : "Try Balanced, 2K detail";
        if (worst95 > p95TargetMs || elapsed > p95TargetMs * frames)
            return economy ? "Lower render resolution" : "Try Performance, MSAA off";
        return "Keep current settings";
    }
};
