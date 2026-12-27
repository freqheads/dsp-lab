// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_bounded_exp.hpp>
#include <cmath>
#include <cstdio>
int main() {
    namespace ex = dsp_lab::runtime::experimental;
    const double x = .25;
    double result = 0.;
    const bool accepted = ex::tryNormalDomainExp<9>(x, result);
    if (!accepted) result = std::exp(x); // preserve the caller's original fallback
    if (!std::isfinite(result) || result <= 0.) return 1;
    std::printf("Optional normal exp: %.17g, accepted=%d\n", result, int(accepted));
}
