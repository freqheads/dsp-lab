#include <dsp_lab/runtime_paired_real_fft.hpp>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <limits>
#include <cfenv>
static bool forbid=false;static std::size_t allocations=0,checks=0,comparisons=0;
void* operator new(std::size_t n){if(forbid)++allocations;if(auto p=std::malloc(n))return p;throw std::bad_alloc();}
void operator delete(void*p)noexcept{std::free(p);}void operator delete(void*p,std::size_t)noexcept{std::free(p);}
static void require(bool b,const char* message){++checks;if(!b){std::fprintf(stderr,"FAIL %s check%zu\n",message,checks);std::exit(2);}}
using C=std::complex<double>;constexpr std::size_t M=8192;using A=std::array<C,M>;
using P=dsp_lab::runtime::PreparedRadix2FFT<M,double>;using F=dsp_lab::runtime::PairedRealFFT<M,double>;
static A l,r,a,b,w,refL,refR;static P plan;static double maxAbs=0,maxRelative=0,maxRoundtrip=0;
static std::uint64_t seed=0x81f00dcafebeefULL;
static double noise(){seed^=seed<<13;seed^=seed>>7;seed^=seed<<17;return double(seed>>11)*0x1p-53*2.-1.;}
static void compare(const A& x,const A& y,std::size_t n,double magnitude,const char* name){
 for(std::size_t i=0;i<n;++i){++comparisons;double e=std::abs(x[i]-y[i]);maxAbs=std::max(maxAbs,e);if(magnitude>0)maxRelative=std::max(maxRelative,e/magnitude);require(e<=3e-8*std::max(1e-300,magnitude)+3e-309,name);}}
static A scaledL,scaledR;
static std::FILE* transcript=nullptr;
static void emit(const A& x,const A& y,const A& scratch){
 const int env[2]={std::fegetround(),std::fetestexcept(FE_ALL_EXCEPT)};
 if(std::fwrite(env,sizeof(env),1,transcript)!=1||
    std::fwrite(x.data(),sizeof(C),M,transcript)!=M||
    std::fwrite(y.data(),sizeof(C),M,transcript)!=M||
    std::fwrite(scratch.data(),sizeof(C),M,transcript)!=M)std::exit(3);
}
int main(int argc,char**argv){if(argc!=2)return 4;transcript=std::fopen(argv[1],"wb");if(!transcript)return 5;require(plan.prepare(M),"prepare");forbid=true;
 for(auto n:{std::size_t(2),4ul,8ul,16ul,32ul,64ul,128ul,256ul,512ul,1024ul,2048ul,4096ul,8192ul,2ul})
 for(int kind=0;kind<9;++kind){
  double lm=0,rm=0;
  for(std::size_t i=0;i<M;++i){double x=0,y=0;if(i<n){
   switch(kind){case 0:x=noise();y=noise();break;case 1:x=noise();y=x;break;case 2:x=noise();y=-x;break;
   case 3:x=noise();break;case 4:y=noise();break;case 5:x=noise();y=noise()*1e-6;break;
   case 6:x=noise()*1e-100;y=noise()*1e-100;break;case 7:x=noise()*1e-300;y=noise()*1e-300;break;
   default:x=(i&1)?-1.:1.;y=.25;break;}}
   l[i]={x,0};r[i]={y,0};a[i]=b[i]={123.,456.};w[i]={NAN,NAN};lm=std::max(lm,std::abs(x));rm=std::max(rm,std::abs(y));}
  refL=l;refR=r;require(plan.runPrefix(refL,n),"oldL");require(plan.runPrefix(refR,n),"oldR");
  require(F::forward(plan,l.data(),r.data(),M,a.data(),b.data(),w.data(),M,n,16777216.),"forward");
  emit(a,b,w);
  scaledL=a;scaledR=b;
  require(F::inverse(plan,scaledL.data(),scaledR.data(),M,scaledL.data(),scaledR.data(),w.data(),M,n,16777216.,double(n)/2048.),"scaled inverse");
  emit(scaledL,scaledR,w);
  require(l[n%M]==(n<M?C{}:l[0]),"inputs kept");
  compare(a,refL,n,lm*double(n),"forwardL");compare(b,refR,n,rm*double(n),"forwardR");
  if(n<M)require(a[n]==C(123.,456.)&&b[n]==C(123.,456.),"suffix untouched");
  for(std::size_t k=0;k<n;++k){require(a[k]==std::conj(a[(n-k)%n]),"leftHermitian");require(b[k]==std::conj(b[(n-k)%n]),"rightHermitian");}
  require(F::inverse(plan,a.data(),b.data(),M,a.data(),b.data(),w.data(),M,n,16777216.),"inverse in-place");
  emit(a,b,w);
  for(std::size_t i=0;i<n;++i){maxRoundtrip=std::max(maxRoundtrip,std::abs(a[i]-l[i]));maxRoundtrip=std::max(maxRoundtrip,std::abs(b[i]-r[i]));}
  compare(a,l,n,lm,"roundtripL");compare(b,r,n,rm,"roundtripR");
 }
 // Preconditions and range/Hermitian rejection preserve BOTH caller outputs.
 for(std::size_t i=0;i<M;++i){l[i]={1,0};r[i]={.5,0};a[i]={3,4};b[i]={5,6};}
 const A beforeA=a,beforeB=b;
 auto unchanged=[&](){require(a==beforeA&&b==beforeB,"rejection transactional");emit(a,b,w);};
 require(!F::forward(plan,l.data(),r.data(),M,a.data(),a.data(),w.data(),M,64,16777216.),"outalias");unchanged();
 require(!F::forward(plan,l.data(),r.data(),M,a.data(),b.data(),l.data(),M,64,16777216.),"workalias");unchanged();
 require(!F::forward(plan,l.data(),r.data(),M,a.data(),b.data(),w.data(),M,63,16777216.),"badN");unchanged();
 require(!F::forward(plan,l.data(),r.data(),M,a.data(),b.data(),w.data(),32,64,16777216.),"shortwork");unchanged();
 r[3]={NAN,0};require(!F::forward(plan,l.data(),r.data(),M,a.data(),b.data(),w.data(),M,64,16777216.),"nan");unchanged();r[3]={.5,0};
 r[3]={0,1};require(!F::forward(plan,l.data(),r.data(),M,a.data(),b.data(),w.data(),M,64,16777216.),"complex source");unchanged();r[3]={.5,0};
 for(std::size_t i=0;i<64;++i)r[i]={1e-12,0};
 require(!F::forward(plan,l.data(),r.data(),M,a.data(),b.data(),w.data(),M,64,16777216.),"quiet ratio fallback");
 unchanged();
 l[0]={std::numeric_limits<double>::max(),0};require(!F::forward(plan,l.data(),r.data(),M,a.data(),b.data(),w.data(),M,64,16777216.),"bound");unchanged();l[0]={1,0};
 r[1]={.5,.25};require(!F::inverse(plan,l.data(),r.data(),M,a.data(),b.data(),w.data(),M,64,16777216.),"asymmetry");unchanged();
 plan.reset();require(!F::forward(plan,l.data(),r.data(),M,a.data(),b.data(),w.data(),M,64,16777216.),"resetinvalid");unchanged();
 require(plan.prepare(M),"reprepare");require(!plan.prepare(63),"badprepare");require(plan.size()==M,"prepare preserves");
 // Exact in-place and cross-input/output overlap are safe because gathering
 // finishes before publication; outputs themselves must remain disjoint.
 for(std::size_t i=0;i<M;++i){l[i]={noise(),0};r[i]={noise(),0};}refL=l;refR=r;
 require(F::forward(plan,l.data(),r.data(),M,r.data(),l.data(),w.data(),M,512,16777216.),"crossalias");
 require(F::inverse(plan,r.data(),l.data(),M,r.data(),l.data(),w.data(),M,512,16777216.),"inversecrossalias");
 compare(r,refL,512,1.,"crossL");compare(l,refR,512,1.,"crossR");
 emit(l,r,w);
 forbid=false;require(allocations==0,"noalloc");std::fclose(transcript);
 std::printf("{\"pass\":true,\"checks\":%zu,\"comparisons\":%zu,\"processing_allocations\":%zu,\"max_abs_error\":%.17g,\"max_error_over_input_peak_times_N\":%.17g,\"max_roundtrip_error\":%.17g}\n",checks,comparisons,allocations,maxAbs,maxRelative,maxRoundtrip);
}
