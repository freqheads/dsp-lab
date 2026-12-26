// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_resampling_float.hpp>
#include <array>
#include <cfenv>
#include <cstdio>
#include <memory>

int main(){
    namespace rt=dsp_lab::runtime;
    // SETUP: the host owns the RNE contract for setup and processing. Large
    // owning readers and coefficient preparation stay outside the callback.
    if(std::fegetround()!=FE_TONEAREST)return 1;
    using Reader=rt::PreparedFloatDeltaSincReader<double,64,1024,256>;
    auto reader=std::make_unique<Reader>();
    if(!reader->prepare(.63,rt::SincPhaseInterpolation::linear,
            rt::SincFloatDeltaPolicy::roundToNearestLifetime))return 2;
    std::array<float,257> table{};table.fill(.125f);
    // PROCESS: borrowed views must stay within the owner's lifetime. No FP-mode
    // query, allocation, coefficient preparation or next-row subtraction here.
    const auto view=reader->withCoordinatePolicies<
        rt::SincGeometryPolicy::exactIntegerWhenAvailable,
        rt::SincPeriodicWrapPolicy::skipWrappedNormal>();
    double result=0.;
    if(!view.readPeriodicWithPolicy<rt::SincMixedPrecision::float32Fma,
            rt::SincMixedBackend::neon4>(table.data(),table.size(),127.125,result))return 3;
    std::printf("prepared_slopes=%d payload_bytes=%zu owner_bytes=%zu value=%.17g\n",
        reader->preparedFloatDeltasReady(),Reader::preparedDeltaBytes,sizeof(Reader),result);
    // Readiness describes arithmetic eligibility, not a CPU/deadline result.
}
