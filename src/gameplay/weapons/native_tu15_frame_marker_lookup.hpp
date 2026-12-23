#pragma once
#include "gameplay/weapons/native_tu15_frame_marker.hpp"
#include "halo2/native_tu15_id_search_kernel.hpp"
#include "halo2/source_runtime_memory.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <span>

namespace halo2::native_frame_marker {
namespace groups {
using Bytes=std::span<const std::byte>;
constexpr Word none=0xffffffffu;
constexpr Word stride=12;

struct Counts {
    unsigned long long calls{},hits{},empty{},stores{},refused{};
    ~Counts() {
        std::fprintf(stderr,"Native marker groups: calls=%llu hits=%llu empty=%llu stores=%llu refused=%llu\n",
                     calls,hits,empty,stores,refused);
    }
};
inline Counts* counts() {
    static const bool enabled=std::getenv("HALO2_NATIVE_FRAME_TICK_STATS")!=nullptr;
    if(!enabled)return nullptr;
    thread_local Counts value;
    return &value;
}

inline bool overlap(Bytes a,Bytes b) noexcept {
    const auto x=reinterpret_cast<std::uintptr_t>(a.data());
    const auto y=reinterpret_cast<std::uintptr_t>(b.data());
    return x<y ? y-x<a.size() : x-y<b.size();
}

// The owner writes the return word before reading even the tag table.
// Exclude the whole stack footprint, also through a second mapping.
// Instructions publish their PC, so the cursor is a potential alias too.
struct Fields {
    const SourceRuntimeMemory& bank;
    Bytes stack,cursor;
    Bytes view(std::uint64_t address,std::uint64_t size) const {
        if(address+size>(1ull<<32) || size>0xffffffffu)return {};
        const auto input=bank.try_read_view(Word(address),std::size_t(size));
        if(!input || overlap(*input,stack) || overlap(*input,cursor))return {};
        return *input;
    }
    bool word(std::uint64_t address,Word& value) const {
        const auto input=view(address,sizeof(value));
        if(input.empty())return false;
        std::memcpy(&value,input.data(),sizeof(value));
        return true;
    }
};

// Use the same first-equal search as 1E11B0. Marker records are packed
// and may start at an unaligned address. Only the first word is a name.
struct Rows {
    Bytes bytes;
    Word name;
    Word count() const {return Word(bytes.size()/stride);}
    void open_rows() const {}
    Word key() const {return name;}
    Word item(Word i) const {
        Word id;
        std::memcpy(&id,bytes.data()+std::size_t(i)*stride,sizeof(id));
        return id;
    }
    Word found(Word i,Word) const {return i;}
    void advance(Word,Word) const {}
    Word absent() const {return none;}
};

inline bool search(const Fields& fields,GroupRequest args,GroupResult& result) {
    Word tags,definition,count;
    if(!fields.word(0x4f0414u,tags) ||
       !fields.word(std::uint64_t(tags)+16u*(args.model&65535u)+8u,definition) ||
       !fields.word(std::uint64_t(definition)+0x58u,count))return false;
    result.rows=definition;
    if(std::bit_cast<std::int32_t>(count)<=0) {
        // The count TEST is the last flag producer for an empty table.
        result.arithmetic=((std::popcount(count&255u)%2u==0u)?4u:0u) | (count?128u:64u);
        return true;
    }
    if(!fields.word(std::uint64_t(definition)+0x5cu,result.rows))return false;
    Rows rows{fields.view(result.rows,std::uint64_t(count)*stride),args.name};
    if(rows.bytes.empty())return false;
    result.index=native_id_search_detail::find(rows);
    result.visited=result.index==none?count:result.index;
    result.rows+=result.visited*stride;
    return true;
}
} // namespace groups

// BADFF calls a leaf without external services. Resolve its model and
// name by value. Preserve the return word and optional ESI push in
// original order without reloading either word from the Xbox stack.
inline bool lookup_group(const native_frame_tick::Owner& owner,GroupRequest args,GroupResult& result) {
    static const bool reference=std::getenv("HALO2_REFERENCE_FRAME_MARKER_LOOKUP") ||
        std::getenv("HALO2_REFERENCE_MODEL_MARKER_LOOKUP");
    if(reference || std::endian::native!=std::endian::little)return false;
    auto* stats=groups::counts();
    const auto decline=[&]{if(stats)++stats->refused;return false;};
    const bool opened=args.model!=groups::none && args.name!=groups::none && args.name;
    const Word size=opened?8u:4u;
    if(!owner.receipts || !owner.unwatched || args.stack<size || args.stack>owner.high ||
       args.stack-size<owner.low || !owner.unwatched(owner.receipts,args.stack-size,size))return decline();
    GroupResult next{groups::none,0,0,0x44u,opened};
    {
        const auto extent=owner.bank.try_write_extent(args.stack-size,size);
        const auto cursor=std::as_bytes(std::span(&owner.cursor,1));
        if(!extent || groups::overlap(*extent,cursor) ||
           (opened && !groups::search({owner.bank,*extent,cursor},args,next)))return decline();
    }
    const std::array ranges{SourceRuntimeNativeWriteRange{args.stack-size,size}};
    SourceRuntimeNativeWriteWindow window(owner.bank,ranges,owner.serial,std::array{owner.receipts});
    if(!window)return decline();
    const auto push=[&](Word offset,Word word) {
        if(!window.store(args.stack-offset,std::as_bytes(std::span(&word,1))))std::terminate();
    };
    push(4u,0xbae04u);
    if(opened)push(8u,args.saved_esi);
    owner.cursor=next.index==groups::none && next.visited?0x1e11eeu:0x1e11f2u;
    result=next;
    if(stats) {
        ++stats->calls;
        stats->hits+=next.index!=groups::none;
        stats->empty+=!opened;
        stats->stores+=window.writes();
    }
    return true;
}
} // namespace halo2::native_frame_marker
