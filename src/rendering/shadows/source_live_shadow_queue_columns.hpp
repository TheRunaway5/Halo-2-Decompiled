#pragma once
#include "halo2/source_bsp_admission.hpp"
#include "halo2/source_runtime_memory.hpp"
#include <bit>
#include <cstring>

namespace halo2::detail {
// Borrow the four original columns only across the read-only queue walk.
// The main producer requires complete spans. Secondary queues can also be
// backed by separately mounted rows and keep scalar access in that case.
class ShadowQueueColumns {
    static constexpr std::array widths{2u,4u,4u,2u};
    std::array<std::span<const std::byte>,4> bytes_{};
    std::size_t count_{};
public:
    void require_main(const SourceRuntimeMemory& memory,
        const std::array<std::uint32_t,4>& streams,std::size_t count) {
        count_=0;
        if(count>32767)throw FormatError("TU1.5 completed main queue exceeds its original allocation");
        for(unsigned i=0;i<streams.size();++i) {
            if(!streams[i])throw FormatError("TU1.5 completed main queue lacks its four original streams");
            bytes_[i]=memory.view(streams[i],count*widths[i]);
        }
        count_=count;
    }
    bool try_secondary(const SourceRuntimeMemory& memory,std::uint32_t header,std::uint16_t count) {
        count_=0;
        const auto fields=memory.try_read_view(header,24);
        if(!fields)return false;
        for(unsigned i=0;i<widths.size();++i) {
            const auto stream=Bytes(*fields).u32(8+4*i);
            const auto column=memory.try_read_view(stream,count*widths[i]);
            if(!column)return false;
            bytes_[i]=*column;
        }
        count_=count;
        return true;
    }
    SourceBspAdmissionRecord row(std::size_t index)const {
        if(index>=count_)
            throw FormatError("TU1.5 shadow queue row escaped its original columns");
        if constexpr(std::endian::native!=std::endian::little)
            return {Bytes(bytes_[1]).u32(index*4),Bytes(bytes_[0]).u16(index*2),
                Bytes(bytes_[3]).u16(index*2),Bytes(bytes_[2]).u32(index*4)};
        SourceBspAdmissionRecord value;
        std::memcpy(&value.flags,bytes_[0].data()+index*2,2);
        std::memcpy(&value.id,bytes_[1].data()+index*4,4);
        std::memcpy(&value.other,bytes_[2].data()+index*4,4);
        std::memcpy(&value.association,bytes_[3].data()+index*2,2);
        return value;
    }
};
} // namespace halo2::detail
