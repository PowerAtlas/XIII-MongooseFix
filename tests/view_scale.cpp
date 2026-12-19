#include <initializer_list>
#include "../source/display/view_scale.hpp"
#include <cassert>
#include <limits>
int main()
{
    using camera_input::scale;
    for (float a : {0.f, -1.f, 85.f, 105.f, std::numeric_limits<float>::quiet_NaN()})
        assert(scale(a, 85.f) == 1.f);
    for (int fps : {30, 60, 120, 144, 240})
        for (float a : {5.f, 15.f, 30.f, 60.f, 85.f})
        {
            double total = 0;
            for (int f = 0; f < fps; ++f)
                total += scale(a, 85.f) / fps;
            assert(std::abs(total / std::tan(a * 3.141592653589793 / 360.) -
                1. / std::tan(85 * 3.141592653589793 / 360.)) < 1e-6);
        }
}
