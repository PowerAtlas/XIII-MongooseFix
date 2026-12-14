#pragma once
#include <algorithm>
#include <cstddef>

// A route is measured in wall time, even if a very fast machine fills
// the interval buffer before reaching three seconds.
struct BeachBenchmark
{
    double warmup = 0, elapsed = 0, worst95 = 0, peak = 0;
    size_t frames = 0, hdPeak = 0, generatedPeak = 0;
    bool pressure = false;

    void Sample(size_t hd, size_t generated, bool failed)
    {
        hdPeak = (std::max)(hdPeak, hd);
        generatedPeak = (std::max)(generatedPeak, generated);
        pressure |= failed;
    }

    bool Window(double ms, size_t count, double p95, double maximum)
    {
        if (warmup < 6000)
        {
            warmup += ms;
            return false;
        }
        elapsed += ms;
        frames += count;
        worst95 = (std::max)(worst95, p95);
        peak = (std::max)(peak, maximum);
        return elapsed >= 30000;
    }

    const char* Advice(size_t hdBudget, size_t generatedBudget, bool economy = false) const
    {
        if (pressure || hdPeak > hdBudget * .75)
            return "Try Classic textures";
        if (worst95 > 12.5 || elapsed > 12.5 * frames)
            return economy ? "Lower render resolution" : "Try Performance, MSAA off";
        if (generatedPeak > generatedBudget * .75)
            return "Try Balanced, 2K detail";
        return "Keep current settings";
    }
};
