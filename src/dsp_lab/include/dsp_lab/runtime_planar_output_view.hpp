#pragma once
#include <cstddef>
namespace dsp_lab { namespace runtime {
// Nonowning prepared planar sink; caller retains buffers through unbind.
template<class Sample, std::size_t Channels> class PlanarOutputView {
 Sample* pointers[Channels]{}; std::size_t frames=0;
public:
 bool bind(Sample* const* p,std::size_t n) noexcept {clear();if(!p||!n)return false;for(std::size_t c=0;c<Channels;++c)if(!p[c])return false;for(std::size_t c=0;c<Channels;++c)pointers[c]=p[c];frames=n;return true;}
 void clear() noexcept {for(auto& p:pointers)p=nullptr;frames=0;}
 bool valid()const noexcept{return frames!=0;}
 Sample* channel(std::size_t c)const noexcept{return pointers[c];}
 std::size_t capacity()const noexcept{return frames;}
};
}}
