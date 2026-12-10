#pragma once
#include "audio/native_tu15_sound_kernel.hpp"

namespace halo2::native_tu15_sound {
namespace source_eligibility {

constexpr std::uint32_t source_pool=0x4f2c4cu, sound_state=0x4f2c50u;
constexpr std::uint32_t effect_pool=0x52d670u, source_stride=0xbcu;

// The adapter publishes the original stack stores and passes the real source
// context to the descriptor. Eligibility never fabricates a callback result.
struct Call {
    M &memory;
    Abi &abi;
    const O &observe;
    const Services &services;

    void visit(std::uint32_t site) {
        if(services.instruction)services.instruction(site);
    }
    void push(std::uint32_t site,std::uint32_t value) {
        abi.gp[4]-=4u;
        store(memory,observe,site,abi.gp[4],value);
    }
    std::uint32_t pop() {
        const auto value=u32(memory,abi.gp[4]);
        abi.gp[4]+=4u;
        return value;
    }
    void owner(std::uint32_t site,std::uint32_t target,unsigned argument_bytes,bool tail=false) {
        if(!target || !services.required_owner)throw FormatError("Sound descriptor or class callback lacks a World owner");
        const auto stack=abi.gp[4];
        services.required_owner(memory,{site,target,tail},abi,observe);
        if(abi.gp[4]!=stack+4u+argument_bytes)throw FormatError("Sound eligibility callback returned with a different stack extent");
    }
};

inline void low8(std::uint32_t &value,std::uint32_t byte) {value=(value&0xffffff00u)|(byte&0xffu);}
inline void low16(std::uint32_t &value,std::uint32_t word) {value=(value&0xffff0000u)|(word&0xffffu);}
inline void logic_flags(Abi &abi,std::uint32_t value,unsigned width=1u) {
    Flags flags;flags.logic(value,width);abi.eflags=(abi.eflags&~0x8d5u)|flags.bits();
}
inline void compare_flags(Abi &abi,std::uint32_t lhs,std::uint32_t rhs,unsigned width=4u) {
    Flags flags;flags.minus(lhs,rhs,width);abi.eflags=(abi.eflags&~0x8d5u)|flags.bits();
}

// 127AA0 accepts one of three independent class bits. The second class word
// is read only when the first word has neither applicable bit.
inline void forced_class(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    const auto flags=u16(c.memory,ecx+8u);
    low8(edx,std::uint8_t(flags)>>1u);
    const bool required=(flags&0xau)!=0 || (u16(c.memory,ecx+10u)&0x800u)!=0;
    eax=unsigned(required);
    logic_flags(c.abi,eax);
    pop_return(c.memory,c.abi);
}

// 12AA20, with EAX holding the source datum, EDI the selected descriptor
// and one output flag byte. The original re-reads the source table after a
// rejected callback. Its sound-class lookup uses the saved definition.
inline void source_predicate(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x12aa20u,ebx);
    c.push(0x12aa21u,ebp);
    ebp=u32(c.memory,tag_instances);
    c.push(0x12aa28u,esi);
    esi=(eax&0xffffu)*source_stride;
    eax=u32(c.memory,source_pool);
    const auto row=u32(c.memory,eax+0x44u)+esi;
    edx=u32(c.memory,row+0xcu);
    ecx=row;
    ebx=u32(c.memory,ebp+((edx&0xffffu)<<4u)+8u);
    logic_flags(c.abi,edi,4u);
    low8(eax,1u);
    if(edi) {
        c.push(0x12aa5du,row+0x18u);
        eax=row+0x5cu;
        ecx=u32(c.memory,row+0x10u);
        c.push(0x12aa64u,eax);
        c.push(0x12aa65u,edx);
        c.push(0x12aa66u,ecx);
        const auto target=u32(c.memory,edi);
        c.push(0x12aa67u,0x12aa69u);
        c.owner(0x12aa67u,target,16u);
        logic_flags(c.abi,eax&0xffu);
        if(eax&0xffu)low8(eax,1u);
        else {
            edx=u32(c.memory,source_pool);
            eax=u32(c.memory,edx+0x44u);
            const auto type=u8(c.memory,eax+esi+2u);
            low8(ecx,type);
            edx=1u<<(type&31u);
            bool rejected=(edx&0x1eu)!=0;
            logic_flags(c.abi,edx&0x1eu);
            if(!rejected) {
                low16(eax,s8(c.memory,ebx+2u));
                c.push(0x12aa93u,eax);
                c.push(0x12aa94u,0x12aa99u);
                c.owner(0x12aa94u,0x228220u,4u);
                ecx=eax;
                c.push(0x12aa9bu,0x12aaa0u);
                forced_class(c);
                rejected=eax!=0;
            }
            ecx=u32(c.memory,esp+0x10u);
            const auto flags=u8(c.memory,ecx)|0x20u;
            store8(c.memory,c.observe,rejected?0x12aab9u:0x12aaa8u,ecx,flags);
            logic_flags(c.abi,flags);
            low8(eax,unsigned(!rejected));
        }
    }
    esi=c.pop();ebp=c.pop();ebx=c.pop();
    pop_return(c.memory,c.abi,4u);
}

// 12AAD0 selects the current descriptor after checking source flags and the
// signed deadline. A forced audio update is consulted only before expiry.
inline void update_source(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    eax=u32(c.memory,source_pool);
    const auto rows=u32(c.memory,eax+0x44u);
    ecx=rows+(esi&0xffffu)*source_stride;
    edx=ecx+4u;
    c.push(0x12aaebu,ebx);
    const auto flags=u8(c.memory,edx);
    low8(ebx,flags);
    low8(eax,1u);
    logic_flags(c.abi,(flags&1u)?1u:((flags>>5u)&1u));
    if(!(flags&0x21u)) {
        c.push(0x12aafbu,edi);
        edi=u32(c.memory,ecx+0x14u);
        logic_flags(c.abi,edi,4u);
        if(edi) {
            const auto callback=u32(c.memory,edi);
            logic_flags(c.abi,callback,4u);
            if(callback) {
                ebx=u32(c.memory,ecx+0x8cu);
                ecx=u32(c.memory,sound_state);
                const auto clock=u32(c.memory,ecx+0x84u);
                compare_flags(c.abi,ebx,clock);
                bool due=std::bit_cast<std::int32_t>(ebx)<std::bit_cast<std::int32_t>(clock);
                if(!due) {
                    const auto forced=u8(c.memory,ecx+0x7bu);
                    low8(ebx,forced);
                    logic_flags(c.abi,forced);
                    due=forced!=0;
                }
                if(due) {
                    c.push(0x12ab23u,edx);
                    eax=esi;
                    c.push(0x12ab26u,0x12ab2bu);
                    source_predicate(c);
                }
            }
        }
        edi=c.pop();
    }
    ebx=c.pop();
    pop_return(c.memory,c.abi);
}

// 223FB0 uses the previous descriptor of a source-backed effect. Its local
// failure flag latches the effect, without setting the live source flag byte.
inline void allow_phase_one(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x223fb0u,ecx);
    edx=u32(c.memory,u32(c.memory,effect_pool)+0x44u);
    ecx=(ecx&0xffffu)*5u;
    c.push(0x223fc3u,esi);
    esi=edx+ecx*4u;
    const auto type=s8(c.memory,esi+3u);
    ecx=type;
    low8(eax,0u);
    if(type==0) {
        low8(eax,unsigned(!(u8(c.memory,esi+4u)&0x10u)));
        logic_flags(c.abi,eax&0xffu);
    } else if(type==1u) {
        const auto flags=u8(c.memory,esi+4u);
        logic_flags(c.abi,flags&0x18u);
        if(flags&0x18u)low8(eax,1u);
        else {
            eax=u32(c.memory,esi+0xcu);
            edx=u32(c.memory,u32(c.memory,source_pool)+0x44u);
            ecx=edx+(eax&0xffffu)*source_stride+0x84u;
            c.push(0x224002u,edi);
            edi=u32(c.memory,ecx+4u);
            edx=esp+8u;
            c.push(0x22400au,edx);
            store16(c.memory,c.observe,0x22400bu,esp+0xcu,0u);
            c.push(0x224012u,0x224017u);
            source_predicate(c);
            const auto failed=(u8(c.memory,esp+8u)&0x20u)!=0;
            logic_flags(c.abi,unsigned(failed));
            edi=c.pop();
            if(failed) {
                const auto latched=u8(c.memory,esi+4u)|8u;
                store8(c.memory,c.observe,0x224024u,esi+4u,latched);
                logic_flags(c.abi,latched);
            }
        }
    } else compare_flags(c.abi,type,2u);
    esi=c.pop();ecx=c.pop();
    pop_return(c.memory,c.abi);
}

// 224590 reads the admitted location from the controller's source. A distinct
// location can request distance bounds from the original sound properties.
inline void controller_location(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x224590u,ecx);
    ecx=u32(c.memory,effect_pool);
    edx=u32(c.memory,ecx+0x44u);
    c.push(0x22459au,esi);
    esi=eax;
    eax=edx+(eax&0xffffu)*20u;
    ecx=s8(c.memory,eax+3u);
    low8(edx,ecx);
    if(ecx==0u) {
        compare_flags(c.abi,ecx,0u);
        store8(c.memory,c.observe,0x22465au,ebx+3u,0u);
        eax=u32(c.memory,eax+0xcu);
        store(c.memory,c.observe,0x224661u,ebx+4u,eax);
        store(c.memory,c.observe,0x224664u,ebx+8u,0u);
    } else if(ecx==2u) {
        eax=u32(c.memory,eax+0xcu);
        ecx=ebx;
        esi=c.pop();
        Flags flags;esp=flags.plus(esp,4u,4u);c.abi.eflags=(c.abi.eflags&~0x8d5u)|flags.bits();
        c.owner(0x2245e1u,0x18f9b0u,0u,true);
        return;
    } else if(ecx==1u) {
        const auto handle=u32(c.memory,eax+0xcu);
        ecx=u32(c.memory,source_pool);
        edx=u32(c.memory,ecx+0x44u);
        eax=edx+(handle&0xffffu)*source_stride;
        c.push(0x22460du,ebp);
        ebp=eax+0x18u;
        compare_flags(c.abi,ebx,ebp);
        store(c.memory,c.observe,0x224613u,esp+8u,eax);
        if(ebx!=ebp) {
            c.push(0x224619u,edi);
            ecx=17u;
            esi=ebp;
            edi=ebx;
            const auto stride=c.abi.eflags&0x400u?std::uint32_t(-4):4u;
            while(ecx) {
                store(c.memory,c.observe,0x224623u,edi,u32(c.memory,esi));
                esi+=stride;edi+=stride;--ecx;
            }
            const auto distance_bounds=u8(c.memory,ebx+1u)&1u;
            logic_flags(c.abi,distance_bounds);
            edi=c.pop();
            if(distance_bounds) {
                eax=u32(c.memory,eax+0xcu);
                ecx=ebp;
                c.push(0x224631u,0x224636u);
                c.owner(0x224631u,0x127ad0u,0u);
                edx=u32(c.memory,esp+8u);
                const auto flags=u8(c.memory,ebx)|4u;
                store8(c.memory,c.observe,0x22463au,ebx,flags);
                logic_flags(c.abi,flags);
                store(c.memory,c.observe,0x22463du,ebx+0x34u,c.abi.xmm[0][0]);
                eax=u32(c.memory,edx+0xcu);
                ecx=ebp;
                c.push(0x224647u,0x22464cu);
                c.owner(0x224647u,0x127b20u,0u);
                const auto overrides=u16(c.memory,ebx)|0x208u;
                store16(c.memory,c.observe,0x22464cu,ebx,overrides);
                logic_flags(c.abi,overrides,2u);
                store(c.memory,c.observe,0x224651u,ebx+0x38u,c.abi.xmm[0][0]);
            }
        }
        ebp=c.pop();
    } else compare_flags(c.abi,ecx,2u);
    esi=c.pop();ecx=c.pop();
    pop_return(c.memory,c.abi);
}

// 224400 is the installed descriptor. It accepts an active effect and
// republishes its current location through the stock controller routine.
inline void controller_descriptor(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    edx=u32(c.memory,u32(c.memory,esp+0xcu)+0x28u);
    eax=u32(c.memory,u32(c.memory,effect_pool)+0x44u);
    ecx=(edx&0xffffu)*5u;
    const auto allowed=unsigned(!(u8(c.memory,eax+ecx*4u+4u)&0x10u));
    low8(eax,allowed);
    logic_flags(c.abi,allowed);
    store8(c.memory,c.observe,0x224425u,esp+0xcu,allowed);
    if(allowed) {
        c.push(0x22442bu,ebx);
        ebx=u32(c.memory,esp+0x14u);
        eax=edx;
        c.push(0x224432u,0x224437u);
        controller_location(c);
        low8(eax,u8(c.memory,esp+0x10u));
        ebx=c.pop();
    }
    pop_return(c.memory,c.abi,16u);
}

// The attached descriptor forwards object cleanup, then clears the first
// matching impulse slot. The slot scan also runs for the detached owner.
inline void retire_attached_source(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    eax=u32(c.memory,esp+4u);
    compare_flags(c.abi,eax,0xffffffffu);
    c.push(0x18f707u,esi);
    esi=u32(c.memory,esp+0xcu);
    if(eax!=0xffffffffu) {
        ecx=u32(c.memory,esp+0x10u);
        c.push(0x18f712u,ecx);
        c.push(0x18f713u,esi);
        c.push(0x18f714u,eax);
        c.push(0x18f715u,0x18f71au);
        c.owner(0x18f715u,0x18f6b0u,12u);
    }
    eax=u32(c.memory,0x4f9b58u)+0x128u;
    for(ecx=0;ecx<16u;++ecx,eax+=0x10u) {
        const auto source=u32(c.memory,eax+8u);
        compare_flags(c.abi,source,esi);
        if(source==esi) {
            store(c.memory,c.observe,0x18f738u,eax,0xffffffffu);
            store(c.memory,c.observe,0x18f73eu,eax+8u,0xffffffffu);
            break;
        }
        compare_flags(c.abi,ecx+1u,16u);
    }
    esi=c.pop();
    pop_return(c.memory,c.abi,12u);
}

// 2244A0 forwards the saved descriptor before classifying the exit. That
// callback can replace the context, so the phase-2 request reads it again.
inline void retire_controller(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x2244a0u,ebx);
    ebx=u32(c.memory,esp+0x10u);
    compare_flags(c.abi,ebx,10u);
    if(ebx!=10u) {
        ecx=u32(c.memory,esp+0xcu);
        edx=u32(c.memory,u32(c.memory,source_pool)+0x44u);
        c.push(0x2244c8u,esi);
        esi=edx+(ecx&0xffffu)*source_stride+0x84u;
        eax=u32(c.memory,esi);
        edx=u32(c.memory,u32(c.memory,effect_pool)+0x44u);
        eax=(eax&0xffffu)*5u;
        c.push(0x2244e3u,edi);
        edi=edx+eax*4u;
        eax=u32(c.memory,esi+4u);
        logic_flags(c.abi,eax,4u);
        if(eax) {
            eax=u32(c.memory,eax+0x10u);
            logic_flags(c.abi,eax,4u);
            if(eax) {
                c.push(0x2244f5u,ebx);
                c.push(0x2244f6u,ecx);
                ecx=u32(c.memory,esp+0x18u);
                c.push(0x2244fbu,ecx);
                c.push(0x2244fcu,0x2244feu);
                c.owner(0x2244fcu,eax,12u);
            }
        }
        const auto flags=u8(c.memory,edi+4u);
        const bool natural=ebx==2u;
        const auto exit_flags=natural?flags&0xfdu:flags|2u;
        store8(c.memory,c.observe,natural?0x224509u:0x224503u,edi+4u,exit_flags);
        ecx=u32(c.memory,esi);
        edx=(ecx&0xffffu)*5u;
        eax=u32(c.memory,u32(c.memory,effect_pool)+0x44u);
        esi=eax+edx*4u;
        const auto retiring=u8(c.memory,esi+4u)|0x18u;
        store8(c.memory,c.observe,0x224521u,esi+4u,retiring);
        logic_flags(c.abi,retiring);
        c.push(0x224526u,2u);
        c.push(0x22452bu,ecx);
        c.push(0x22452cu,0x224531u);
        c.owner(0x22452cu,0x224040u,8u);
        const auto retired=u8(c.memory,esi+4u)|1u;
        store8(c.memory,c.observe,0x224531u,esi+4u,retired);
        logic_flags(c.abi,retired);
        edi=c.pop();esi=c.pop();
    }
    ebx=c.pop();
    pop_return(c.memory,c.abi,12u);
}

// The explicit-stop descriptor detaches after delivering reason 1. Future
// callbacks use the former object descriptor and an empty effect context.
inline void stop_controller(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    eax=u32(c.memory,esp+4u);
    c.push(0x224544u,esi);
    esi=u32(c.memory,esp+0xcu);
    c.push(0x224549u,1u);
    c.push(0x22454bu,esi);
    c.push(0x22454cu,eax);
    c.push(0x22454du,0x224552u);
    retire_controller(c);
    ecx=u32(c.memory,source_pool);
    eax=u32(c.memory,ecx+0x44u);
    esi=eax+(esi&0xffffu)*source_stride;
    edx=u32(c.memory,esi+0x88u);
    eax=esi+0x84u;
    store(c.memory,c.observe,0x224575u,esi+0x14u,edx);
    ecx=0;
    logic_flags(c.abi,ecx,4u);
    store(c.memory,c.observe,0x22457au,eax,0u);
    store(c.memory,c.observe,0x22457cu,eax+4u,0u);
    esi=c.pop();
    pop_return(c.memory,c.abi,8u);
}

template<void (*Run)(Call &)> void run(M &memory,Abi &abi,FP,const O &observe,const Services &services) {
    Call call{memory,abi,observe,services};Run(call);
}
} // namespace source_eligibility

inline std::span<const Kernel> source_eligibility_kernels() {
    using namespace source_eligibility;
    static constexpr Kernel entries[]{
        {0x127aa0u,run<forced_class>,{0xfbu,0u,0xffu}},
        {0x12aa20u,run<source_predicate>,{0xf8u,0u,0xffu,1u},true},
        {0x12aad0u,run<update_source>,{0xf8u,0u,0xffu,1u},true},
        {0x223fb0u,run<allow_phase_one>,{0xf8u,0u,0xffu,1u},true},
        {0x224400u,run<controller_descriptor>,{0xf8u,0u,0u,1u},true},
        {0x224590u,run<controller_location>,{0xf8u,0u,0u},true},
        {0x18f700u,run<retire_attached_source>,{0xf8u,0u,0u},true},
        {0x2244a0u,run<retire_controller>,{0xf8u,0u,0u},true},
        {0x224540u,run<stop_controller>,{0xf8u,0u,0u},true},
    };
    return entries;
}
} // namespace halo2::native_tu15_sound
