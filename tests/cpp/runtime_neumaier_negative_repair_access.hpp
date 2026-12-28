// SPDX-License-Identifier: MIT
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <new>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
#if defined(__aarch64__)
#include <arm_neon.h>
#endif
// Test-only access control seam; included standard headers are already guarded.
// Runtime class source, layout, expressions and production compiler flags stay unchanged.
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wkeyword-macro"
#endif
#define private public
#if defined(__clang__)
#pragma clang diagnostic pop
#endif
#include <dsp_lab/runtime_pitch_neumaier.hpp>
#undef private
using namespace dsp_lab::runtime;
using Deferred=NeumaierRollingYin<RollingYinBackend::neon4,RollingYinLagUpdate::deferred8>;
using Eager=NeumaierRollingYin<RollingYinBackend::neon4,RollingYinLagUpdate::eager>;
static void require(bool ok,const char* label){if(!ok){std::fprintf(stderr,"FAIL %s\n",label);std::exit(2);}}
// Deliberate arithmetic-failure injection with generic synthetic history.
// All raw sums except the repaired lag are setup values, not a batch oracle.
// At lag4 the exact W8 positive-term sum is (0.375-0.25)^2=2^-6.
template<class T> static T fixture(){
 T t;RollingYinConfig c;c.sampleRate=8000.;c.minHz=1000.;c.maxHz=2000.;c.windowSamples=8;c.estimateCadence=8;c.silenceRms=1.e-5;t.prepare(c);
 t.write_=0;t.count_=t.required_+1;t.result_.samplesSeen=49;t.result_.ready=true;t.result_.updated=true;
 std::fill(t.history_.begin(),t.history_.end(),.25);t.history_.back()=.375;
 for(std::size_t lag=1;lag<=t.maximumLag_+1;++lag){t.differences_[lag].high=1.;t.differences_[lag].low=0.;t.nonzeroPairs_[lag]=8;}
 t.differences_[4].high=1.;t.differences_[4].low=-0x1.0000000000001p0;t.nonzeroPairs_[4]=1;
 t.energy_.high=0x1.28p-1;t.energy_.low=0.;t.nonzeroEnergy_=8;
 t.estimate();require(!t.result_.voiced&&t.result_.updated&&t.result_.estimateSample==49&&std::isnan(t.normalized_[0]),"fixture ordinary negative rejection invalidates whole curve");return t;
}
template<class T> static std::vector<std::uint64_t> snapshot(const T&t){
 std::vector<std::uint64_t> v;v.reserve(10000);
 auto integer=[&](auto x){v.push_back(static_cast<std::uint64_t>(x));};auto number=[&](double x){std::uint64_t bits;std::memcpy(&bits,&x,8);v.push_back(bits);};
 number(t.config_.sampleRate);number(t.config_.minHz);number(t.config_.maxHz);integer(t.config_.windowSamples);number(t.config_.threshold);number(t.config_.silenceRms);integer(t.config_.estimateCadence);
 integer(t.result_.ready);integer(t.result_.voiced);integer(t.result_.updated);number(t.result_.frequencyHz);number(t.result_.periodSamples);number(t.result_.confidence);number(t.result_.rms);integer(t.result_.samplesSeen);integer(t.result_.estimateSample);
 for(auto x:t.history_){number(x);}
 for(auto x:t.normalized_){number(x);}
 for(const auto&x:t.differences_){number(x.high);number(x.low);}for(auto x:t.nonzeroPairs_){integer(x);}
 number(t.energy_.high);number(t.energy_.low);integer(t.minimumLag_);integer(t.maximumLag_);integer(t.required_);integer(t.write_);integer(t.count_);integer(t.sinceEstimate_);integer(t.nonzeroEnergy_);number(t.maximumInput_);integer(t.prepared_);
 if constexpr(T::lagUpdatePolicy==RollingYinLagUpdate::deferred8){integer(t.pending_);}
 return v;
}
