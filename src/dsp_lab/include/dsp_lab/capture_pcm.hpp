// SPDX-License-Identifier: MIT
#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
namespace dsp_lab::capture {
// OFF-REALTIME raw little-endian IEEE754 stereo sink. No gain/clamp/header.
// Caller owns FILE*, source bounds and flushing/closing. False may follow a
// partial write: retain that artifact. stdio may allocate, block or lock.
inline bool writePlanarFloat32(std::FILE* stream,const float* left,const float* right,
                              std::size_t frames) noexcept {
    if(!frames)return true;
    if(!stream||!left||!right||sizeof(float)!=4||!std::numeric_limits<float>::is_iec559)return false;
    const std::uint32_t one=1;unsigned char endian=0;std::memcpy(&endian,&one,1);
    if(endian!=1)return false;
    std::array<unsigned char,2048> bytes{};
    while(frames){
        const auto count=std::min(frames,bytes.size()/8);
        for(std::size_t i=0;i<count;++i){
            std::memcpy(bytes.data()+i*8,left+i,4);
            std::memcpy(bytes.data()+i*8+4,right+i,4);
        }
        if(std::fwrite(bytes.data(),8,count,stream)!=count)return false;
        frames-=count;left+=count;right+=count;
    }
    return true;
}
}
