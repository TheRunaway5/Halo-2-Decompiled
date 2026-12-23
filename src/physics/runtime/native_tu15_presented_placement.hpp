#pragma once

#include "physics/runtime/native_tu15_cluster_notify_systems.hpp"
#include <cstdint>
#include <optional>

namespace halo2::native_presented_placement {
using Word=std::uint32_t;
using native_object_update::none;

// The display supplies a position and neither an orientation nor a force
// request. These are the only two zero-argument outcomes of 1CD620 that
// can reach BF050 without entering 1DC270. The absent case also leaves
// a different object table pointer in EDX.
struct PhysicsMove {
    Word handle=none,row{},flags{};
    bool moves_body() const {
        using namespace native_cluster_notify::cluster_flags;
        return handle!=none && !(flags&(sealed|second_gate));
    }
};

// All checks precede the first spatial deletion. Look up the entire salted
// handle, then check the owning object as well. The live support path still
// performs each single-body or multi-body transform. Fixed bodies, rebuilds,
// sleeping islands and foreign virtual methods can run world callbacks
// requiring the full gameplay bindings, so leave those to the normal entry.
template<class Read,class Resolve>
std::optional<PhysicsMove> inspect(Word object,Word body,Word type,Read read,Resolve resolve) {
    using namespace native_object_update;
    const auto handle=read(body+offsetof(ObjectData,cluster),4);
    if(type==2u || type==3u) {
        if(handle==none)return PhysicsMove{};
        return std::nullopt;
    }
    if((type!=0u && type!=1u && type!=7u && type!=11u) || handle==none)return std::nullopt;
    const auto table=read(globals::clusters,4);
    if(read(table+offsetof(DataArray,datum_size),4)!=sizeof(ClusterRecord))return std::nullopt;
    const Word row=resolve(table,handle);
    if(!row)return std::nullopt;
    const PhysicsMove move{handle,row,read(row+offsetof(ClusterRecord,flags),4)};
    if(type==7u) {
        if(!(move.flags&native_cluster_notify::cluster_flags::second_gate) ||
           read(body+offsetof(ObjectData,node_matrices_size),2)!=52u)return std::nullopt;
        return move;
    }
    if(read(row+8u,4)!=object)return std::nullopt;
    if(!move.moves_body())return move;
    if(move.flags&0x400u)return std::nullopt;
    const Word slots=read(row+0x70u,4),count=read(row+0x74u,4);
    // 1DC270's single-body branch uses slot zero. The multi-body loop
    // visits every slot. Bound the preliminary scan, never the real loop.
    if(!slots || !count || count>32u)return std::nullopt;
    const auto visited=(move.flags&0x200u)?1u:count;
    for(Word i=0;i<visited;++i) {
        const auto rigid=read(slots+i*0x60u+0x40u,4);
        if(!rigid || read(rigid+0x40u,1))return std::nullopt;
        const auto island=read(rigid+0x44u,4);
        if(island && !read(island+0x29u,1))return std::nullopt;
        const auto motion=read(rigid+0x3cu,4);
        if(!motion || read(read(motion,4)+0x4cu,4)!=0x323b20u)return std::nullopt;
    }
    return move;
}

// Address and flag results needed at the two remaining call sites. 1CD620
// saves ESI, reads the component, and on a moving body passes its full handle
// on the stack. Preserve its child frame, including the original alignment.
template<class Frame,class Transform>
void apply(const PhysicsMove& move,Word body,Word rows,Word stack,Frame& frame,Transform transform) {
    auto& gp=frame.gp;
    if(move.handle==none) {
        gp[0]=body;
        gp[2]=rows;
        return;
    }
    gp[0]=move.row;
    gp[2]=(move.flags>>8)&~0xfeu;
    if(!move.moves_body())return;
    const auto offset=gp[6];
    gp[1]=move.flags>>7;
    gp[4]=stack-0x88u;
    gp[6]=move.handle;
    frame.eflags=(frame.eflags&~0x8d5u)|0x44u;
    transform(move.handle,offset);
    gp[6]=offset;
}

// The display caller discards its return registers, but the three child
// entries still see B9460's live arguments and register results.
struct Placement {
    Word stack,object,pool,header,body,flags;

    template<class Frame,class Put,class Transform>
    void prepare_nodes(const PhysicsMove& move,Word z,Frame& child,Put put,Transform transform) const {
        child.gp={object,stack-0x24u,0u,((flags>>8)&~255u)|1u,stack-0x70u,
            pool,12u*(object&65535u),body};
        child.xmm[0]={0x47000000u};child.xmm[1]={0xc7000000u};child.xmm[2]={z};
        child.eflags&=~0x8d5u;
        apply(move,body,header-child.gp[6],stack,child,[&](Word component,Word offset) {
            put(stack-0x74u,0u);put(stack-0x78u,0u);put(stack-0x7cu,0xb958fu);
            put(stack-0x80u,offset);put(stack-0x84u,component);put(stack-0x88u,0x1cd692u);
            transform();
        });
        child.gp[0]=(child.gp[0]&~255u)|1u;child.gp[1]=object;child.gp[4]=stack-0x78u;
        child.eflags&=~0x8d5u;
        put(stack-0x74u,object);put(stack-0x78u,0xb95a1u);
    }

    template<class Frame,class Put>
    void prepare_reconnect(Frame& child,Put put) const {
        child.gp={object,child.gp[1],0u,0u,stack-0x6cu,stack-0x24u,0u,object};
        child.eflags=(child.eflags&~0x8d5u)|0x44u;
        put(stack-0x64u,0u);put(stack-0x68u,object);put(stack-0x6cu,0xb95c0u);
    }
};
} // namespace halo2::native_presented_placement
