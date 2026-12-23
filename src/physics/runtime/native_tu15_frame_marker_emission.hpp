#pragma once
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
#include "halo2/detail/native_frame_accounting.hpp"
#endif

#include "gameplay/weapons/native_tu15_frame_marker.hpp"
#include "gameplay/weapons/native_tu15_frame_marker_lookup.hpp"
#include "physics/runtime/native_tu15_frame_marker_product.hpp"
#include <cstdint>
#include <array>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <span>

namespace halo2::native_frame_marker::emission {
using Owner=native_frame_tick::Owner;
using Range=SourceRuntimeNativeWriteRange;
using Window=SourceRuntimeNativeWriteWindow;
using native_frame_gather::overlaps;
using native_frame_gather::view;

struct Counts {
    unsigned long long calls{},selected{},opened{},stores{},refused{},resumed{},invalidated{};
    ~Counts() {
        std::fprintf(stderr,"Native marker emission: calls=%llu selected=%llu opened=%llu stores=%llu "
            "refused=%llu resumed=%llu invalidated=%llu\n",
            calls,selected,opened,stores,refused,resumed,invalidated);
    }
};
inline Counts* counts() {
    static const bool enabled=std::getenv("HALO2_NATIVE_FRAME_TICK_STATS")!=nullptr;
    if(!enabled)return nullptr;
    thread_local Counts total;
    return &total;
}

// 1E1200 uses 28 private bytes and 144910 reaches another 16 below
// that. Ordinary stores below the frame and in the output list must
// not be able to mutate a live argument or call an observer that can.
inline bool safe(const Owner& owner,const EmissionArguments& args,bool recheck) {
    constexpr Word depth=44u;
    if(!owner.receipts || !owner.unwatched || args.entry<depth || args.entry-depth<owner.low ||
       std::uint64_t(args.entry)+28u>owner.high)return false;
    const Range stack{args.entry-depth,depth+sizeof(args.slots)};
    const auto frame=view(owner.bank,stack.address,stack.bytes);
    const auto cursor=std::as_bytes(std::span(&owner.cursor,1));
    if(frame.empty() || overlaps(frame,cursor))return false;
    if(recheck) {
        const auto saved=args.saved();
        if(std::memcmp(frame.data()+depth,&args.slots,sizeof(args.slots)) ||
           std::memcmp(frame.data()+depth-28u,saved.data(),sizeof(saved)))return false;
    }
    const auto capacity=std::bit_cast<std::int32_t>(args.slots.capacity);
    const Word bytes=capacity>0 ? Word(capacity)*112u : 0u;
    const Range output{args.slots.destination,bytes};
    if(bytes) {
        const auto rows=view(owner.bank,output.address,bytes);
        if(rows.empty() || overlaps(rows,frame) || overlaps(rows,cursor))return false;
    }
    const std::array all{stack,output};
    const auto ranges=std::span(all).first(bytes?2u:1u);
    for(const auto& range:ranges)
        if(!owner.unwatched(owner.receipts,range.address,range.bytes))return false;
    // Check callbacks and guards without dirtying any spare output
    // rows. The actual stack window claims only the listed stores.
    return bool(SourceRuntimeNativeWriteLease::for_guarded_stores(
        owner.bank,ranges,owner.serial,std::array{owner.receipts}));
}

inline bool resume(const Owner& owner,const EmissionArguments& args) {
    const bool valid=safe(owner,args,true);
    if(auto* stats=counts())++(valid?stats->resumed:stats->invalidated);
    return valid;
}

// The complete source prologue writes all seven private stack words
// only for an opened group. Authenticate reads before the first push,
// excluding the stack because BAD60 may be writing through the same bank.
inline bool group(const groups::Fields& fields,EmissionArguments& args) {
    if(args.index==groups::none)return true;
    Word tags,definition;
    if(!fields.word(0x4f0414u,tags) ||
       !fields.word(std::uint64_t(tags)+(args.model&65535u)*16u+8u,definition) ||
       !fields.word(std::uint64_t(definition)+0x5cu,args.groups))return false;
    const auto selected=std::uint64_t(args.groups)+std::uint64_t(args.index)*12u;
    if(!fields.word(selected+4u,args.count))return false;
    args.selected=Word(selected);
    return true;
}

inline bool prepare(const Owner& owner,EmissionArguments& args) {
    static const bool reference=std::getenv("HALO2_REFERENCE_FRAME_MARKER_EMISSION") ||
        std::getenv("HALO2_REFERENCE_WEAPON_MARKER_EMISSION");
    if(reference || std::endian::native!=std::endian::little)return false;
    const auto refuse=[] {
        if(auto* stats=counts())++stats->refused;
        return false;
    };
    // BAE04 and BAE09 load the sign-extended short and the full reflection
    // word. BAE10 reloads the model only after the first three pushes.
    const auto entry=std::uint64_t(args.entry);
    if(!owner.receipts || !owner.unwatched || entry+62u>owner.high ||
       entry<28u || entry-28u<owner.low)return refuse();
    const auto limit=view(owner.bank,entry+60u,2u);
    const auto inputs=view(owner.bank,entry+40u,8u);
    const auto stack=view(owner.bank,entry-28u,56u);
    const auto cursor=std::as_bytes(std::span(&owner.cursor,1));
    if(limit.empty() || inputs.empty() || stack.empty() || overlaps(stack,cursor) ||
       overlaps(stack,inputs) || overlaps(cursor,inputs) || overlaps(cursor,limit))return refuse();
    std::int16_t capacity;
    std::memcpy(&capacity,limit.data(),sizeof(capacity));
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
    execution_accounting::RequiredCall::copied(owner.bank,Word(entry+60u),sizeof(capacity));
#endif
    args.slots.capacity=Word(std::int32_t(capacity));
    args.slots.reflection=native_frame_gather::load(inputs.data());
    args.model=native_frame_gather::load(inputs.data()+4u);
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
    execution_accounting::RequiredCall::copied(owner.bank,Word(entry+40u),sizeof(Word));
    execution_accounting::RequiredCall::copied(owner.bank,Word(entry+44u),sizeof(Word));
#endif
    if(!group({owner.bank,stack,cursor},args))return refuse();
    const bool selected=args.index!=groups::none;
    const Word written=args.opened()?28u:selected?8u:0u;
    const std::array blocks{Range{args.entry-written,28u+written},Range{args.entry-16u,4u}};
    const auto ranges=std::span(blocks).first(args.opened()?1u:2u);
    if(args.opened()) {
        if(!safe(owner,args,false))return refuse();
    } else {
        // No marker loop or lower call. Only the saved EBX, selected
        // group (if any) and outgoing words are live.
        for(const auto& block:ranges)
            if(!owner.unwatched(owner.receipts,block.address,block.bytes))return refuse();
    }
    Window window(owner.bank,ranges,owner.serial,std::array{owner.receipts},Window::PinPhysicalPages{});
    if(!window)return refuse();
    native_frame_gather::Product writes{window};
    const auto& a=args.slots;
    writes.word(args.entry+24u,a.capacity);
    writes.word(args.entry+20u,a.destination);
    writes.word(args.entry+16u,a.reflection);
    writes.word(args.entry+12u,a.matrices);
    writes.word(args.entry+8u,a.node_map);
    writes.word(args.entry+4u,a.regions);
    writes.word(args.entry,a.return_address);
    writes.word(args.entry-16u,a.destination);
    if(selected) {
        writes.word(args.entry-8u,args.selected);
        writes.word(args.entry-4u,0u);
    }
    if(args.opened()) {
        writes.word(args.entry-20u,a.matrices);
        writes.word(args.entry-24u,a.regions);
        writes.word(args.entry-12u,0u);
        writes.word(args.entry-28u,args.name);
    }
    owner.cursor=args.opened()?0x1e1246u:selected?0x1e1232u:0x1e1203u;
    args.resume=resume;
    if(auto* stats=counts()) {
        ++stats->calls;
        stats->selected+=selected;
        stats->opened+=args.opened();
        stats->stores+=window.writes();
    }
    return true;
}
} // namespace halo2::native_frame_marker::emission
