#include <dsp_lab/runtime_pair.hpp>
#include <dsp_lab/runtime_idle.hpp>
#include <array>
#include <cassert>
int main() {
    using namespace dsp_lab::runtime;
    const DoublePair gain(0.5, 0.25), signal(0.8, -0.8);
    const auto output = gain * signal;
    assert(output[0] == 0.4 && output[1] == -0.2);
    ExactZeroInputCache<double> idle;
    const std::array<double, 2> before{{0., 0.}}, after{{0., 0.}};
    idle.observe(0., before, after, 0.);
    assert(idle.canReuse(0.) && idle.output() == 0.);
    idle.invalidate(); // Before any dependency/state change.
}
