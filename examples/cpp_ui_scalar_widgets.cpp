// SPDX-License-Identifier: MIT
#include <cstdio>
#include <dsp_lab/ui_scalar_widgets.hpp>

int main() {
    using namespace dsp_lab::ui;
    const auto cap = scalarMeterCapGeometry(.25, 0., 1., 5., 100., ScalarDirection::Up, 3.);
    const auto bar = scalarColourBarGeometry(.25, 9., 104.);
    if (!cap.valid || !bar.valid)
        return 1;
    std::printf("cap %g %g %g %g\n", cap.rect.x, cap.rect.y, cap.rect.width, cap.rect.height);
    std::printf("bar %g %g %g %g\n", bar.rect.x, bar.rect.y, bar.rect.width, bar.rect.height);
}
