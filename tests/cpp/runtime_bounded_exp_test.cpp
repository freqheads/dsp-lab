// SPDX-License-Identifier: MIT
// Public transactional/domain/environment and generated scalar-query contracts.
#include <dsp_lab/runtime_bounded_exp.hpp>
#include <cfenv>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <limits>
#include <string>
namespace ex = dsp_lab::runtime::experimental;
static_assert(sizeof(double)==8 && std::numeric_limits<double>::is_iec559 &&
              std::numeric_limits<double>::digits==53, "native binary64 precondition");
std::uint64_t bits(double x) {std::uint64_t u;std::memcpy(&u,&x,8);return u;}
double value(std::uint64_t u) {double x;std::memcpy(&x,&u,8);return x;}
constexpr std::uint64_t sentinel=0x7ff8000000000099ull;
void require(bool ok,const char* message) {if(!ok){std::fprintf(stderr,"FAIL %s\n",message);std::exit(1);}}
template<int Degree> void contracts() {
    for(auto input:{0x7ff0000000000000ull,0xfff0000000000000ull,
        0x7ff8000000000099ull,0x7ff0000000000099ull,0x0000000000000001ull,
        0x8000000000000001ull,0x4050000000000001ull,0xc050000000000001ull}) {
        double out=value(sentinel);
        require(!ex::tryNormalDomainExp<Degree>(value(input),out),"unsupported input rejects");
        require(bits(out)==sentinel,"failed input preserves output bits");
    }
    if(ex::normalExpEnvironment()) {
        for(double zero:{0.,-0.}) {double out=0.;require(ex::tryNormalDomainExp<Degree>(zero,out)&&bits(out)==bits(1.),"signed zero exact one");}
        for(double x:{-64.,-.25,0.25,64.}) {double out=0.;require(ex::tryNormalDomainExp<Degree>(x,out)&&std::isnormal(out)&&out>0.,"normal finite positive result");}
    } else {
        double out=value(sentinel);
        require(!ex::tryNormalDomainExp<Degree>(.25,out)&&bits(out)==sentinel,"unsupported environment preserves fallback");
    }
}
int main(int argc,char** argv) {
    if(argc>1 && std::string(argv[1])=="--sample") {
        const int degree=argc>2?std::atoi(argv[2]):9;
#if defined(__aarch64__)
        std::uint64_t original;__asm__ __volatile__("mrs %0, fpcr":"=r"(original));
        const auto fpcr=(original&~(std::uint64_t(1)<<24))|((argc>3&&std::string(argv[3])=="1")?(std::uint64_t(1)<<24):0);
        __asm__ __volatile__("msr fpcr, %0"::"r"(fpcr):"memory");
#endif
        std::cout << "environment " << ex::normalExpEnvironment() << '\n';
        std::uint64_t input;
        while(std::cin>>std::hex>>input) {
            double out=value(sentinel);const double x=value(input);
            const bool ok=degree==9?ex::tryNormalDomainExp<9>(x,out):ex::tryNormalDomainExp<11>(x,out);
            const double composed=ok?out:std::exp(x);
            std::cout<<std::hex<<input<<' '<<ok<<' '<<bits(out)<<' '<<bits(composed)<<'\n';
        }
#if defined(__aarch64__)
        __asm__ __volatile__("msr fpcr, %0"::"r"(original):"memory");
#endif
        return 0;
    }
    contracts<9>();contracts<11>();
    const int original=std::fegetround();
    for(int mode:{FE_DOWNWARD,FE_UPWARD,FE_TOWARDZERO}) {
        if(std::fesetround(mode)!=0)continue;
        double out=value(sentinel);
        const bool ok=ex::tryNormalDomainExp<9>(.25,out);
        const bool valid=!ok&&bits(out)==sentinel;
        std::fesetround(original);
        require(valid,"non-nearest rejects transactionally");
    }
    ex::PreparedBoundedExp<9> owner;
    require(!owner.prepared(),"retained prepared API starts invalid");
    double out=value(sentinel);
    require(!owner.tryExp(.25,out)&&bits(out)==sentinel,"unprepared retained API preserves output");
    const bool prepared=owner.prepare();
    if(prepared) {double a=0.,b=0.;require(owner.tryExp(.25,a)&&ex::tryExp<9>(.25,b)&&bits(a)==bits(b),"retained checked/prepared API agreement");}
    owner.reset();require(!owner.prepared(),"retained owner reset");
    std::puts("Bounded normal exp contracts passed");
}
