#include <dsp_lab/runtime_accumulator_flags.hpp>
#include <array>
#include <cassert>
#include <cstdlib>
#include <iostream>
#include <new>
#include <optional>
#include <random>
#include <type_traits>
static bool forbidAllocation=false;
void* operator new(std::size_t size){if(forbidAllocation)std::abort();if(auto*p=std::malloc(size?size:1))return p;throw std::bad_alloc();}
void* operator new[](std::size_t size){return ::operator new(size);}
void operator delete(void*p)noexcept{std::free(p);}void operator delete[](void*p)noexcept{std::free(p);}
#if defined(__cpp_sized_deallocation)
void operator delete(void*p,std::size_t)noexcept{std::free(p);}void operator delete[](void*p,std::size_t)noexcept{std::free(p);}
#endif
namespace rt=dsp_lab::runtime;using Value=rt::Dsp56300Accumulator56;
struct Row{unsigned scaling;std::uint64_t mask;std::array<std::uint64_t,4>pattern;};
// Independent oracle operates on a conceptual unbounded bus BEFORE limiting,
// then compares its fraction bits22/21 using integer division. In particular,
// do not saturate the bus: the up three-quarter witness is limited on output.
bool busFractionGrowth(std::uint64_t raw, unsigned mode) {
 const auto bus = mode==0x400 ? raw/(1ULL<<25)
                : mode==0x800 ? raw/(1ULL<<23) : raw/(1ULL<<24);
 return (bus/(1ULL<<22))%2 != (bus/(1ULL<<21))%2;
}
struct Witness {std::uint64_t a,b;unsigned sr;bool expectedA,expectedB;};
// Exact34 predeclared synthetic inputs qualified with unmodified NXP Suite56
// VERSION6.4.4 on unprotected56362. A/Y0 and symmetric B/Y0, null, peer-only,
// incomingS and explicit up-mode limiting controls; vendor model, not hardware.
// Full raw/log/protocol provenance remains in the separate private evidence.
constexpr std::array<Witness,34> witnesses{{
 {0x00200000000000ULL,0x00000000000000ULL,0x000303u,true,false}, // 0 a quarter
 {0x00600000000000ULL,0x00000000000000ULL,0x000303u,false,false}, // 1 a three-quarters
 {0x00000000000000ULL,0x00000000000000ULL,0x000303u,false,false}, // 2 a null
 {0x00000000000000ULL,0x00400000000000ULL,0x000303u,false,true}, // 3 a peer-only
 {0x00000000000000ULL,0x00000000000000ULL,0x000383u,false,false}, // 4 a incoming-S1-null
 {0x00100000000000ULL,0x00000000000000ULL,0x000703u,false,false}, // 5 a one-eighth
 {0x00800000000000ULL,0x00000000000000ULL,0x000703u,true,false}, // 6 a one
 {0x00400000000000ULL,0x00000000000000ULL,0x000703u,true,false}, // 7 a half
 {0x00000000000000ULL,0x00000000000000ULL,0x000703u,false,false}, // 8 a null
 {0x00000000000000ULL,0x00900000000000ULL,0x000703u,false,true}, // 9 a peer-only
 {0x00000000000000ULL,0x00000000000000ULL,0x000783u,false,false}, // 10 a incoming-S1-null
 {0x00200000000000ULL,0x00000000000000ULL,0x000b03u,true,false}, // 11 a quarter
 {0x00600000000000ULL,0x00000000000000ULL,0x000b03u,true,false}, // 12 a three-quarters-limited
 {0x00300000000000ULL,0x00000000000000ULL,0x000b03u,false,false}, // 13 a three-eighths
 {0x00000000000000ULL,0x00000000000000ULL,0x000b03u,false,false}, // 14 a null
 {0x00000000000000ULL,0x00500000000000ULL,0x000b03u,false,true}, // 15 a peer-only
 {0x00000000000000ULL,0x00000000000000ULL,0x000b83u,false,false}, // 16 a incoming-S1-null
 {0x00000000000000ULL,0x00200000000000ULL,0x000303u,false,true}, // 17 b quarter
 {0x00000000000000ULL,0x00600000000000ULL,0x000303u,false,false}, // 18 b three-quarters
 {0x00000000000000ULL,0x00000000000000ULL,0x000303u,false,false}, // 19 b null
 {0x00400000000000ULL,0x00000000000000ULL,0x000303u,true,false}, // 20 b peer-only
 {0x00000000000000ULL,0x00000000000000ULL,0x000383u,false,false}, // 21 b incoming-S1-null
 {0x00000000000000ULL,0x00100000000000ULL,0x000703u,false,false}, // 22 b one-eighth
 {0x00000000000000ULL,0x00800000000000ULL,0x000703u,false,true}, // 23 b one
 {0x00000000000000ULL,0x00400000000000ULL,0x000703u,false,true}, // 24 b half
 {0x00000000000000ULL,0x00000000000000ULL,0x000703u,false,false}, // 25 b null
 {0x00900000000000ULL,0x00000000000000ULL,0x000703u,true,false}, // 26 b peer-only
 {0x00000000000000ULL,0x00000000000000ULL,0x000783u,false,false}, // 27 b incoming-S1-null
 {0x00000000000000ULL,0x00200000000000ULL,0x000b03u,false,true}, // 28 b quarter
 {0x00000000000000ULL,0x00600000000000ULL,0x000b03u,false,true}, // 29 b three-quarters-limited
 {0x00000000000000ULL,0x00300000000000ULL,0x000b03u,false,false}, // 30 b three-eighths
 {0x00000000000000ULL,0x00000000000000ULL,0x000b03u,false,false}, // 31 b null
 {0x00500000000000ULL,0x00000000000000ULL,0x000b03u,true,false}, // 32 b peer-only
 {0x00000000000000ULL,0x00000000000000ULL,0x000b83u,false,false}, // 33 b incoming-S1-null
}};
int main(){
 // Check the function with its declared optional argument types; an implicit
 // optional converting constructor has a separate exception specification.
 static_assert(noexcept(rt::classifyDsp56300TransferGrowth56(std::optional<Value>{},std::optional<Value>{})));
 static_assert(std::is_trivially_copyable_v<rt::Dsp56300TransferGrowth56>);
 constexpr std::uint64_t rawMask=0xffffffffffffffULL;
 for (const auto&w:witnesses) {
  const auto result=rt::classifyDsp56300TransferGrowth56(Value{w.a,w.sr},Value{w.b,w.sr});
  assert(result && result->aGrowth==w.expectedA && result->bGrowth==w.expectedB);
 }
 // Literal pairs from the independently qualified scaling table. Other raw56
 // bits, including sign and extension, vary independently of these pairs.
 const std::array<Row,3>rows{{
  {0,0x600000000000ULL,{{0,0x200000000000ULL,0x400000000000ULL,0x600000000000ULL}}},
  {0x400,0xc00000000000ULL,{{0,0x400000000000ULL,0x800000000000ULL,0xc00000000000ULL}}},
  {0x800,0x300000000000ULL,{{0,0x100000000000ULL,0x200000000000ULL,0x300000000000ULL}}}
 }};
 constexpr std::array<bool,4>wanted{{false,true,true,false}};
 std::mt19937_64 rng(0x563005ca1eULL);unsigned checks=0;forbidAllocation=true;
 for(const auto&row:rows)for(unsigned a=0;a<4;++a)for(unsigned b=0;b<4;++b)
 for(unsigned ccr=0;ccr<256;++ccr)for(unsigned mask=0;mask<4;++mask)
 for(unsigned upper:{0u,0x880000u})for(unsigned rm:{0u,0x200000u}){
  const unsigned actualStatus=ccr|(mask<<8)|upper|rm|row.scaling;
  const Value actualA{(rng()&rawMask&~row.mask)|row.pattern[a],actualStatus};
  const Value actualB{(rng()&rawMask&~row.mask)|row.pattern[b],actualStatus};
  const auto beforeA=actualA,beforeB=actualB;
  const auto result=rt::classifyDsp56300TransferGrowth56(actualA,actualB);
  assert(result&&result->aGrowth==wanted[a]&&result->bGrowth==wanted[b]);
  assert(result->aGrowth==busFractionGrowth(actualA.accumulator,row.scaling));
  assert(result->bGrowth==busFractionGrowth(actualB.accumulator,row.scaling));
  assert(actualA.accumulator==beforeA.accumulator&&actualA.status==beforeA.status&&actualB.accumulator==beforeB.accumulator&&actualB.status==beforeB.status);
  assert(!rt::classifyDsp56300TransferGrowth56(actualA,Value{actualB.accumulator,actualStatus^1u}));
  ++checks;
 }
 assert(checks==196608);
 const Value knownZero{0,0};assert(!rt::classifyDsp56300TransferGrowth56(std::nullopt,knownZero)&&!rt::classifyDsp56300TransferGrowth56(knownZero,std::nullopt)&&!rt::classifyDsp56300TransferGrowth56(std::nullopt,std::nullopt));
 const auto zero=rt::classifyDsp56300TransferGrowth56(knownZero,knownZero);assert(zero&&!zero->aGrowth&&!zero->bGrowth);
 for(const Value invalid:std::array<Value,8>{{{rawMask+1,0},{0,0x1000000},{0,0xc00},{0,0x20000},{0,0x4000},{0,0x100000},{rawMask+1,0x300},{0,0x324c00}}}){
  const auto before=invalid;assert(!rt::classifyDsp56300TransferGrowth56(invalid,invalid));
  assert(!rt::classifyDsp56300TransferGrowth56(invalid,knownZero));
  assert(!rt::classifyDsp56300TransferGrowth56(knownZero,invalid));
  assert(invalid.accumulator==before.accumulator&&invalid.status==before.status);
 }
 forbidAllocation=false;
 std::cout<<"PASS actual_pair transfer growth perAcc/vendor34/busFractionOracle/196608/CCR256/mask4/upper2/RM2/scaling3/missingPeerReject/mismatchedSRReject/knownZero/noalloc/noexcept/inputUnchanged/noORpolicy=1\n";
}
