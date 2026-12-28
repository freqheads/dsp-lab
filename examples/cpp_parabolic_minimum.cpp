#include <dsp_lab/runtime_parabolic_minimum.hpp>
#include <cstdio>

int main() {
    // q(x)=1/64+(x-1/4)^2/8, observed at -1,0,+1.
    const auto result = dsp_lab::runtime::experimental::refineParabolicMinimum3Point(
        27./128., 3./128., 11./128., -.5, .5);
    if (!result.usable || !result.refined()) return 1;
    std::printf("{\"refined\":true,\"offset\":%.17g,\"value\":%.17g}\n", result.offset, result.value);
}
