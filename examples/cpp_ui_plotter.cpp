// SPDX-License-Identifier: MIT
#include <cstdio>
#include <dsp_lab/ui_plotter.hpp>

int main() {
    const auto geometry = dsp_lab::ui::scalarPlotterGeometry(
        .25, 0., 1., 0., 12., 100., dsp_lab::ui::PlotterDirection::Up);
    if (!geometry.valid)
        return 1;
    std::printf("line %g %g %g %g\n", geometry.lineStart.x, geometry.lineStart.y,
                geometry.lineEnd.x, geometry.lineEnd.y);
    std::printf("fill %g %g %g %g\n", geometry.fillRect.x, geometry.fillRect.y,
                geometry.fillRect.width, geometry.fillRect.height);
}
