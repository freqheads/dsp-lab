// SPDX-License-Identifier: MIT
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <dsp_lab/capture_pcm.hpp>
#include <array>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
int main(){
    std::array<float,517> left{},right{};
    for(std::size_t i=0;i<left.size();++i){left[i]=float(int(i)-258)/127;right[i]=-left[i];}
    const std::uint32_t special[]{0x80000000u,0x7fc12345u,0x7f800000u,0xff800000u,1u};
    for(std::size_t i=0;i<5;++i)std::memcpy(&left[i],&special[i],4);
    auto* file=std::tmpfile();assert(file);
    assert(dsp_lab::capture::writePlanarFloat32(file,left.data(),right.data(),1));
    assert(dsp_lab::capture::writePlanarFloat32(file,left.data()+1,right.data()+1,516));
    assert(dsp_lab::capture::writePlanarFloat32(nullptr,nullptr,nullptr,0));
    assert(!dsp_lab::capture::writePlanarFloat32(nullptr,left.data(),right.data(),1));
    assert(!dsp_lab::capture::writePlanarFloat32(file,nullptr,right.data(),1));
    auto* readOnly=std::fopen(__FILE__,"rb");assert(readOnly);
    assert(!dsp_lab::capture::writePlanarFloat32(readOnly,left.data(),right.data(),1));
    std::fclose(readOnly);
    assert(std::fflush(file)==0);assert(std::ftell(file)==long(left.size()*8));std::rewind(file);
    std::array<unsigned char,517*8> bytes{};assert(std::fread(bytes.data(),1,bytes.size(),file)==bytes.size());
    for(std::size_t i=0;i<left.size();++i){assert(std::memcmp(bytes.data()+i*8,&left[i],4)==0);assert(std::memcmp(bytes.data()+i*8+4,&right[i],4)==0);}
    std::fclose(file);std::puts("planar Float32 capture byte/partition/special-value contracts pass");
}
