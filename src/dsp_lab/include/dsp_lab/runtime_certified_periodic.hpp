// SPDX-License-Identifier: MIT
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <type_traits>

namespace dsp_lab::runtime {
// Fixed storage with serial producer access. Every stored float participates in
// the proof during its original store pass. No mutable storage escapes. Reads
// and writes must be serialized; owners outlive borrows and any const data view.
// Both signs of zero, subnormals and nonfinite samples are NOT certified.
template<std::size_t Capacity,class Epoch=std::uint64_t>
class CertifiedFloatPeriodicTable {
    static_assert(Capacity>0,"Positive capacity required");
    static_assert(std::numeric_limits<float>::is_iec559 && sizeof(float)==4,
                  "IEEE binary32 required");
    static_assert(std::is_integral_v<Epoch> && std::is_unsigned_v<Epoch> &&
                  !std::is_same_v<Epoch,bool>,"Unsigned epoch required");
public:
    CertifiedFloatPeriodicTable()=default;
    CertifiedFloatPeriodicTable(const CertifiedFloatPeriodicTable&)=delete;
    CertifiedFloatPeriodicTable& operator=(const CertifiedFloatPeriodicTable&)=delete;
    CertifiedFloatPeriodicTable(CertifiedFloatPeriodicTable&&)=delete;
    CertifiedFloatPeriodicTable& operator=(CertifiedFloatPeriodicTable&&)=delete;
    static constexpr std::size_t capacity() noexcept{return Capacity;}
    class ReadBorrow {
    public:
        bool valid()const noexcept{
            return owner_ && !owner_->exhausted_ && !owner_->writing_ &&
                owner_->published_ && owner_->epoch_==epoch_ &&
                owner_->size_==size_ && owner_->samples_.data()==data_;
        }
        const float* data()const noexcept{return valid()?data_:nullptr;}
        std::size_t size()const noexcept{return valid()?size_:0;}
        bool nonzeroNormal()const noexcept{return valid()&&owner_->normal_;}
        std::uint32_t maximumMagnitudeBits()const noexcept{
            return valid()?owner_->maximum_:0;
        }
    private:
        friend class CertifiedFloatPeriodicTable;
        const CertifiedFloatPeriodicTable* owner_=nullptr;
        const float* data_=nullptr;
        std::size_t size_=0;
        Epoch epoch_=0;
    };
    static bool acceptsSize(std::size_t size)noexcept{return size>0&&size<=Capacity;}
    // Invalid size preserves the complete old publication. Successful begin
    // invalidates old borrows BEFORE the first mutation. Exhaustion permanently
    // disables certificates, but never prevents storage/legacy checked reads.
    bool beginWrite(std::size_t size)noexcept{
        if(!acceptsSize(size))return false;
        invalidate();size_=size;written_=0;maximum_=0;normal_=true;
        published_=false;writing_=true;return true;
    }
    bool append(float sample)noexcept{
        if(!writing_||written_>=size_)return false;
        std::uint32_t bits;std::memcpy(&bits,&sample,sizeof(bits));bits&=0x7fffffffU;
        normal_=normal_&&(bits>=0x00800000U&&bits<0x7f800000U);
        if(bits>maximum_)maximum_=bits;
        samples_[written_++]=sample;
        if(written_==size_){writing_=false;published_=true;}
        return true;
    }
    void reset()noexcept{
        invalidate();size_=written_=0;maximum_=0;
        normal_=published_=writing_=false;
    }
    ReadBorrow borrow()const & noexcept{
        ReadBorrow next;
        if(!published_||writing_||exhausted_)return next;
        next.owner_=this;next.data_=samples_.data();next.size_=size_;next.epoch_=epoch_;
        return next;
    }
    ReadBorrow borrow()const &&=delete;
    // Compatibility access is const, including while certification is disabled.
    // Caller must use only complete published tables, and serialize mutation.
    const float* data()const & noexcept{return samples_.data();}
    const float* data()const &&=delete;
    std::size_t size()const noexcept{return published_&&!writing_?size_:0;}
    bool certificationExhausted()const noexcept{return exhausted_;}
private:
    void invalidate()noexcept{
        if(epoch_==std::numeric_limits<Epoch>::max())exhausted_=true;
        else ++epoch_;
    }
    std::array<float,Capacity> samples_{};
    std::size_t size_=0,written_=0;
    Epoch epoch_=0;
    std::uint32_t maximum_=0;
    bool normal_=false,published_=false,writing_=false,exhausted_=false;
};
} // namespace dsp_lab::runtime
