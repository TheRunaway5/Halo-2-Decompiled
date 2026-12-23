#pragma once
#include "physics/runtime/native_tu15_frame_bound_sweep.hpp"
#include "physics/runtime/native_tu15_world_collision_update.hpp"

namespace halo2::native_world_collision_update {
inline constexpr world::Function sweep_sites[]{{0x2ea380u,0x2eafa0u,image_offset,image_offset}};

// World 2EA380 updates the three sorted endpoint arrays in place. The
// semantic broad-phase owner consumes typed bounds. At this call boundary
// the caller also owns the stack scratch, condition flags and fault cursor.
// Keep each visible load/store in its original order, even when two passes
// touch the same node. Sites below are offsets from the 2E0000 image page.
template<class State,class Reserve>
struct BoundSweep {
    using Word=std::uint32_t;
    world::Port<State>& port;
    Reserve& reserve;
    typename world::Port<State>::Flags& flags=port.flags;
    static constexpr Word pc(Word site){return 0x2e0000u+site;}

    Word read(Word site,Word address){return port.read(pc(site),address,4);}
    Word half(Word site,Word address){return port.read(pc(site),address,2);}
    void low(Word& reg,Word site,Word address){reg=(reg&0xffff0000u)|half(site,address);}
    void write(Word site,Word address,Word value){port.store(pc(site),address,4,value);}
    void put(Word site,Word address,Word value){port.store(pc(site),address,2,value&65535u);}
    void adjust(Word site,Word address,bool decrement) {
        put(site,address,flags.increment(half(site,address),2,decrement));
    }
    bool less()const{return flags.sf!=flags.of;}
    bool greater()const{return !flags.zf && !less();}

    void grow(Word site,Word stride,Word array) {
        port.push(pc(site),stride);
        port.push(pc(site+2),array);
        port.push(pc(site+3),pc(site+8));
        try {port.call_child(0x2e3250u,reserve);}
        catch(...) {
            // A failed allocation leaves the child at its real suspension
            // site. Never roll its stack or flags back to the calling frame.
            port.gp=port.s.gp;flags=port.s.flags;throw;
        }
    }

    // Four lanes, including the unused W lane. The integer representation of
    // the biased vector is shifted, with the endpoint kind in the low bit.
    using Inputs=native_frame_bound_sweep::Inputs;
    using Reads=native_frame_bound_sweep::Reads;
    template<bool Typed>
    Word initial(const Inputs& in,Word site,Word address,Word value,unsigned long long Reads::*metric) {
        if constexpr(!Typed)return read(site,address);
        port.at(pc(site));
        if(in.reads)++(in.reads->*metric);
        return value;
    }

    template<bool Typed=false>
    void quantize(const Inputs& in={}) {
        using native_tu15_leaves::ordered_add_ps;
        using native_tu15_leaves::ordered_mul_ps;
        auto& [a,c,d,owner,sp,bp,node,peer]=port.gp;
        auto& x=port.s.xmm;
        owner=initial<Typed>(in,0xa3a8,sp+12,in.owner,&Reads::locals);
        a=initial<Typed>(in,0xa3ac,bp+12,in.source,&Reads::arguments);
        x[5]=port.read_vector(pc(0xa3af),a);
        x[4]=port.read_vector(pc(0xa3b2),owner+16);
        x[0]=port.read_vector(pc(0xa3b6),owner+48);
        x[3]=port.read_vector(pc(0xa3ba),0x41c6a0u);
        x[2]=port.read_vector(pc(0xa3c1),0x41c690u);
        x[1]=port.read_vector(pc(0xa3c8),0x41c680u);
        x[5]=ordered_add_ps(x[5],x[4]);
        x[4]=port.read_vector(pc(0xa3d2),owner+32);
        const auto bias=[&] {
            x[5]=_mm_min_ps(x[5],x[3]);
            x[5]=_mm_max_ps(x[5],x[2]);
            x[5]=ordered_add_ps(x[5],x[1]);
        };
        x[5]=ordered_mul_ps(x[5],x[0]);
        bias();
        port.store_vector(pc(0xa3e2),sp+0x30,x[5]);
        // The two MOVAPS stores and all halfword stores remain observable.
        // Until A4A3 only this frame writes to the proven contiguous stack.
        // Preserve the low bits of the two packed, unaligned word reloads.
        using Lanes=std::array<Word,4>;
        const auto lo=std::bit_cast<Lanes>(x[5]);
        const auto packed=[](Word first,Word second){return ((first>>7)&65535u)|((second>>7)<<16);};
        const auto lane=[&](Word site,Word offset,Word value){
            return initial<Typed>(in,site,sp+offset,value,&Reads::lanes);
        };
        x[5]=port.read_vector(pc(0xa3e7),a+16);
        c=flags.right(lane(0xa3eb,0x30,lo[0]),7,4,false);
        put(0xa3f2,sp+0x28,c);
        c=lane(0xa3f7,0x34,lo[1]);
        x[5]=ordered_add_ps(x[5],x[4]);
        c=flags.right(c,7,4,false);
        x[5]=ordered_mul_ps(x[5],x[0]);
        put(0xa404,sp+0x2a,c);
        c=lane(0xa409,0x38,lo[2]);peer=lane(0xa40d,0x28,packed(lo[0],lo[1]));
        bias();
        port.store_vector(pc(0xa41a),sp+0x40,x[5]);
        const auto hi=std::bit_cast<Lanes>(x[5]);
        a=lane(0xa41f,0x40,hi[0]);node=lane(0xa423,0x48,hi[2]);
        a=flags.right(a,7,4,false)&65535u;
        c=flags.right(c,7,4,false);
        put(0xa430,sp+0x2c,c);
        c=lane(0xa435,0x44,hi[1]);
        a=flags.logic(a|1u,4);
        write(0xa43c,sp+0x60,a);
        c=flags.right(c,7,4,false);
        d=initial<Typed>(in,0xa443,bp+0x18,in.removed,&Reads::arguments);
        a=c&65535u;c=initial<Typed>(in,0xa449,sp+0x1c,in.bounds,&Reads::locals);c=read(0xa44d,c);
        a=flags.logic(a|1u,4);
        node=flags.right(node,7,4,false);
        write(0xa455,sp+0x64,a);
        peer=flags.logic(peer&0xfffeu,4);
        a=node&65535u;node=read(0xa462,c);
        write(0xa464,sp+0x50,peer);
        peer=lane(0xa468,0x2a,packed(lo[1],lo[2]));
        a=flags.logic(a|1u,4);peer=flags.logic(peer&0xfffeu,4);
        write(0xa475,sp+0x68,a);
        a=read(0xa479,owner+0x40);
        write(0xa47c,sp+16,node);
        node=flags.shift(node,4,4);
        c=half(0xa483,node+a+8);
        node=flags.plus(node,a,4);
        write(0xa48a,sp+0x54,peer);
        peer=flags.logic(lane(0xa48e,0x2c,lo[2]>>7)&0xfffeu,4);
        write(0xa498,sp+0x14,a);
        a=read(0xa49c,owner+0x4c);owner=lane(0xa49f,0x50,(lo[0]>>7)&0xfffeu);
        write(0xa4a3,sp+0x58,peer);
    }

    // The X pass tests both other dimensions in two packed subtractions.
    // For the first leftward pass the order of ESI/EBX and EAX/EDX differs.
    bool overlap_x(Word site,Word& value,Word& temp,Word peer) {
        const Word node=port.gp[esi];
        temp=read(site,node);
        value=read(site+2,peer+4);
        value=flags.minus(value,temp,4);
        temp=read(site+7,node+4);
        temp=flags.minus(temp,read(site+10,peer),4);
        value=flags.logic(value|temp,4);
        flags.logic(value&0x80008000u,4);
        return flags.zf;
    }

    void expand_left_x() {
        auto& [a,c,d,peer,sp,bp,node,edge]=port.gp;
        edge=a+c*4u;
        a=half(0xa4aa,edge-4);
        flags.minus(peer,a,4);
        write(0xa4b0,sp+0x18,c);
        if(less()) {
            do {
                d=half(0xa4c0,edge-2);
                peer=flags.shift(d,4,4);
                peer=flags.plus(peer,read(0xa4c9,sp+0x14),4);
                flags.logic(a&1u,1);
                put(0xa4cf,edge,a);put(0xa4d2,edge+2,d);
                if(flags.zf)put(0xa58f,peer+8,c);
                else {
                    put(0xa4dc,peer+10,c);
                    if(overlap_x(0xa4e0,d,a,peer))add_left_x();
                }
                low(d,0xa593,sp+16);
                edge=flags.plus(edge,0xfffffffcu,4);
                c=flags.increment(c,4,true);
                put(0xa59c,edge+2,d);
                d=read(0xa5a0,sp+0x50);
                put(0xa5a4,node+8,c);
                a=half(0xa5a8,edge-4);
                flags.minus(d,a,4);
                write(0xa5ae,sp+0x18,c);
            } while(less());
            d=read(0xa5b8,bp+0x18);
        }
        low(a,0xa5bb,sp+0x50);put(0xa5c0,edge,a);
    }

    // A tagged peer is a marker list of 16-bit indices. Ordinary peers
    // instead append two object handles to the caller's pair buffer.
    void add_left_x() {
        auto& [a,c,d,peer,sp,bp,node,edge]=port.gp;
        a=read(0xa4fa,peer+12);
        flags.logic(a&1u,1);
        d=read(0xa4ff,sp+12);d=read(0xa503,d+0x78);
        if(flags.zf) {
            a=read(0xa508,bp+0x14);
            d=flags.logic(read(0xa50b,a+8)&0x7fffffffu,4);
            flags.minus(read(0xa514,a+4),d,4);
            if(flags.zf) {
                grow(0xa519,8,a);
                c=read(0xa521,sp+0x20);a=read(0xa525,bp+0x14);
                sp=flags.plus(sp,8,4);
            }
            d=read(0xa52b,a+4);a=read(0xa52e,a);
            a+=d*8;
            write(0xa533,sp+0x18,a);
            a=read(0xa537,bp+0x14);
            d=flags.increment(d,4,false);
            write(0xa53b,a+4,d);
            d=read(0xa53e,node+12);a=read(0xa541,sp+0x18);
            write(0xa545,a,d);d=read(0xa547,peer+12);write(0xa54a,a+4,d);
        } else {
            a=flags.logic(a&~1u,4);peer=a+d+4;
            a=read(0xa556,peer+8);d=read(0xa559,peer+4);
            a=flags.logic(a&0x7fffffffu,4);
            flags.minus(d,a,4);write(0xa563,sp+0x20,peer);
            if(flags.zf) {
                grow(0xa569,2,peer);
                c=read(0xa571,sp+0x20);sp=flags.plus(sp,8,4);
            }
            d=read(0xa578,peer+4);a=read(0xa57b,peer);
            low(peer,0xa57d,sp+0x10);put(0xa582,a+d*2,peer);
            a=read(0xa586,sp+0x20);
            write(0xa58a,a+4,flags.increment(read(0xa58a,a+4),4,false));
        }
    }

    void add_right_x() {
        auto& [a,c,d,edge,sp,bp,node,peer]=port.gp;
        a=read(0xa628,peer+12);
        flags.logic(a&1u,1);
        d=read(0xa62d,sp+12);c=read(0xa631,d+0x78);
        if(flags.zf) {
            a=read(0xa636,bp+0x14);
            c=read(0xa639,a+8);d=read(0xa63c,a+4);
            c=flags.logic(c&0x7fffffffu,4);
            flags.minus(d,c,4);
            if(flags.zf) {
                d=a;grow(0xa64b,8,d);
                sp=flags.plus(sp,8,4);
            }
            d=read(0xa656,bp+0x14);
            a=read(0xa659,d+4);c=read(0xa65c,d);c+=a*8;
            a=flags.increment(a,4,false);write(0xa662,d+4,a);
            d=read(0xa665,node+12);write(0xa668,c,d);
            a=read(0xa66a,peer+12);d=read(0xa66d,bp+0x18);
            write(0xa670,c+4,a);
        } else {
            a=flags.logic(a&~1u,4);peer=a+c+4;
            c=read(0xa67c,peer+8);a=read(0xa67f,peer+4);
            c=flags.logic(c&0x7fffffffu,4);flags.minus(a,c,4);
            if(flags.zf) {
                grow(0xa68c,2,peer);
                sp=flags.plus(sp,8,4);
            }
            d=read(0xa697,peer+4);a=read(0xa69a,peer);
            low(c,0xa69c,sp+0x10);put(0xa6a1,a+d*2,c);
            a=read(0xa6a5,peer+4);d=read(0xa6a8,bp+0x18);
            a=flags.increment(a,4,false);write(0xa6ac,peer+4,a);
        }
    }

    // Both shrinking passes have the same instruction layout starting at
    // 2EA729 / 2EA837, including swap-removing the last marker list item.
    void remove_x(Word site) {
        auto& [a,c,d,edge,sp,bp,node,peer]=port.gp;
        a=read(site,sp+12);c=read(site+4,a+0x78);
        a=read(site+7,peer+12);flags.logic(a&1u,1);
        if(flags.zf) {
            c=read(site+14,d+8);a=read(site+17,d+4);
            c=flags.logic(c&0x7fffffffu,4);flags.minus(a,c,4);
            if(flags.zf) {
                d=read(site+30,bp+0x18);
                grow(site+33,8,d);
                d=read(site+41,bp+0x18);
                sp=flags.plus(sp,8,4);
            }
            append_pair(site+47,d,c,node,peer);
            return;
        }
        a=flags.logic(a&~1u,4);
        peer=read(site+75,a+c+8);
        a=flags.plus(a,c,4);
        c=flags.logic(0,4);flags.logic(peer,4);
        bool found=false;
        if(greater()) {
            d=read(site+87,a+4);peer=read(site+90,sp+16);
            do {
                flags.minus(half(site+94,d),peer,2);
                if(flags.zf){found=true;break;}
                c=flags.increment(c,4,false);d=flags.plus(d,2,4);
                flags.minus(c,read(site+103,a+8),4);
            } while(less());
            d=read(site+(found?134u:108u),bp+0x18);
        }
        if(!found)c=flags.logic(0xffffffffu,4);
        peer=read(site+114,a+8);peer=flags.increment(peer,4,true);
        write(site+118,a+8,peer);
        a=read(site+121,a+4);
        low(peer,site+124,a+peer*2);
        put(site+128,a+c*2,peer);
    }

    // All ordinary pair emissions except the X additions share the same
    // six accesses. The count write precedes both handle reads.
    void append_pair(Word site,Word& array,Word& destination,Word node,Word peer) {
        auto& count=port.gp[eax];
        count=read(site,array+4);
        destination=read(site+3,array);destination+=count*8;
        count=flags.increment(count,4,false);
        write(site+9,array+4,count);
        count=read(site+12,node+12);write(site+15,destination,count);
        count=read(site+17,peer+12);write(site+20,destination+4,count);
    }

    void expand_right_x() {
        auto& [a,c,d,edge,sp,bp,node,peer]=port.gp;
        c=half(0xa5c3,node+10);
        a=read(0xa5c7,sp+12);a=read(0xa5cb,a+0x4c);
        edge=a+c*4;
        a=half(0xa5d1,edge+4);c=read(0xa5d5,sp+0x60);
        edge=flags.plus(edge,4,4);flags.minus(c,a,4);
        while(greater()) {
            adjust(0xa5e4,node+10,false);
            peer=half(0xa5e8,edge+2);c=read(0xa5ec,sp+0x14);
            peer=flags.shift(peer,4,4);peer=flags.plus(peer,c,4);
            flags.logic(a&1u,1);
            c=read(0xa5f7,edge);write(0xa5f9,edge-4,c);
            low(c,0xa5fc,sp+16);put(0xa601,edge+2,c);
            if(!flags.zf)adjust(0xa6b1,peer+10,true);
            else {
                adjust(0xa60b,peer+8,true);
                if(overlap_x(0xa60f,a,c,peer))add_right_x();
            }
            a=half(0xa6b5,edge+4);c=read(0xa6b9,sp+0x60);
            edge=flags.plus(edge,4,4);flags.minus(c,a,4);
        }
    }

    template<bool Upper>
    void shrink_x() {
        auto& [a,c,d,edge,sp,bp,node,peer]=port.gp;
        constexpr Word offset=Upper?10:8,step=Upper?0xfffffffcu:4u;
        constexpr Word bound=Upper?0x60:0x50;
        if constexpr(Upper) {
            a=half(0xa6c8,node+10);
            peer=read(0xa6cc,sp+12);peer=read(0xa6d0,peer+0x4c);
            edge=peer+a*4;
            a=half(0xa6d6,edge-4);flags.minus(c,a,4);
        } else {
            a=half(0xa7ce,node+8);
            c=read(0xa7d2,sp+12);c=read(0xa7d6,c+0x4c);
            edge=c+a*4;
            a=half(0xa7dc,edge+4);flags.minus(read(0xa7e0,sp+bound),a,4);
        }
        constexpr Word site=Upper?0xa6e2:0xa7f0;
        while(Upper?less():greater()) {
            c=read(site,sp+0x14);
            edge=flags.plus(edge,step,4);
            adjust(site+7,node+offset,Upper);
            peer=half(site+11,edge+2);
            peer=flags.shift(peer,4,4);peer=flags.plus(peer,c,4);
            flags.logic(a&1u,1);
            c=read(site+22,edge);write(site+24,edge-step,c);
            low(c,site+27,sp+16);put(site+32,edge+2,c);
            if(flags.zf!=Upper)adjust(site+210,peer+offset,!Upper);
            else {
                adjust(site+42,peer+(Upper?8:10),!Upper);
                if(overlap_x(site+46,a,c,peer))remove_x(site+71);
            }
            a=half(site+214,edge+step);
            flags.minus(read(site+218,sp+bound),a,4);
        }
        low(c,site+228,sp+bound);
        if constexpr(!Upper)d=read(0xa8d9,sp+12);
        put(Upper?0xa7cb:0xa8dd,edge,c);
    }

    // For Y and Z the other two axes are tested one halfword at a time.
    // The operand order changes on the last sweep. Each difference wraps
    // at 16 bits and the final TEST examines AH, including its sign flag.
    template<bool Z,bool Adding>
    bool overlap_yz(Word site) {
        auto& [a,c,d,edge,sp,bp,node,peer]=port.gp;
        auto& delta=Adding?d:c;
        const auto difference=[&](Word& result,Word from,Word to,Word at) {
            result=flags.logic(0,4);
            result=half(at,from);
            result=flags.minus(result,half(at+4,to),2);
        };
        difference(delta,Z?peer+10:node+6,Z?node+8:peer+2,site+2);
        difference(a,Z?node+10:peer+6,Z?peer+8:node+2,site+12);
        a=flags.logic(a|delta,4);
        difference(delta,Z?peer+4:node+10,Z?node:peer+8,site+24);
        a=flags.logic(a|delta,4);
        difference(delta,Z?node+4:peer+10,Z?peer:node+8,site+(Z?35:36));
        a=flags.logic(a|delta,4);
        flags.logic((a>>8)&255u,1);
        return !flags.sf;
    }

    template<bool Adding>
    void emit_yz(Word site) {
        auto& [a,c,d,edge,sp,bp,node,peer]=port.gp;
        auto& array=Adding?c:d;
        auto& destination=Adding?d:c;
        a=read(site,array+8);
        destination=read(site+3,array+4);
        a=flags.logic(a&0x7fffffffu,4);
        flags.minus(destination,a,4);
        if(flags.zf) {
            c=read(site+15,bp+(Adding?0x14:0x18));
            grow(site+18,8,c);
            array=read(site+26,bp+(Adding?0x14:0x18));
            sp=flags.plus(sp,8,4);
        }
        append_pair(site+32,array,destination,node,peer);
    }

    template<bool Z>
    void expand_left_yz() {
        auto& [a,c,d,edge,sp,bp,node,peer]=port.gp;
        constexpr Word index=Z?2:0;
        constexpr Word bound=Z?0x58:0x54;
        if constexpr(Z) {
            a=half(0xac2a,node+2);c=read(0xac2e,sp+12);c=read(0xac32,c+0x64);
            edge=c+a*4;
            c=read(0xac38,sp+bound);
            write(0xac3c,sp+0x18,a);
            a=half(0xac40,edge-4);flags.minus(c,a,4);
            c=read(0xac46,bp+0x14);
        } else {
            a=half(0xa8e0,node);c=read(0xa8e3,d+0x58);d=read(0xa8e6,sp+bound);
            edge=c+a*4;
            c=read(0xa8ed,bp+0x14);write(0xa8f0,sp+0x18,a);
            a=half(0xa8f4,edge-4);flags.minus(d,a,4);
        }
        constexpr Word site=Z?0xac50:0xa900;
        if(less()) {
            do {
                d=half(site,edge-2);
                peer=flags.shift(d,4,4);
                peer=flags.plus(peer,read(site+9,sp+0x14),4);
                flags.logic(a&1u,1);
                put(site+15,edge+2,d);
                low(d,site+19,sp+0x18);put(site+24,edge,a);
                if(flags.zf)put(Z?0xacda:0xa98c,peer+index,d);
                else {
                    put(site+29,peer+index+4,d);
                    if(overlap_yz<Z,true>(site+33))emit_yz<true>(Z?0xaca1:0xa953);
                }
                constexpr Word tail=Z?0xacde:0xa98f;
                a=read(tail,sp+0x18);low(d,tail+4,sp+16);
                edge=flags.plus(edge,0xfffffffcu,4);
                a=flags.increment(a,4,true);
                put(tail+13,edge+2,d);
                d=read(tail+17,sp+bound);write(tail+21,sp+0x18,a);
                put(tail+25,node+index,a);
                a=half(Z?0xacfb:0xa9ab,edge-4);
                flags.minus(d,a,4);
            } while(less());
            if constexpr(Z)d=read(0xad07,bp+0x18);
        }
        if constexpr(Z) {
            low(a,0xad0a,sp+bound);peer=read(0xad0f,sp+12);put(0xad13,edge,a);
        } else put(0xa9b7,edge,d);
    }

    template<bool Z>
    void expand_right_yz() {
        auto& [a,c,d,edge,sp,bp,node,peer]=port.gp;
        constexpr Word index=Z?6:4;
        constexpr Word bound=Z?0x68:0x64;
        if constexpr(Z) {
            a=half(0xad16,node+6);peer=read(0xad1a,peer+0x64);
            edge=peer+a*4;a=half(0xad20,edge+4);
            peer=read(0xad24,sp+bound);edge=flags.plus(edge,4,4);
            flags.minus(peer,a,4);
        } else {
            a=half(0xa9ba,node+4);d=read(0xa9be,sp+12);d=read(0xa9c2,d+0x58);
            edge=d+a*4;a=half(0xa9c8,edge+4);
            d=read(0xa9cc,sp+bound);edge=flags.plus(edge,4,4);
            flags.minus(d,a,4);
        }
        if(!greater())return;
        constexpr Word site=Z?0xad33:0xa9e0;
        do {
            adjust(site,node+index,false);
            peer=half(site+4,edge+2);d=read(site+8,sp+0x14);
            peer=flags.shift(peer,4,4);peer=flags.plus(peer,d,4);
            flags.logic(a&1u,1);
            d=read(site+19,edge);write(site+21,edge-4,d);
            low(d,site+24,sp+16);put(site+29,edge+2,d);
            if(!flags.zf)adjust(Z?0xadc3:0xaa71,peer+index,true);
            else {
                adjust(site+35,peer+index-4,true);
                if(overlap_yz<Z,true>(Z?0xad5a:0xaa06))emit_yz<true>(Z?0xad8a:0xaa38);
            }
            a=half(Z?0xadc7:0xaa75,edge+4);
            d=read(Z?0xadcb:0xaa79,sp+bound);
            edge=flags.plus(edge,4,4);flags.minus(d,a,4);
        } while(greater());
        if constexpr(Z)d=read(0xadda,bp+0x18);
    }

    template<bool Z,bool Upper>
    void shrink_yz() {
        auto& [a,c,d,edge,sp,bp,node,peer]=port.gp;
        constexpr Word index=(Z?2:0)+(Upper?4:0),step=Upper?0xfffffffcu:4u;
        constexpr Word bound=(Z?0x58:0x54)+(Upper?0x10:0);
        if constexpr(Upper) {
            c=half(Z?0xaddd:0xaa88,node+index);
            if constexpr(Z) {
                a=read(0xade1,sp+12);a=read(0xade5,a+0x64);
            } else {
                d=read(0xaa8c,sp+12);a=read(0xaa90,d+0x58);
            }
            edge=a+c*4;
            a=half(Z?0xadeb:0xaa96,edge-4);c=read(Z?0xadef:0xaa9a,sp+bound);
            flags.minus(c,a,4);
            if constexpr(!Z)if(less())d=read(0xaaa6,bp+0x18);
        } else {
            if constexpr(Z) {
                c=half(0xaeae,node+2);a=read(0xaeb2,a+0x64);
            } else {
                c=half(0xab5f,node);a=read(0xab62,d+0x58);d=read(0xab65,bp+0x18);
            }
            edge=a+c*4;
            a=half(Z?0xaeb8:0xab6b,edge+4);c=read(Z?0xaebc:0xab6f,sp+bound);
            flags.minus(c,a,4);
        }
        constexpr Word site=Z?(Upper?0xae00:0xaed0):(Upper?0xaab0:0xab80);
        constexpr Word shifted=site+(!Z && !Upper?10:11);
        constexpr Word next=Z?(Upper?0xae97:0xaf67):(Upper?0xab48:0xac17);
        while(Upper?less():greater()) {
            c=read(site,sp+0x14);
            edge=flags.plus(edge,step,4);
            adjust(site+7,node+index,Upper);
            peer=half(shifted,edge+2);
            peer=flags.shift(peer,4,4);peer=flags.plus(peer,c,4);
            flags.logic(a&1u,1);
            c=read(shifted+11,edge);write(shifted+13,edge-step,c);
            low(c,shifted+16,sp+16);put(shifted+21,edge+2,c);
            if(flags.zf!=Upper)adjust(next-(!Z && !Upper?3:4),peer+index,!Upper);
            else {
                adjust(shifted+27,peer+(Upper?index-4:index+4),!Upper);
                if(overlap_yz<Z,false>(Z?site+42:site+41))emit_yz<false>(Z?site+90:site+91);
            }
            a=half(next,edge+step);c=read(next+4,sp+bound);
            flags.minus(c,a,4);
        }
        if constexpr(Upper && Z) {
            a=read(0xaea7,sp+12);put(0xaeab,edge,c);
        } else if constexpr(Upper) {
            d=read(0xab58,sp+12);put(0xab5c,edge,c);
        } else if constexpr(!Z)put(0xac27,edge,c);
    }

    template<bool Typed=false>
    void run(const Inputs& in={}) {
        auto& [a,c,d,edge,sp,bp,node,peer]=port.gp;
        port.push(pc(0xa380),bp);bp=sp;
        sp=flags.logic(sp&0xfffffff0u,4);
        sp=flags.minus(sp,0x64,4);
        a=initial<Typed>(in,0xa389,bp+8,in.bounds,&Reads::arguments);
        write(0xa38c,sp,c);
        c=initial<Typed>(in,0xa38f,bp+16,in.count,&Reads::arguments);
        port.push(pc(0xa392),edge);
        c=a+c*4;flags.minus(a,c,4);
        port.push(pc(0xa398),node);port.push(pc(0xa399),peer);
        write(0xa39a,sp+0x24,c);write(0xa39e,sp+0x1c,a);
        bool first=true;
        while(flags.cf) {
            if constexpr(Typed) {
                if(first)quantize<true>(in);
                else quantize();
                first=false;
            } else quantize();
            expand_left_x();expand_right_x();shrink_x<true>();shrink_x<false>();
            expand_left_yz<false>();expand_right_yz<false>();
            shrink_yz<false,true>();shrink_yz<false,false>();
            expand_left_yz<true>();expand_right_yz<true>();
            shrink_yz<true,true>();shrink_yz<true,false>();
            a=read(0xaf77,sp+0x1c);node=read(0xaf7b,bp+12);
            put(0xaf7e,edge,c);c=read(0xaf81,sp+0x24);
            a=flags.plus(a,4,4);node=flags.plus(node,32,4);
            flags.minus(a,c,4);
            write(0xaf8d,bp+12,node);write(0xaf90,sp+0x1c,a);
        }
        peer=port.pop(pc(0xaf9a));node=port.pop(pc(0xaf9b));edge=port.pop(pc(0xaf9c));
        sp=bp;bp=port.pop(pc(0xaf9f));
        port.ret(pc(0xafa0),20);
        port.publish(pc(0xafa0));
    }
};

template<class State,class Reference,class Reserve>
bool sweep(State& s,std::span<const std::uint32_t> canonical,Reference reference,Reserve reserve) {
    return update(s,sweep_sites,canonical,reference,[&](world::Port<State>& port) {
        BoundSweep<State,Reserve>{port,reserve}.run();
    });
}
} // namespace halo2::native_world_collision_update
