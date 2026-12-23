#pragma once

#include "physics/runtime/native_tu15_world_command_frame.hpp"
#include <cstdint>
#include <cstddef>
#include <cstring>

namespace halo2::native_command_fields {
using native_command_detail::Word;
using native_command_detail::enabled;
using physics_step_detail::r;
using physics_step_detail::w;

// 25C290 publishes only the requested changes to a session snapshot. Its
// caller owns both the destination and the cumulative dirty mask.
struct Snapshot {
    std::uint16_t group[5],tail[9];
    std::uint8_t state,active;
    std::uint16_t first,last;
};
static_assert(offsetof(Snapshot,tail)==10 && offsetof(Snapshot,state)==28 &&
              offsetof(Snapshot,active)==29 && offsetof(Snapshot,first)==30 &&
              offsetof(Snapshot,last)==32 && sizeof(Snapshot)==34);

template<class State> struct Update {
    native_command_detail::Frame<State,0x25c290u,0x25c3b4u> frame;
    static constexpr Word global_session=0x4f63b8u;
    static constexpr Word source_header=6, source_tail=16;

    void dirty(Word pc,Word mask) {
        auto& s=frame.s;
        frame.at(pc);
        const auto at=s.gp[2];
        const auto bits=s.flags.logic(r(s.memory,at)|mask,4);
        w(s.memory,s.observe,pc,at,4,bits);
    }

    bool matches() {
        auto& [out,value,mask,group,stack,session,dst,src]=frame.gp;
        auto& s=frame.s;
        auto& flags=frame.flags;
        s.set(1,frame.read(0x25c2ad,session+source_header,2),2,0);
        frame.at(0x25c2b1);flags.minus(r(s.memory,out,2),value&0xffffu,2);
        frame.push(0x25c2b4,src);
        frame.at(0x25c2b5);
        if(!flags.zf)return false;

        // The unobserved equal case needs no repeated address translation.
        // Admit both ranges after the push, including when the stack aliases
        // the destination. Reverse comparisons keep their actual direction.
        if(frame.ordinary() && !(s.other_flags&1024u)) {
            constexpr Word rest=offsetof(Snapshot,state)-2;
            const Word a=out+2,b=session+source_header+2;
            const auto* left=s.memory.direct_page(a,rest);
            const auto* right=s.memory.direct_page(b,rest);
            if(left && right && !std::memcmp(left->bytes+(a&4095u),right->bytes+(b&4095u),rest)) {
                value=0;
                group=flags.logic(0,4);
                dst=out+offsetof(Snapshot,state);
                src=session+source_header+offsetof(Snapshot,state);
                flags.minus(0,0,2);
                return true;
            }
        }
        for(Word n=0;n!=4;++n) {
            const Word site=0x25c2b7u+n*10;
            s.set(1,frame.read(site,out+2+n*2,2),2,0);
            frame.at(site+4);flags.minus(value&0xffffu,r(s.memory,session+8+n*2,2),2);
            frame.at(site+8);
            if(!flags.zf)return false;
        }
        frame.at(0x25c2df);value=9;
        frame.at(0x25c2e4);src=session+source_tail;
        frame.at(0x25c2e7);dst=out+offsetof(Snapshot,tail);
        frame.at(0x25c2ea);group=flags.logic(0,4);
        frame.at(0x25c2ec);
        while(value) {
            // Preserve the two scalar reads as arguments to the same
            // subtraction, including compiler order for faulting operands.
            flags.minus(r(s.memory,dst,2),r(s.memory,src,2),2);
            const Word delta=(s.other_flags&1024u)?Word(-2):2u;
            dst+=delta;
            src+=delta;
            --value;
            if(!flags.zf)break;
            frame.at(0x25c2ec);
        }
        frame.at(0x25c2ef);
        return flags.zf;
    }

    void copy_header() {
        auto& [out,value,mask,group,stack,session,dst,src]=frame.gp;
        // The five halfword writes and four full words are interleaved with
        // source reads, so a callback or an overlap can change the next word.
        constexpr Word loads[]{0x25c2f1,0x25c2f8,0x25c300,0x25c308,0x25c310};
        for(Word n=0;n<5;++n) {
            frame.s.set(1,frame.read(loads[n],session+source_header+n*2,2),2,0);
            frame.store(loads[n]+4,out+n*2,2,value&0xffffu);
        }
        frame.at(0x25c318);value=session+source_tail;
        src=frame.read(0x25c31b,value);
        frame.at(0x25c31d);dst=out+offsetof(Snapshot,tail);
        frame.store(0x25c320,dst,4,src);
        for(Word n=0;n<3;++n) {
            const Word site=0x25c322u+n*6;
            src=frame.read(site,value+4+n*4);
            frame.store(site+3,dst+4+n*4,4,src);
        }
        frame.s.set(1,frame.read(0x25c334,value+16,2),2,0);
        frame.store(0x25c338,dst+16,2,value&0xffffu);
        dirty(0x25c33c,1);
    }

    void run() {
        auto& [out,value,mask,group,stack,session,dst,src]=frame.gp;
        auto& s=frame.s;
        auto& flags=frame.flags;
        s.set(0,frame.read(0x25c290,stack+4,1),1,0);
        mask=frame.read(0x25c294,stack+8);
        frame.push(0x25c298,group);
        frame.push(0x25c299,session);
        session=frame.read(0x25c29a,global_session);
        frame.at(0x25c2a0);flags.logic(out&1u,1);
        out=frame.read(0x25c2a2,stack+0x14);
        frame.push(0x25c2a6,dst);
        frame.at(0x25c2a7);
        if(!flags.zf) {
            if(!matches())copy_header();
            frame.pop(0x25c33f,7);
        }
        // Reload masked arguments at their original points. The byte at
        // +1C compares against a full 16-bit source before truncation.
        s.set(1,frame.read(0x25c340,stack+0x10,1),1,0);
        frame.at(0x25c344);flags.logic(value&2u,1);
        frame.at(0x25c347);
        if(!flags.zf) {
            dst=frame.read(0x25c349,out+offsetof(Snapshot,state),1);
            frame.at(0x25c34d);flags.minus(dst&0xffffu,r(s.memory,session+0x6c,2),2);
            frame.at(0x25c351);
            if(!flags.zf) {
                s.set(3,frame.read(0x25c353,session+0x6c,1),1,0);
                frame.store(0x25c356,out+offsetof(Snapshot,state),1,group&255u);
                dirty(0x25c359,2);
            }
        }
        frame.at(0x25c35c);flags.logic(value&4u,1);
        frame.at(0x25c35f);
        if(!flags.zf) {
            s.set(3,frame.read(0x25c361,out+offsetof(Snapshot,active),1),1,0);
            s.set(1,frame.read(0x25c364,session+0xc08,1),1,0);
            frame.at(0x25c36a);flags.logic(group&255u,1);
            frame.at(0x25c36c);s.set(3,!flags.zf,1,0);
            frame.at(0x25c36f);flags.minus(group&255u,value&255u,1);
            frame.at(0x25c371);
            if(!flags.zf) {
                frame.at(0x25c373);flags.logic(value&255u,1);
                frame.at(0x25c375);s.set(1,!flags.zf,1,0);
                frame.store(0x25c378,out+offsetof(Snapshot,active),1,value&255u);
                dirty(0x25c37b,4);
            }
        }
        s.set(3,frame.read(0x25c37e,stack+0x10,1),1,0);
        frame.at(0x25c382);flags.logic(group&8u,1);
        frame.at(0x25c385);
        if(!flags.zf) {
            s.set(1,frame.read(0x25c387,session+0x6e,2),2,0);
            frame.at(0x25c38b);flags.minus(r(s.memory,out+offsetof(Snapshot,first),2),value&0xffffu,2);
            frame.at(0x25c38f);
            if(!flags.zf) {
                frame.store(0x25c391,out+offsetof(Snapshot,first),2,value&0xffffu);
                dirty(0x25c395,8);
            }
        }
        frame.at(0x25c398);flags.logic(group&16u,1);
        frame.at(0x25c39b);
        if(!flags.zf) {
            s.set(5,frame.read(0x25c39d,session+0xe0,2),2,0);
            frame.at(0x25c3a4);flags.minus(r(s.memory,out+offsetof(Snapshot,last),2),session&0xffffu,2);
            frame.at(0x25c3a8);
            if(!flags.zf) {
                frame.store(0x25c3aa,out+offsetof(Snapshot,last),2,session&0xffffu);
                dirty(0x25c3ae,16);
            }
        }
        frame.pop(0x25c3b1,6);
        frame.pop(0x25c3b2,5);
        frame.pop(0x25c3b3,3);
        frame.finish(0x25c3b4,12);
    }
};
}
