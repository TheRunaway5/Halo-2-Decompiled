#pragma once
#include "gameplay/weapons/native_tu15_frame_marker.hpp"
#include "halo2/source_runtime_memory.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include <cstring>
#include <span>

namespace halo2::native_frame_marker {
// 17BA78 -> 17DE06 -> 17DDB4. This is the caller's temporary matrix
// above the two sets of saved ESI/EDI, return addresses and node index.
// Only the forward, disjoint, callback-free MOVSD loop can gather first.
inline bool copy_location(const native_frame_tick::Owner& owner,LocationCopy request) {
    const auto [stack,source,destination]=request;
    constexpr Word offset=0x28,bytes=13*4;
    if(!owner.receipts || !owner.unwatched || (stack&3u) || stack<owner.low ||
       std::uint64_t(stack)+offset+bytes>owner.high || destination!=stack+offset ||
       std::uint64_t(source)+bytes>0xffffffffull ||
       !owner.unwatched(owner.receipts,destination,bytes))return false;
    std::array<std::byte,bytes> matrix;
    {
        const auto saved=owner.bank.try_read_view(stack,offset);
        const auto input=owner.bank.try_read_view(source,bytes);
        const auto output=owner.bank.try_write_extent(destination,bytes);
        if(!saved || !input || !output)return false;
        const auto aliases=[](std::span<const std::byte> a,std::span<const std::byte> b) {
            const auto x=reinterpret_cast<std::uintptr_t>(a.data());
            const auto y=reinterpret_cast<std::uintptr_t>(b.data());
            return x<y?y-x<a.size():x-y<b.size();
        };
        const auto cursor=std::as_bytes(std::span(&owner.cursor,1));
        if(aliases(*input,*output) || aliases(*input,*saved) || aliases(*output,*saved) ||
           aliases(*input,cursor) || aliases(*output,cursor) || aliases(*saved,cursor))return false;
        Word inner,outer;
        std::memcpy(&inner,saved->data()+8,4);
        std::memcpy(&outer,saved->data()+20,4);
        if(inner!=0x17de0bu || outer!=0x17ba7du)return false;
        std::memcpy(matrix.data(),input->data(),bytes);
    }
    const std::array range{SourceRuntimeNativeWriteRange{destination,bytes}};
    SourceRuntimeNativeWriteWindow window(owner.bank,range,owner.serial,std::array{owner.receipts});
    if(!window)return false;
    owner.cursor=0x17ddb4u;
    for(Word index=0;index<bytes;index+=4)
        if(!window.store(destination+index,std::span(matrix).subspan(index,4)))std::terminate();
    return true;
}
} // namespace halo2::native_frame_marker
