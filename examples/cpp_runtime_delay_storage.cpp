// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_delay.hpp>
#include <cstdio>

int main(){
    dsp_lab::runtime::DelayLine<double,float> delay;
    delay.prepare(8192); // setup only
    double checksum=0;
    for(unsigned i=0;i<16384;++i){
        checksum+=delay.read(1234.0001); // double coordinate/interpolation
        delay.write(i%97==0?.125:0.); // storage explicitly rounded to Float32
    }
    std::printf("Float32 retained samples / double processing checksum %.17g\n",checksum);
    // This is a mechanism example, not a sound-equivalence or CPU benchmark.
}
