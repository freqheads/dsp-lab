// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_vital.hpp>
#include <array>
#ifdef NDEBUG
#undef NDEBUG  // Contract checks must also execute in a Release CMake build.
#endif
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>

namespace {
std::uint32_t bits(float value) {
  std::uint32_t result;
  std::memcpy(&result, &value, sizeof(result));
  return result;
}

void check(const std::array<float, 4>& from,
           const std::array<float, 4>& to,
           const std::array<float, 4>& fraction) {
  const auto savedFrom = from;
  const auto savedTo = to;
  const auto savedFraction = fraction;
  const auto result = dsp_lab::runtime::vitalInterpolate4(from, to, fraction);
  for (std::size_t i = 0; i < result.size(); ++i) {
    const float delta = to[i] - from[i];
    const float product = delta * fraction[i];
    const float expected = from[i] + product;
    assert(bits(result[i]) == bits(expected));
  }
  assert(std::memcmp(from.data(), savedFrom.data(), sizeof(from)) == 0);
  assert(std::memcmp(to.data(), savedTo.data(), sizeof(to)) == 0);
  assert(std::memcmp(fraction.data(), savedFraction.data(), sizeof(fraction)) == 0);
}
}  // namespace

int main() {
  static_assert(noexcept(dsp_lab::runtime::vitalInterpolate4({}, {}, {})));
  check({{0.f, 2.f, -2.f, 4.f}}, {{4.f, 6.f, 2.f, -4.f}}, {{0.f, .25f, .5f, 1.f}});
  check({{-0.f, 0.f, -1.f, 1.f}}, {{0.f, -0.f, 1.f, -1.f}}, {{0.f, 1.f, -.5f, 1.5f}});
  const float tiny = std::numeric_limits<float>::denorm_min();
  check({{tiny, -tiny, 0.f, tiny * 4.f}}, {{tiny * 4.f, tiny, -tiny, 0.f}}, {{0.f, .5f, 1.f, .25f}});

  // Every input has ordinary float alignment, deliberately not SIMD alignment.
  struct alignas(16) Unaligned {
    float padding;
    std::array<float, 4> values;
  };
  Unaligned from{0.f, {{-2.f, 3.f, -4.f, 5.f}}};
  Unaligned to{0.f, {{2.f, -3.f, 4.f, -5.f}}};
  Unaligned fraction{0.f, {{0.f, .25f, .5f, 1.f}}};
  assert(reinterpret_cast<std::uintptr_t>(from.values.data()) % 16 == 4);
  check(from.values, to.values, fraction.values);

  std::uint32_t state = 0x12345678u;
  auto next = [&state]() {
    state = state * 1664525u + 1013904223u;
    return static_cast<float>(static_cast<int>(state & 0xffffu) - 32768) / 32768.f;
  };
  for (unsigned caseIndex = 0; caseIndex < 4096; ++caseIndex) {
    std::array<float, 4> lower{}, upper{}, weight{};
    for (std::size_t lane = 0; lane < 4; ++lane) {
      lower[lane] = next() * 64.f;
      upper[lane] = next() * 64.f;
      weight[lane] = next();
    }
    check(lower, upper, weight);
  }

  // Nonfinite inputs are not contained or normalized by this low-level API.
  const float nan = std::numeric_limits<float>::quiet_NaN();
  const auto nonfinite = dsp_lab::runtime::vitalInterpolate4(
      {{nan, 0.f, 0.f, 0.f}}, {{1.f, 1.f, 1.f, 1.f}}, {{.5f, 0.f, .5f, 1.f}});
  assert(std::isnan(nonfinite[0]));
  assert(nonfinite[1] == 0.f && nonfinite[2] == .5f && nonfinite[3] == 1.f);
}
