// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime.hpp>
#include <cstdlib>
#include <array>
#include <iostream>
#include <type_traits>
namespace rt = dsp_lab::runtime;
using C = rt::FixedSecondOrder24Q22Coefficients;
using S = rt::FixedSecondOrder24Q22State;
static_assert(noexcept(rt::fixedSecondOrder24Q22(0, C{}, std::declval<S&>())));
static_assert(noexcept(std::declval<S&>().reset()));
static_assert(std::is_trivially_copyable_v<S>);
std::int32_t oracle(std::int32_t x, const C& c, S& s) {
    const std::int64_t sum = std::int64_t(c.b0)*x + std::int64_t(c.b1)*s.input1
        + std::int64_t(c.b2)*s.input2 + std::int64_t(c.f1)*s.output1
        + std::int64_t(c.f2)*s.output2;
    constexpr std::int64_t d = 4194304;
    auto q = sum/d; const auto r = std::abs(sum%d);
    if (r*2>d || (r*2==d && q%2!=0)) q += sum<0 ? -1 : 1;
    q = q < -8388608 ? -8388608 : (q > 8388607 ? 8388607 : q);
    s.input2=s.input1; s.input1=x; s.output2=s.output1;
    s.output1=static_cast<std::int32_t>(q); return s.output1;
}
void require(bool b) { if (!b) std::abort(); }
void contracts() {
    std::array<std::int32_t, 2049> inputs{};
    std::uint32_t rng=418;
    for (auto& x: inputs) {
        rng=rng*1664525u+1013904223u;
        x=static_cast<std::int32_t>(rng&0xffffffu)-8388608;
    }
    const std::array<C,4> cs{{{2097152,0,0,2097152,0},
        {8388607,-8388608,8388607,-8388608,8388607},
        {0,4194304,0,0,0},{0,0,0,0,0}}};
    std::array<std::array<std::int32_t,2049>,2> outputs{};
    for (unsigned block: {1u,7u,64u,256u,2049u}) {
        std::array<S,2> a{}, e{};
        for (unsigned start=0;start<inputs.size();start+=block)
            for (unsigned i=start;i<start+block && i<inputs.size();++i) {
                if (i==333 || i==777) { a[0].reset(); a[0].reset(); e[0]={}; }
                for (unsigned ch=0;ch<2;++ch) {
                    const auto x=ch ? inputs[i]/2:inputs[i];
                    const auto& c=cs[(i/47)%4];
                    const auto y=rt::fixedSecondOrder24Q22(x,c,a[ch]);
                    require(y==oracle(x,c,e[ch]));
                    require(a[ch].input1==e[ch].input1 && a[ch].input2==e[ch].input2
                        && a[ch].output1==e[ch].output1 && a[ch].output2==e[ch].output2);
                    if (block==1) outputs[ch][i]=y; else require(outputs[ch][i]==y);
                }
            }
    }
}
int main() {
    contracts();
    C c; S s; std::int32_t x;
    while (std::cin >> c.b0 >> c.b1 >> c.b2 >> c.f1 >> c.f2 >> x
                    >> s.input1 >> s.input2 >> s.output1 >> s.output2) {
        const auto y = rt::fixedSecondOrder24Q22(x, c, s);
        std::cout << y << ' ' << s.input1 << ' ' << s.input2 << ' '
                  << s.output1 << ' ' << s.output2 << '\n';
        auto copy = s;
        s.reset(); s.reset();
        if (s.input1 || s.input2 || s.output1 || s.output2) std::abort();
        if (copy.input1 != x || copy.output1 != y) std::abort();
    }
    return std::cin.eof() ? 0 : 1;
}
