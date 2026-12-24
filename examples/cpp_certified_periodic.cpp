// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_resampling_float.hpp>
#include <array>
#include <memory>
int main(){
    using namespace dsp_lab::runtime;
    using Table=CertifiedFloatPeriodicTable<128>;
    Table left,right;
    if(!left.beginWrite(128)||!right.beginWrite(128))return 1;
    for(int i=0;i<128;++i){if(!left.append(.25f)||!right.append(-.5f))return 2;}
    auto reader=std::make_unique<FloatStoredSincReader<double,64,1024,128>>();
    if(!reader->prepare(.45,SincPhaseInterpolation::linear))return 3;
    std::array<double,2> output{};
    const std::array<const Table*,2> tables{&left,&right};
    if(!reader->readCertifiedFloatPeriodicsWithPolicy<SincMixedPrecision::float32Fma,
            SincMixedBackend::neon4,2>(tables,127.25,output))return 4;
    auto borrow=left.borrow();left.reset();
    return borrow.valid()?5:0;
}
