#pragma once
#include "halo2/cache.hpp"
#include "halo2/source_runtime_memory.hpp"
#include <algorithm>
#include <cstdint>
#include <utility>
#include <vector>

namespace halo2 {

// 12ECF0 establishes the texture partition. 12FE00 can reserve physical
// blocks inside it for non-texture users, including the default process heap.
// Only their exact user ranges stay eligible for command publication.
template<class Private,class Bind,class RequireBits>
void local_texture_partition(const SourceRuntimeMemory& memory,Private own,Bind bind,RequireBits require_bits) {
    using Word=std::uint32_t;
    using Wide=std::uint64_t;
    const auto read=[&](Word address){return Bytes(memory.view(address,4)).u32(0);};
    const Word tracker=read(0x4f2d24u),allocator=read(0x4f2d34u),base=read(0x4f2d30u);
    if(!tracker || !allocator || !base || base%4096u || allocator>UINT32_MAX-0x30fbu ||
       tracker>UINT32_MAX-0x508bu || read(allocator+0x20u)!=0x12fd10u ||
       read(allocator+0x24u)!=0x12fcb0u || read(allocator+0x28u)!=0x12fc70u ||
       read(allocator+0x2cu)!=2u || read(allocator+0x34u)!=12u ||
       read(allocator+0x64u)!=allocator+0x70u || read(allocator+0x68u)!=0x77656565u)
        throw FormatError("Local texture partition differs from the native constructor");
    const auto pages=read(allocator+0x30u);
    const Wide end=Wide(base)+(Wide(pages)<<12);
    if(!pages || end>0x100000000ull)throw FormatError("Local texture partition has invalid pages");
    memory.view(base,end-base);
    bind(0x4f2d30u,4u);bind(0x4f2d2cu,4u);bind(allocator+0x2cu,4u);
    const auto record=[&](Word pool,Word stride,Word token) {
        const Word slot=token&65535u;
        if(slot>=512u || (token>>16)==0u || (token>>16)==65535u ||
           read(pool+0x20u)!=512u || read(pool+0x24u)!=stride ||
           read(pool+0x44u)!=pool+0x4cu || read(pool+0x48u)!=pool+0x4cu+512u*stride ||
           !(read(read(pool+0x48u)+(slot/32u)*4u)&(1u<<(slot%32u))))
            throw FormatError("Local physical allocation has no occupied row");
        const Word at=pool+0x4cu+slot*stride;
        if(Bytes(memory.view(at,2)).u16(0)!=(token>>16))
            throw FormatError("Local physical allocation was recycled");
        // 12FE00's permanent allocation shares an occupancy word with
        // transient texture jobs. Pin its bit, never those of its neighbors.
        require_bits(read(pool+0x48u)+(slot/32u)*4u,1u<<(slot%32u));
        bind(at,2u);
        return at;
    };
    std::vector<std::pair<Wide,Wide>> spans,users;
    Word prior=0;
    for(Word h=read(0x4f2d2cu);h;h=read(h+32u)) {
        if(h<base || Wide(h)+36u>end || (h+36u)%4096u || users.size()>=512u ||
           read(h+28u)!=prior || read(h+20u))
            throw FormatError("Local display cannot execute an unowned physical allocation callback or chain");
        const Word user=h+36u,bytes=read(h+12u),token=read(h);
        const Word row=record(tracker,40u,token),page=record(allocator+0x70u,24u,token);
        const Word offset=read(page+8u),count=read(page+4u);
        const Wide first=Wide(base)+(Wide(offset)<<12),last=first+(Wide(count)<<12);
        if(!bytes || !user || read(h+4u)!=(user^0x02281972u) || read(h+8u)!=user ||
           !(read(row+2u)&1u) || read(row+0x10u) || last>end || first>h ||
           ((first+0x1023u)&~Wide(4095u))!=user || Wide(user)+bytes>last ||
           count!=((Wide(bytes)+0x2023u+4095u)>>12))
            throw FormatError("Local physical allocation disagrees with its retained tracker or pages");
        bind(h,36u);bind(row+2u,1u);bind(row+0x10u,4u);bind(page+4u,8u);
        spans.emplace_back(first,last);
        users.emplace_back(user,Wide(user)+bytes);
        prior=h;
    }
    std::ranges::sort(spans);
    for(std::size_t i=1;i<spans.size();++i)
        if(spans[i].first<spans[i-1].second)throw FormatError("Local texture allocations overlap");
    std::ranges::sort(users);
    Wide cursor=base;
    for(const auto& [first,last]:users) {
        if(first!=cursor)own(Word(cursor),first-cursor);
        cursor=last;
    }
    if(cursor!=end)own(Word(cursor),end-cursor);
}
} // namespace halo2
