#pragma once
#include "halo2/cache.hpp"
#include "halo2/physics_contact_runtime.hpp"
#include "halo2/source_runtime_memory.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include "source_shadow_collection_stats.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cstdlib>
#include <cstring>

namespace halo2::detail {
namespace shadow_classify {
using Word=std::uint32_t;
using View=std::span<const std::byte>;
constexpr Word none=~0u;

template<class T=Word> inline T get(View bytes,std::size_t offset=0) {
    T value;
    std::memcpy(&value,bytes.data()+offset,sizeof(value));
    return value;
}
inline bool overlaps(View a,View b) {
    if(a.empty() || b.empty())return false;
    const auto x=reinterpret_cast<std::uintptr_t>(a.data());
    const auto y=reinterpret_cast<std::uintptr_t>(b.data());
    return x<y+b.size() && y<x+a.size();
}
struct Queue {
    Word header{},count{},flags{};
    View input;
};

// Ordinary, isolated 168900 queues. Resolve the full read set first, including
// the conditional object reads. Leave any fault, mutable alias or nonordinary
// layout to the ordered classifier before publishing even the first push.
struct Classification {
    SourceRuntimeMemory& memory;
    View stack;
    Word owner,definition{},tag_offset{},model=none;
    Queue objects,clusters,instances;
    // Local staging bounds only. Larger source queues take the scalar path.
    std::array<std::uint16_t,512> object_flags;
    std::array<std::uint8_t,2048> bsp_flags;
    SourceRuntimeNativeWriteRange output{};

    Classification(SourceRuntimeMemory& memory,View stack)
        :memory(memory),stack(stack),owner(get(stack,24)) {}

    bool prepare(Word view) {
        if(owner==none)return true;
        // Record the actual backing of the object/tag lookups, context,
        // three queue headers and ID column. Distinct 32-bit addresses can
        // still designate overlapping backing. The loops reload these fields
        // after stores, so none may alias a destination.
        std::array<View,12> inputs;
        unsigned used=0;
        const auto input=[&](Word at,unsigned bytes) -> View {
            const auto data=memory.try_read_view(at,bytes);
            if(!data || used==inputs.size() || overlaps(stack,*data))return {};
            inputs[used++]=*data;
            return *data;
        };
        const auto word=[&](Word at,Word& value) {
            const auto data=input(at,4);
            if(data.empty())return false;
            value=get(data);
            return true;
        };
        Word pool,rows,body,tag,table;
        if(!word(0x4ecbd0u,pool) || !word(pool+0x44u,rows) ||
           !word(rows+12u*(owner&65535u)+8u,body) || !word(body,tag) ||
           !word(0x4f0414u,table))return false;
        tag_offset=(tag&65535u)*16u;
        if(!word(table+tag_offset+8u,definition) || !word(definition+0x38u,model))return false;
        if(model==none) {
            // 168A84 clears the cluster count, leaving both other queues alone.
            if(!word(view+12u,clusters.header))return false;
            output={clusters.header+4u,2};
            const auto count=memory.try_write_extent(output.address,output.bytes);
            return count && !overlaps(stack,*count);
        }

        const auto context=input(view+12u,16);
        if(context.empty())return false;
        View ids;
        const auto queue=[&](Queue& q,unsigned offset,bool object) {
            q.header=get(context,offset);
            const auto header=input(q.header+4u,object?12u:8u);
            if(header.empty())return false;
            const auto count=get<std::int16_t>(header);
            if(count<=0)return true;
            q.count=Word(count);
            q.flags=get(header,4);
            const auto flags=memory.try_read_view(q.flags,2u*q.count);
            if(!flags || overlaps(stack,*flags))return false;
            q.input=*flags;
            if(object) {
                ids=input(get(header,8),4u*q.count);
                if(ids.empty())return false;
            }
            // All active columns must be in one ordinary writable extent,
            // separate from the caller frame, for a single serial publication.
            const auto end=std::max(std::uint64_t(output.address)+output.bytes,
                                    std::uint64_t(q.flags)+q.input.size());
            output.address=output.bytes?std::min(output.address,q.flags):q.flags;
            output.bytes=end-output.address;
            return true;
        };
        if(!queue(objects,8,true) || !queue(clusters,0,false) || !queue(instances,12,false) ||
           objects.count>object_flags.size() || clusters.count+instances.count>bsp_flags.size() ||
           overlaps(objects.input,clusters.input) || overlaps(objects.input,instances.input) ||
           overlaps(clusters.input,instances.input))return false;
        for(unsigned i=0;i<used;++i)
            if(overlaps(inputs[i],objects.input) || overlaps(inputs[i],clusters.input) ||
               overlaps(inputs[i],instances.input))return false;

        // Per-object reads precede all BSP writes. Only stack and object
        // flag stores could alter the following row's lookups.
        const auto read=[&](Word at,auto& value) {
            const auto data=memory.try_read_view(at,sizeof(value));
            if(!data || overlaps(stack,*data) || overlaps(objects.input,*data))return false;
            std::memcpy(&value,data->data(),sizeof(value));
            return true;
        };
        constexpr Word receive=0x1000u,cast=0x2000u;
        const auto self=get<std::uint8_t>(stack,28);
        const auto mask=get(stack,32);
        for(Word i=0;i<objects.count;++i) {
            const auto id=get(ids,4u*i);
            Word flags=get<std::uint16_t>(objects.input,2u*i);
            if(id==owner) {
                Word entry,render;
                if(!read(table+16u*(model&65535u)+8u,entry) || !read(entry+4u,render))return false;
                if(render==none)flags=0;
                else if(!self)flags&=~receive;
            } else {
                Word object;
                std::uint8_t type;
                if(!read(rows+12u*(id&65535u)+8u,object) || !read(object+0xaau,type))return false;
                flags&=~cast;
                if(!(mask&(1u<<(type&31u)))) {
                    Word attributes;
                    if(!read(object+4u,attributes))return false;
                    if(!(attributes&0x80000000u))flags&=~receive;
                }
            }
            object_flags[i]=std::uint16_t(flags);
        }
        unsigned row=0;
        for(const auto* q:{&clusters,&instances})
            for(Word i=0;i<q->count;++i)
                bsp_flags[row++]=get<std::uint8_t>(q->input,2u*i+1u)&~(cast>>8);
        return true;
    }

    // No input views are used after the first write. Keep even unchanged
    // stores and the transient stack index at 168955 / 168A15 in the serial.
    void publish(SourceRuntimeNativeWriteWindow& window,SourcePhysicsContactRuntimeAbi& abi,Word& cursor) const {
        auto& gp=abi.gp;
        const auto sp=gp[4];
        const auto put=[&](Word at,auto value) {
            if(!window.store(at,std::as_bytes(std::span(&value,1))))
                throw FormatError("TU1.5 shadow queue store escaped its admitted extent");
        };
        put(sp-12u,gp[3]);
        if(owner!=none) {
            put(sp-4u,definition);
            if(model==none) {
                put(clusters.header+4u,std::uint16_t(0));
                gp[0]=clusters.header;gp[1]=tag_offset;gp[2]=definition;
            } else {
                put(sp-16u,gp[5]);
                put(sp-8u,0u);
                if(objects.count)put(sp-20u,gp[6]);
                for(Word i=0;i<objects.count;++i) {
                    put(objects.flags+2u*i,object_flags[i]);
                    put(sp-8u,i+1u);
                }
                unsigned row=0;
                for(const auto* q:{&clusters,&instances})
                    for(Word i=0;i<q->count;++i)
                        put(q->flags+2u*i+1u,bsp_flags[row++]);
                gp[0]=instances.count;
                gp[1]=instances.count?instances.header:(clusters.count?clusters.count:clusters.header);
                gp[2]=instances.count?instances.count:instances.header;
            }
        }
        // The final ADD ESP,8 operates on sp-8, before RET 0Ch. Admission
        // excludes wrap, so neither carry nor zero can be set.
        abi.eflags=(abi.eflags&~0x8d5u) | ((sp^(sp-8u))&0x10u) |
            ((std::popcount(sp&255u)&1u)?0u:4u) | ((sp>>31u)<<7u) |
            (((sp^(sp-8u))>>31u)<<11u);
        gp[4]=sp+16u;
        cursor=instances.count?0x168a81u:0x168a91u;
    }
};
} // namespace shadow_classify

// The World owner supplies the complete main camera anchor set. Its observer
// can only be treated as inert when both write ranges miss every active word.
inline bool try_shadow_classify_direct(SourceRuntimeMemory& memory,SourcePhysicsContactRuntimeAbi& abi,
    const void* camera_receipts,const SourceRuntimeWriteSerial& serial,std::uint32_t& cursor,
    std::span<const std::uint32_t> anchors) {
    static const bool reference=[] {
        const auto* value=std::getenv("HALO2_REFERENCE_SHADOW_QUEUES");
        return value && *value;
    }();
    const auto sp=abi.gp[4];
    if(reference || !camera_receipts || std::endian::native!=std::endian::little ||
       sp<20u || sp>0xffffffefu || abi.active_mmx || abi.x87_depth || abi.x87_status ||
       !abi.floating_point || abi.floating_point->x87_control_word!=0x27fu ||
       abi.floating_point->mxcsr!=0x1f80u)return false;
    const auto stack=memory.try_read_view(sp-20u,36);
    if(!stack)return false;
    shadow_classify::Classification plan(memory,*stack);
    if(!plan.prepare(abi.gp[7]))return false;
    const std::array ranges{SourceRuntimeNativeWriteRange{sp-20u,20},plan.output};
    for(auto address:anchors)for(auto range:ranges)
        if(range.bytes && std::uint64_t(address)<std::uint64_t(range.address)+range.bytes &&
           std::uint64_t(range.address)<std::uint64_t(address)+4u)return false;
    const std::array allowed{camera_receipts};
    SourceRuntimeNativeWriteWindow window(memory,std::span(ranges).first(plan.output.bytes?2u:1u),serial,allowed);
    if(!window)return false;
    plan.publish(window,abi,cursor);
    if(auto* stats=shadow_collection_stats())stats->native_queues.fetch_add(1,std::memory_order_relaxed);
    return true;
}
} // namespace halo2::detail
