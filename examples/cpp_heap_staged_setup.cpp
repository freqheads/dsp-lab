// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_cached_power9_history.hpp>
#include <cstdio>
#include <memory>
int main(){
 namespace rt=dsp_lab::runtime;
 using Reader=rt::FloatStoredSincReader<double,64,1024,256>;
 using Cache=rt::CachedPower9History<rt::CachedPower9Evaluation::estrinFma,rt::CachedChebyshevBackend::portableFma>;
 auto reader=std::make_unique<Reader>();
 if(!reader->prepareHeapStaged(1.,rt::SincPhaseInterpolation::linear))return 1;
 Cache::History left,right;
 if(!left.prepare(160,8.f)||!right.prepare(160,8.f))return 2;
 const Cache::Histories owners{&left,&right};Cache cache;
 // Serialized setup only. A false staging result or existing cache allocation
 // exception must be handled before admitting audio processing.
 if(!cache.prepareHeapStaged(owners,8.f,*reader))return 3;
 for(unsigned i=0;i<320;++i)
  if(!left.write(.125f)||!right.write(-.25f)||!cache.pushAfterWrite(owners))return 4;
 Cache::Values output{};if(!cache.tryRead(owners,64.25,output))return 5;
 std::printf("heap-staged setup; stereo output %.17g %.17g; no performance claim\n",output[0],output[1]);
}
