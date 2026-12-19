#pragma once
#include <cmath>

namespace camera_input
{
    // At the optical axis, pixels per degree vary inversely with tan(horizontal FOV / 2).
    // Only compensate narrower projections. Preserve authored speed at normal and wider angles.
    inline float scale(float angle, float normal)
    {
        if (!(normal > 0.0f && normal < 180.0f && angle >= 1.0f && angle < normal))
            return 1.0f;
        constexpr double halfRadians = 3.14159265358979323846 / 360.0;
        return static_cast<float>(std::tan(angle * halfRadians) / std::tan(normal * halfRadians));
    }
}
