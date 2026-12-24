// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_resampling_float.hpp>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <type_traits>
#include <utility>
namespace rt=dsp_lab::runtime;
using Reader=rt::FloatStoredSincReader<double,64,1024,256>;
static std::size_t checks=0;
static void check(bool b){++checks;if(!b)std::abort();}
static bool same(double a,double b){return std::memcmp(&a,&b,8)==0;}
static double read(const Reader& reader,const std::array<float,257>& table,double position){
 double result=123.;check((reader.readPeriodicWithPolicy<rt::SincMixedPrecision::float32Fma,rt::SincMixedBackend::neon4>(table.data(),table.size(),position,result)));return result;
}
int main(){
 static_assert(std::is_trivially_copyable_v<Reader>);
 static_assert(std::is_nothrow_copy_constructible_v<Reader> && std::is_nothrow_move_constructible_v<Reader>);
 auto a=std::make_unique<Reader>();check(a->prepare(1.,rt::SincPhaseInterpolation::linear));
 auto copy=std::make_unique<Reader>(*a);auto moved=std::make_unique<Reader>(std::move(*copy));
 std::array<float,257> table{};for(std::size_t i=0;i<table.size();++i)table[i]=float(.25+.13*std::sin(.173*double(i)));
 std::array<double,64> expected{};for(std::size_t i=0;i<expected.size();++i)expected[i]=read(*a,table,double(i)*.731+.125);
 for(std::size_t i=0;i<expected.size();++i){check(same(read(*copy,table,double(i)*.731+.125),expected[i]));check(same(read(*moved,table,double(i)*.731+.125),expected[i]));}
 check(a->prepare(.01,rt::SincPhaseInterpolation::nearest));
 for(std::size_t i=0;i<expected.size();++i){check(same(read(*copy,table,double(i)*.731+.125),expected[i]));check(same(read(*moved,table,double(i)*.731+.125),expected[i]));}
 *a=*moved;for(std::size_t i=0;i<expected.size();++i)check(same(read(*a,table,double(i)*.731+.125),expected[i]));
 *a=std::move(*copy);for(std::size_t i=0;i<expected.size();++i)check(same(read(*a,table,double(i)*.731+.125),expected[i]));
 std::printf("{\"pass\":true,\"checks\":%zu,\"trivial_owned_bank_copy_move\":true}\n",checks);
}
