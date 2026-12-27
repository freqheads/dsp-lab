// SPDX-License-Identifier: MIT
// Complete-pair/batch fallback contract, derived from independent owner050.
#include <dsp_lab/runtime_cached_power9_history.hpp>
#include <cstdio>
#include <cstdlib>
#include <memory>
namespace rt=dsp_lab::runtime;
static unsigned checks=0,forcedFallback=0;
#define REQUIRE(x) do{++checks;if(!(x)){std::fprintf(stderr,"FAIL %d %s\n",__LINE__,#x);std::exit(2);}}while(0)
using C=rt::CachedPower9History<rt::CachedPower9Evaluation::hornerFma,rt::CachedChebyshevBackend::neon>;
using Ref=rt::FloatStoredSincReader<double,64,1024,256>;
using Batch=std::array<C::Values,6>;
static constexpr std::array<double,6> ages{32.25,40.5,50.75,64.125,100.5,126.75};
static Batch guard(){Batch b;for(unsigned i=0;i<6;++i)b[i]={123.+i,-456.-i};return b;}
static bool original(const Ref& ref,const C::Histories& h,Batch& output){Batch next{};for(unsigned i=0;i<6;++i)for(unsigned channel=0;channel<2;++channel)if(!ref.readHistory(h[channel]->underlying(),h[channel]->capacity(),ages[i],next[i][channel]))return false;output=next;return true;}
static bool pairedCaller(C& c,const Ref& ref,const C::Histories& h,Batch& output,bool mutate,C::History& l,C::History& r){Batch staged{};const auto scope=c.beginReadSession(h);bool hit=bool(scope);if(hit)for(unsigned i=0;i<6;++i)if(!scope.tryReadTentative(ages[i],staged[i])){hit=false;break;}if(mutate){REQUIRE(l.write(.875f));REQUIRE(r.write(-.625f));}if(hit&&scope.validate()){output=staged;return true;}++forcedFallback;return original(ref,h,output);}
int main(){auto reader=std::make_unique<Ref>();REQUIRE(reader->prepare(1.,rt::SincPhaseInterpolation::linear));C::History l,r;REQUIRE(l.prepare(160,1.f));REQUIRE(r.prepare(160,1.f));C::Histories h{&l,&r};C c;REQUIRE(c.prepare(h,1.f,*reader));
 for(unsigned mode=0;mode<6;++mode){REQUIRE(l.reset());REQUIRE(r.reset());REQUIRE(c.reset(h));for(unsigned i=0;i<220;++i){const float a=float(int((i*37)%127)-63)/64.f;REQUIRE(l.write(a));REQUIRE(r.write(mode==1?0.f:-a));REQUIRE(c.pushAfterWrite(h));}
  Batch expected=guard(),actual=expected;
  if(mode==0){Batch before{};auto scope=c.beginReadSession(h);for(unsigned i=0;i<6;++i)REQUIRE(scope.tryReadTentative(ages[i],before[i]));REQUIRE(pairedCaller(c,*reader,h,actual,true,l,r));REQUIRE(original(*reader,h,expected));REQUIRE(std::memcmp(&expected,&actual,sizeof(actual))==0);REQUIRE(std::memcmp(&before,&actual,sizeof(actual))!=0);}
  else {if(mode>=2){float bad=mode==2?std::numeric_limits<float>::denorm_min():mode==3?std::numeric_limits<float>::infinity():mode==4?std::numeric_limits<float>::quiet_NaN():.5f;REQUIRE(l.write(.25f));REQUIRE(r.write(bad));if(mode!=5)REQUIRE(!c.pushAfterWrite(h));}
   bool wanted=true;if(mode==1){for(unsigned i=0;i<6;++i)REQUIRE(c.tryRead(h,ages[i],expected[i]));}else wanted=original(*reader,h,expected);const bool got=pairedCaller(c,*reader,h,actual,false,l,r);REQUIRE(wanted==got);REQUIRE(std::memcmp(&expected,&actual,sizeof(actual))==0);if(!got){const auto sentinel=guard();REQUIRE(std::memcmp(&actual,&sentinel,sizeof(actual))==0);}}
 }
 REQUIRE(forcedFallback==5);std::printf("{\"pass\":true,\"checks\":%u,\"forced_complete_paired_fallback_batches\":%u,\"actual_public_float_history_reader\":true,\"failed_second_channel_preserves_whole_batch\":true,\"raw_only_staged_output_never_published\":true,\"timing\":false}\n",checks,forcedFallback);}
