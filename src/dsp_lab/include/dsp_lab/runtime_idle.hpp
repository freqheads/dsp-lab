// SPDX-License-Identifier: MIT
#pragma once
#include <cmath>
#include <cstring>
#include <type_traits>

namespace dsp_lab::runtime {
// Certify one exact zero-input fixed point of a caller-owned recurrence.
// The caller must compare ALL state and invalidate whenever coefficients,
// state, arithmetic policy or other recurrence dependencies change. No epsilon,
// tail reset, state extrapolation or timing assumptions are involved.
template <class Input,class Result=Input> class ExactZeroInputCache {
    static_assert(std::is_floating_point_v<Input>);
    static_assert(std::is_trivially_copyable_v<Result>);
public:
    bool canReuse(Input input) const noexcept {
        return certified && input==Input(0) && !std::signbit(input);
    }
    const Result& output() const noexcept {return held;}
    bool valid() const noexcept {return certified;}
    void invalidate() noexcept {certified=false;}
    template<class State>
    void observe(Input input,const State& before,const State& after,const Result& result) noexcept {
        static_assert(std::is_trivially_copyable_v<State>);
        certified=input==Input(0) && !std::signbit(input) &&
            std::memcmp(&before,&after,sizeof(State))==0;
        held=result;
    }
private:
    Result held{};
    bool certified=false;
};
} // namespace dsp_lab::runtime
