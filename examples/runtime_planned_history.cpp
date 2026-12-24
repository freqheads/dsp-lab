#include <dsp_lab/runtime_cmsis_fir_f32.hpp>
#include <array>
#include <cassert>
#include <cstring>
int main(){
 using K=dsp_lab::runtime::CmsisFirF32;
 K a,b,bad,empty;const std::vector<float> taps{.01f,.02f,.03f,.04f,.8f,.04f,.03f,.02f,.01f};
 a.configure(taps,64,2);b.configure(taps,64,2);auto altered=taps;altered[1]=-.02f;bad.configure(altered,64,2);
 std::array<float,64>x{},z{},o{},p{};for(int i=0;i<64;++i){x[i]=(i%7-3)*.125f;z[i]=.31f;}
 assert(a.process(x.data(),o.data(),64));assert(b.process(z.data(),p.data(),64));
 assert(!empty.copySignalHistoryFrom(empty));assert(!b.copySignalHistoryFrom(bad));assert(b.copySignalHistoryFrom(a));assert(a.copySignalHistoryFrom(a));
 assert(a.process(x.data(),o.data(),64));assert(b.process(x.data(),p.data(),64));assert(std::memcmp(o.data(),p.data(),32*sizeof(float))==0);
 using P=dsp_lab::runtime::PolyphaseFirF32<K>;P l,r;l.configure(taps,2,32);r.configure(taps,2,32);
 assert(l.process(x.data(),o.data(),32));assert(r.process(z.data(),p.data(),32));assert(r.signalPlanCompatibleWith(l));assert(r.copySignalHistoryFrom(l));
 assert(l.process(x.data(),o.data(),32));assert(r.process(x.data(),p.data(),32));assert(std::memcmp(o.data(),p.data(),64*sizeof(float))==0);
}
