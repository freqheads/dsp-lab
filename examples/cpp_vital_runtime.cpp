// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_vital.hpp>
#include <array>
#include <iostream>

int main() {
  const std::array<float, 4> from{{0.f, 2.f, -2.f, 4.f}};
  const std::array<float, 4> to{{4.f, 6.f, 2.f, -4.f}};
  const std::array<float, 4> fraction{{0.f, .25f, .5f, 1.f}};
  const auto result = dsp_lab::runtime::vitalInterpolate4(from, to, fraction);
  for (const auto value : result) std::cout << value << ' ';
  std::cout << '\n';
}
