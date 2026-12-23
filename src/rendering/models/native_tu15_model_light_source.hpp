#pragma once
#include "rendering/models/native_tu15_prt_projection.hpp"
#include <utility>

namespace halo2::model_light_source_detail {
using namespace prt_projection_detail;
// Only the final caller flag operation is transported; source traversal and
// channel selection use native predicates, not per-instruction flag updates.
struct Tail {
    bool addition{};std::uint32_t left{},right{};unsigned width=4;
};
struct Channel {
    std::uint32_t eax,edx;Tail tail;
    bool loaded_simd{};__m128 z{},y{};
};
// Complete1D8C80/1D8D80: select one authored lighting channel or copy the real
// default channel. Source loads retain the asymmetric cached/interleaved order.
inline Channel channel(SourcePhysicsContactMemory& memory,std::uint32_t object,
    std::uint32_t index,std::uint32_t output,bool second,
    const SourcePhysicsContactRecordObserver& observe) {
    const auto rows=read(memory,object+0x70u);
    const auto descriptor=read(memory,rows+index*96u+0x40u);
    const auto flag=read(memory,descriptor+0x40u,1);
    const auto base=second?0x1d8d80u:0x1d8c80u;
    const auto put=[&](unsigned offset,std::uint32_t word,unsigned site){store(memory,output+offset,word,4,base+site,observe);};
    Channel out{};
    if(!flag) {
        const auto data=read(memory,descriptor+0x3cu),field=second?0x50u:0x40u;
        const auto z=read(memory,data+field+8u),y=read(memory,data+field+4u);
        out.eax=read(memory,data+field);out.edx=rows&0xffffff00u;
        out.tail={true,data,field,4};out.loaded_simd=true;out.z=scalar(z);out.y=scalar(y);
        put(0,out.eax,0x26u);put(4,y,0x28u);put(8,z,0x2du);
    } else {
        out.edx=read(memory,0x474d04u);
        out.eax=read(memory,out.edx);put(0,out.eax,0x3bu);
        out.eax=read(memory,out.edx+4u);put(4,out.eax,0x40u);
        out.edx=read(memory,out.edx+8u);put(8,out.edx,0x46u);
        out.tail={false,flag,0,1};
    }
    return out;
}
struct Source {
    std::uint32_t eax,ecx,edx,bx,stack,bp,si,di;
    __m128 first,second;Tail tail;
};
// CompleteBC200 object lighting source selection. Hierarchy walking, scenario
// ownership, defaults, and both channel transactions are native. Read the
// optional output at its original position, after primary publication.
template<class Secondary> inline void select(SourcePhysicsContactMemory& memory,Source& out,
    const SourcePhysicsContactRecordObserver& observe,Secondary secondary) {
    const auto get=[&](std::uint32_t at,unsigned width=4){return read(memory,at,width);};
    const auto put=[&](std::uint32_t at,std::uint32_t value,std::uint32_t pc){store(memory,at,value,4,pc,observe);};
    const auto push=[&](std::uint32_t word,std::uint32_t pc){out.stack-=4u;put(out.stack,word,pc);};
    const auto pop=[&]{const auto word=get(out.stack);out.stack+=4u;return word;};
    const auto finish=[&]{out.di=pop();out.si=pop();out.bx=pop();(void)pop();out.stack+=4u;};
    const auto low=[&](std::uint32_t old,std::uint32_t byte){return (old&0xffffff00u)|(byte&255u);};
    const auto signed_half=[](std::uint32_t word){return std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(word))));};
    const auto copy_channel=[&](bool second,std::uint32_t site,std::uint32_t next){
        out.eax=out.di;out.edx=out.si;push(next,site);
        const auto result=channel(memory,out.edx,out.eax,out.ecx,second,observe);
        out.eax=result.eax;out.edx=result.edx;out.tail=result.tail;
        if(result.loaded_simd){out.first=result.z;out.second=result.y;}
        (void)pop();
    };
    push(out.bx,0xbc200u);push(out.si,0xbc201u);out.edx=0xffffffffu;
    push(out.di,0xbc208u);out.di=get(0x4ecbd0u);
    if(out.eax!=0xffffffffu) {
        out.si=get(out.di+0x44u);
        do {
            out.edx=out.eax;out.eax&=65535u;out.eax*=3u;
            out.eax=get(out.si+out.eax*4u+8u);out.eax=get(out.eax+0x14u);
        } while(out.eax!=0xffffffffu);
    }
    out.eax=get(out.di+0x44u);out.edx=(out.edx&65535u)*3u;
    out.edx=get(out.eax+out.edx*4u+8u);out.eax=get(out.edx+0xb4u);
    bool selected=false;
    if(out.eax!=0xffffffffu) {
        out.eax&=65535u;out.si=out.eax*5u;
        out.eax=get(0x52be5cu);out.bx=get(out.eax+0x44u);out.si<<=5u;
        out.eax=low(out.eax,get(out.si+out.bx+0x18u,1));out.si+=out.bx;
        bool valid=std::bit_cast<std::int8_t>(std::uint8_t(out.eax))>=0;
        if(valid) {
            out.bx=get(out.si+0x74u);out.di=std::uint32_t(std::int32_t(std::bit_cast<std::int8_t>(std::uint8_t(out.eax))));
            valid=std::int32_t(out.di)<std::int32_t(out.bx);
            if(valid)out.eax=(out.eax&0xffff0000u)|(out.di&65535u);
        }
        if(!valid)out.eax=0xffffffffu;
        out.di=signed_half(out.eax);selected=out.di!=0xffffffffu;
    }
    if(selected) {
        out.bx=low(out.bx,get(out.edx+0xc1u,1));out.bx=low(out.bx,out.bx&1u);
        push(out.bp,0xbc28cu);out.bp=get(0x474d04u);
        if(out.ecx) {
            if(out.bx&255u) {
                out.edx=out.bp;out.eax=get(out.edx);put(out.ecx,out.eax,0xbc29du);
                out.eax=get(out.edx+4u);put(out.ecx+4u,out.eax,0xbc2a2u);
                out.edx=get(out.edx+8u);put(out.ecx+8u,out.edx,0xbc2a8u);
            } else copy_channel(false,0xbc2b1u,0xbc2b6u);
        }
        out.ecx=secondary(out.stack+0x14u);
        if(out.ecx) {
            if(out.bx&255u) {
                out.tail={false,out.bx&255u,0,1};
                out.eax=get(out.bp);put(out.ecx,out.eax,0xbc2c5u);
                out.edx=get(out.bp+4u);put(out.ecx+4u,out.edx,0xbc2cau);
                out.eax=get(out.bp+8u);put(out.ecx+8u,out.eax,0xbc2d0u);
            } else copy_channel(true,0xbc2deu,0xbc2e3u);
        } else out.tail={false,0,0,4};
        out.bp=pop();finish();return;
    }
    if(out.ecx) {
        out.eax=out.edx+0x88u;out.si=get(out.eax);put(out.ecx,out.si,0xbc2f6u);
        out.si=get(out.eax+4u);put(out.ecx+4u,out.si,0xbc2fbu);
        out.eax=get(out.eax+8u);put(out.ecx+8u,out.eax,0xbc301u);
    }
    out.eax=secondary(out.stack+0x10u);out.tail={false,out.eax,0,4};
    if(out.eax) {
        const auto object=out.edx;out.edx+=0x94u;out.tail={true,object,0x94u,4};
        out.ecx=get(out.edx);put(out.eax,out.ecx,0xbc314u);
        out.ecx=get(out.edx+4u);out.di=pop();put(out.eax+4u,out.ecx,0xbc31au);
        out.edx=get(out.edx+8u);out.si=pop();put(out.eax+8u,out.edx,0xbc321u);
        out.bx=pop();(void)pop();out.stack+=4u;return;
    }
    finish();
}
inline void select(SourcePhysicsContactMemory& memory,Source& out,
    const SourcePhysicsContactRecordObserver& observe) {
    select(memory,out,observe,[&](std::uint32_t at){return read(memory,at);});
}
template<class State>void publish_tail(State& state,const Tail& tail) {
    if(tail.addition)state.flags.plus(tail.left,tail.right,tail.width);
    else state.flags.logic(tail.left,tail.width);
}
struct ColorChannel {
    std::uint32_t value,next_component,first_component,saved_bx,count,index;
    bool accepted,negative;
};

inline std::uint32_t color_channel_half_count(std::uint32_t byte_extent) {
    return static_cast<std::uint32_t>((std::uint64_t(0xaaaaaaabu) * byte_extent) >> 35u);
}

// CompleteBCD80 secondary RGB-row selection. The authored signed16 byte count
// retains the original unsigned reciprocal quotient, including negative raw
// header words. Successful copies interleave reads/stores for overlapping views.
inline ColorChannel color_channel(SourcePhysicsContactMemory& memory,std::uint32_t handle,
    std::uint32_t output,std::uint32_t index,std::uint32_t stack,std::uint32_t saved_bx,
    const auto& observe) {
    const auto pool=read(memory,0x4ecbd0u);const auto rows=read(memory,pool+0x44u);
    const auto object=read(memory,rows+(handle&65535u)*12u+8u);
    const auto displacement=signed_word(memory,object+0x126u);
    const auto bytes=signed_word(memory,object+0x124u);
    const auto source=object+displacement;
    const auto count=color_channel_half_count(bytes)>>1u;
    store(memory,stack-4u,saved_bx,4,0xbcdb4u,observe);
    const bool negative=std::bit_cast<std::int32_t>(index)<0;
    const bool accepted=!negative&&std::bit_cast<std::int32_t>(index)<std::bit_cast<std::int32_t>(count);
    ColorChannel result{count&0xffffff00u,source,0,0,count,index,accepted,negative};
    if(accepted) {
        const auto row=source+(count+index)*12u;
        result.first_component=read(memory,row);store(memory,output,result.first_component,4,0xbcdcbu,observe);
        result.value=read(memory,row+4u);store(memory,output+4u,result.value,4,0xbcdd0u,observe);
        result.next_component=read(memory,row+8u);store(memory,output+8u,result.next_component,4,0xbcdd6u,observe);
        result.value=(result.value&0xffffff00u)|1u;
    }
    result.saved_bx=read(memory,stack-4u);return result;
}

// The draw provider can stop at any load or store. Update the live ABI before
// each access and keep the real saved EBX slot available to aliased RGB rows.
template<class State> void color_channel_with_live_frame(State& state) {
    auto& gp=state.gp;
    auto& flags=state.flags;
    auto& memory=state.memory;
    gp[1]=read(memory,0x4ecbd0u);
    gp[2]=read(memory,gp[1]+0x44u);
    gp[0]=flags.logic(gp[0]&65535u,4)*3u;
    gp[0]=read(memory,gp[2]+gp[0]*4u+8u);
    gp[1]=signed_word(memory,gp[0]+0x126u);
    gp[2]=signed_word(memory,gp[0]+0x124u);
    gp[1]=flags.plus(gp[1],gp[0],4);
    // The high product shifted by three is nonnegative. CDQ supplies zero
    // and SUB publishes the flags that are visible at the saved-register push.
    const auto half_count=color_channel_half_count(gp[2]);
    gp[2]=0;
    gp[0]=flags.minus(half_count,gp[2],4);
    state.push(0xbcdb4u,gp[3]);
    gp[3]&=0xffffff00u;
    gp[0]=flags.right(gp[0],1u,4,true);

    flags.logic(gp[7],4);
    bool found=flags.sf==flags.of;
    if(found) {
        flags.minus(gp[7],gp[0],4);
        found=flags.sf!=flags.of;
    }
    if(found) {
        gp[0]=flags.plus(gp[0],gp[7],4)*3u;
        gp[1]+=gp[0]*4u;
        gp[2]=read(memory,gp[1]);
        store(memory,gp[6],gp[2],4,0xbcdcbu,state.observe);
        gp[0]=read(memory,gp[1]+4u);
        store(memory,gp[6]+4u,gp[0],4,0xbcdd0u,state.observe);
        gp[1]=read(memory,gp[1]+8u);
        store(memory,gp[6]+8u,gp[1],4,0xbcdd6u,state.observe);
    }
    state.set(0,unsigned(found),1,0);
    gp[3]=state.pop();
    state.pop();
}

// A standalone 1D8C80 / 1D8D80 may return to a stopped caller at any
// load or store. Publish each completed instruction's register effects
// before the next access. Keep BC200's private channel transaction separate.
template<class State> void channel_with_live_frame(State& state,bool second) {
    auto& gp=state.gp;
    auto& flags=state.flags;
    auto& memory=state.memory;
    const auto entry=second?0x1d8d80u:0x1d8c80u;
    const auto put=[&](unsigned offset,std::uint32_t word,unsigned site){
        store(memory,gp[1]+offset,word,4,entry+site,state.observe);
    };
    gp[2]=read(memory,gp[2]+0x70u);
    gp[0]=flags.shift(gp[0]*3u,5,4);
    gp[0]=read(memory,gp[2]+gp[0]+0x40u);
    const auto flag=read(memory,gp[0]+0x40u,1);
    gp[2]=(gp[2]&0xffffff00u)|flag;
    flags.logic(flag,1);
    if(!flag) {
        const auto field=second?0x50u:0x40u;
        gp[0]=read(memory,gp[0]+0x3cu);
        const auto z=read(memory,gp[0]+field+8u);state.xmm[0]=scalar(z);
        const auto y=read(memory,gp[0]+field+4u);state.xmm[1]=scalar(y);
        gp[0]=flags.plus(gp[0],field,4);
        gp[0]=read(memory,gp[0]);
        put(0,gp[0],0x26u);put(4,y,0x28u);put(8,z,0x2du);
    } else {
        gp[2]=read(memory,0x474d04u);
        gp[0]=read(memory,gp[2]);put(0,gp[0],0x3bu);
        gp[0]=read(memory,gp[2]+4u);put(4,gp[0],0x40u);
        gp[2]=read(memory,gp[2]+8u);put(8,gp[2],0x46u);
    }
    state.pop();
}

template<class State,class Secondary>void bridge(State& state,std::uint32_t entry,Secondary secondary) {
    if(entry==0xbcd80u) {
        color_channel_with_live_frame(state);
        return;
    }
    if(entry!=0xbc200u) {
        channel_with_live_frame(state,entry==0x1d8d80u);
        return;
    }
    Source out{state.gp[0],state.gp[1],state.gp[2],state.gp[3],state.gp[4],state.gp[5],state.gp[6],state.gp[7],
        state.xmm[0],state.xmm[1],{}};
    select(state.memory,out,state.observe,secondary);
    state.gp={out.eax,out.ecx,out.edx,out.bx,out.stack,out.bp,out.si,out.di};
    state.xmm[0]=out.first;state.xmm[1]=out.second;publish_tail(state,out.tail);
}
template<class State>void bridge(State& state,std::uint32_t entry) {
    if constexpr(requires {state.initial_channel;}) {
        if(entry==0xbc200u && state.initial_channel) {
            const auto *input=std::exchange(state.initial_channel,nullptr);
            bridge(state,entry,[input](std::uint32_t){return input->consume();});
            return;
        }
    }
    // Other callers may alias their primary output and the late stack word.
    bridge(state,entry,[&](std::uint32_t at){return read(state.memory,at);});
}
}
