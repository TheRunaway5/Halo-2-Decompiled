#pragma once

#include "halo2/native_tu15_command_emit.hpp"
#include "halo2/native_tu15_command_part_prepare.hpp"
#include "halo2/source_runtime_memory.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include <bit>
#include <optional>

namespace halo2::detail {
// The native walk owns the bank and its topology. Borrow the ordinary
// low-address policy only between callback boundaries. The camera receipt
// observes the set of touched bytes. Unknown observers, guards, tapes and
// platform-backed write policies all retain the literal store sequence.
class CommandPublication {
    static constexpr std::uint64_t limit=0x80000000ull;
    SourceRuntimeMemory* memory_;
    const void* camera_receipts_;
    std::uint32_t packet_;
    std::optional<SourceRuntimeNativeWriteLease> lease_;

    bool writable(std::uint32_t at,std::size_t bytes) const {
        return std::uint64_t(at)+bytes<=limit && memory_->try_write_extent(at,bytes).has_value();
    }
    bool admit() {
        if(lease_)return true;
        if(!memory_ || !camera_receipts_ || std::endian::native!=std::endian::little)return false;
        constexpr std::array ranges{SourceRuntimeNativeWriteRange{0,limit}};
        const std::array allowed{camera_receipts_};
        lease_.emplace(*memory_,ranges,allowed);
        if(*lease_ && writable(packet_,44))return true;
        // Avoid repeatedly probing a denied policy in this frame.
        release();memory_=nullptr;return false;
    }
public:
    CommandPublication(SourceRuntimeMemory* memory,const void* camera_receipts,std::uint32_t packet)
        :memory_(memory),camera_receipts_(camera_receipts),packet_(packet){}
    void release(){lease_.reset();}

    bool packet(const NativeTu15PartPacket45cd0& result) {
        if(!result.accepted || !admit())return false;
        // Accepted 45CD0 always wrote the shader, origin, bias, flag and LOD.
        // Omit all three padding bytes and the plane when it wasn't written.
        const auto bytes=std::span(result.bytes);
        memory_->write(packet_,bytes.first<21>());
        if(bytes[20]!=std::byte{})memory_->write(packet_+24u,bytes.last<20>());
        else memory_->write(packet_+40u,bytes.last<4>());
        return true;
    }

    bool banks(std::span<const NativeTu15CommandEmitStore> rows) {
        // Only 3BA38..3BA73 appends qualify. Mixed transparent queues, split
        // ownership or a wrapped destination use the scalar preflight.
        if(!lease_ || (rows.size()!=9 && rows.size()!=18))return false;
        for(std::size_t i=0;i<rows.size();i+=9) {
            if(rows[i].instruction!=0x3ba38u || rows[i+8].instruction!=0x3ba73u ||
               rows[i].width!=4 || rows[i+8].width!=4 || rows[i+8].address!=rows[i].address+4u ||
               !writable(rows[i].address,8) || !writable(rows[i+1].address,22))return false;
            constexpr std::array offsets{0u,4u,12u,8u,20u,21u,16u};
            for(std::size_t j=0;j<offsets.size();++j) {
                const auto& field=rows[i+j+1];
                if(field.address!=rows[i+1].address+offsets[j] || field.width!=(offsets[j]>=20u?1u:4u))return false;
            }
        }
        // Both appends have been staged through the ordered overlay. Keep
        // count -> record -> layer ordering even for overlapping banks.
        for(std::size_t i=0;i<rows.size();i+=9) {
            const auto r=rows.subspan(i,9);
            const std::array record{r[1].value,r[2].value,r[4].value,r[3].value,r[7].value,
                (r[5].value&255u)|(r[6].value<<8)};
            memory_->write(r[0].address,std::as_bytes(std::span(&r[0].value,1)));
            memory_->write(r[1].address,std::as_bytes(std::span(record)).first<22>());
            memory_->write(r[8].address,std::as_bytes(std::span(&r[8].value,1)));
        }
        return true;
    }
};
} // namespace halo2::detail
