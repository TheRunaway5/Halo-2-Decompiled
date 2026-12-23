#pragma once

#include "halo2/native_tu15_command_emit.hpp"
#include "halo2/native_tu15_command_part_prepare.hpp"
#include "halo2/source_live_shadow_storage_tu15.hpp"
#include "halo2/source_runtime_memory.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include <array>
#include <atomic>
#include <bit>
#include <cstdlib>
#include <optional>

namespace halo2::detail {
inline bool reference_command_fields() {
    static const bool reference=[] {
        const auto* value=std::getenv("HALO2_REFERENCE_COMMAND_FIELDS");
        return value && *value && *value!='0';
    }();
    return reference;
}
struct CommandFieldCounts {
    std::atomic<std::uint64_t> planes{},banks{},transparent{};
};
inline CommandFieldCounts* command_field_counts() {
    static const bool enabled=[] {
        const auto* value=std::getenv("HALO2_NATIVE_COMMAND_STORE_BATCH_STATS");
        return value && *value;
    }();
    static CommandFieldCounts counts;
    return enabled?&counts:nullptr;
}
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
    std::optional<std::uint32_t> prepared_parts_;
    // Only the closed 44AB0 caller owns stable topology between callbacks.
    // The write lease alone does not provide that ownership.
    struct PlaneFields {
        SourceLiveShadowStorageTu15 owner;
        std::array<const std::byte*,5> globals;
        const std::byte* bsp;
        const std::byte* hash;
        std::size_t private_pages;
    };
    bool closed_walk_;
    mutable std::optional<PlaneFields> planes_;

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
    CommandPublication(SourceRuntimeMemory* memory,const void* camera_receipts,std::uint32_t packet,
                       bool closed_walk=false)
        :memory_(memory),camera_receipts_(camera_receipts),packet_(packet),
         closed_walk_(closed_walk && !reference_command_fields()){}
    void release(){planes_.reset();prepared_parts_.reset();lease_.reset();}
    const std::optional<std::uint32_t>& prepared_parts() const {return prepared_parts_;}

    // Only a previously inspected frame may reuse the current lease. A miss
    // requires release before running the full storage and permission checks.
    bool planes_current(const SourceLiveShadowStorageTu15&) const;

    bool packet(const NativeTu15PartPacket45cd0& result,std::optional<std::uint32_t> parts=std::nullopt) {
        prepared_parts_.reset();
        if(!result.accepted || !admit())return false;
        // Accepted 45CD0 always wrote the shader, origin, bias, flag and LOD.
        // Omit all three padding bytes and the plane when it wasn't written.
        const auto bytes=std::span(result.bytes);
        memory_->write(packet_,bytes.first<21>());
        if(bytes[20]!=std::byte{})memory_->write(packet_+24u,bytes.last<20>());
        else memory_->write(packet_+40u,bytes.last<4>());
        // 45CD0 rejected any geometry lookup overlapping the packet.
        // The retained World excludes backing aliases and the lease excludes
        // mutating callbacks. Visibility and emit may reuse only the address,
        // up to the first subsequent store. Counts and row fields stay live.
        prepared_parts_=parts;
        return true;
    }

    // A pure 1E2D0 append can keep the same permission lease as its packet.
    // The native loader mounts the 18-byte header separately. Require a
    // complete ordinary owner for each destination. Mixed opaque appends,
    // split records, retained guards and overflow use the scalar preflight.
    // Keep all 13 or 17 writes, including both writes to offsets 0 and 12.
    bool transparent(std::span<const NativeTu15CommandEmitStore> rows) {
        prepared_parts_.reset();
        if(!lease_ || reference_command_fields() || (rows.size()!=13u && rows.size()!=17u))return false;
        constexpr std::uint32_t count=0x4c2aa0u;
        constexpr std::array offsets{0u,0u,12u,36u,40u,0u,8u,32u,4u,100u,104u,108u,12u,16u,20u,24u,28u};
        constexpr std::array sites{0x1e2ceu,0x1e2d0u,0x1e2d6u,0x413b7u,0x413bau,0x413e6u,
            0x413e8u,0x413efu,0x41428u,0x41433u,0x41438u,0x4143eu,0x41446u,
            0x41453u,0x41458u,0x4145eu,0x41464u};
        const auto record=rows.front().address;
        if(!record || std::uint64_t(record)+0x70u>limit)return false;
        const auto ordinary=[&](std::uint32_t address,unsigned size) {
            if(const auto* page=memory_->direct_page(address,size))return page->writable;
            return size<=4096u-(address&4095u) && writable(address,size);
        };
        if(!ordinary(count,0x12u) || !ordinary(record,0x70u))return false;
        for(std::size_t i=0;i<rows.size();++i) {
            const auto& store=rows[i];
            if(store.instruction!=sites[i] || store.width!=((i==2 || i==12)?1u:4u) ||
               store.address!=(i==1?count:record+offsets[i]))return false;
        }
        for(const auto& store:rows)
            memory_->write(store.address,std::as_bytes(std::span(&store.value,1)).first(store.width));
        if(auto* stats=command_field_counts())++stats->transparent;
        return true;
    }

    bool banks(std::span<const NativeTu15CommandEmitStore> rows) {
        prepared_parts_.reset();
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
