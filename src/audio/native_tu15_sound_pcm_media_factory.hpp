#pragma once

#include "audio/native_tu15_sound_pcm_media_release.hpp"
#include "halo2/physics_platform_locks.hpp"

namespace halo2::native_tu15_sound {
namespace pcm_media_factory {
using source_eligibility::Call;
using source_eligibility::compare_flags;
using source_eligibility::logic_flags;
using source_eligibility::low16;
using pcm_media_release::media_vtable;

constexpr std::uint32_t slot_pointer=0x51df3cu,slot_in_use=0x51df40u;
constexpr std::uint32_t open_failed=0x80004005u;

// The factory and destructor use the slot reserved by 12EB50. Match only
// their actual tagged frames, leaving all ordinary heap requests to the heap.
inline bool try_slot(SourceRuntimeMemory &bank,M &m,const SourcePhysicsContactRuntimeCall &call,
    Abi &a,const O &observe) {
    const bool allocate=call.instruction==0x391ebeu && call.target==0x12280u;
    if(!allocate && (call.instruction!=0x391b20u || call.target!=0x122c0u))return false;
    const auto sp=a.gp[4];
    if(&bank!=&m || call.tail || u32(m,sp)!=call.instruction+5u ||
        u32(m,sp+8u)!=(allocate?0x6482a001u:0x6482a000u))
        throw FormatError("PCM callback media allocation frame differs");
    const auto slot=u32(m,slot_pointer),arg=u32(m,sp+4u);
    if(allocate) {
        if(arg!=0xccu)throw FormatError("PCM callback media allocation extent differs");
        a.gp[2]=slot;
        store8(m,observe,0x12ebbcu,slot_in_use,1u);
        if(!slot)throw FormatError("PCM callback media backing was not reserved by sound startup");
        bank.validate_mutable_view(slot,arg);
        store(m,observe,0x12ebc4u,sp-4u,a.gp[7]);
        // The factory's tag has bit 30 set, so 12EBA0 zeroes all 51 words.
        for(unsigned offset=0;offset<arg;offset+=4u)store(m,observe,0x12ebceu,slot+offset,0u);
        a.gp[1]=0u;
        a.gp[0]=slot;
        logic_flags(a,0u,4u);
    } else {
        if(arg!=slot || !slot)return false;
        logic_flags(a,0u,4u);
        store8(m,observe,0x122f0u,slot_in_use,0u);
        a.gp[0]=slot;
    }
    pop_return(m,a,8u);
    return true;
}

// Bind the SDK's per-object lock to the existing World synchronization owner.
inline bool try_lock(SourceRuntimeMemory &bank,M &m,const SourcePhysicsContactRuntimeCall &call,
    Abi &a,PhysicsPlatformLocks &locks,const PhysicsPlatformLockServices &services) {
    std::uint32_t slot{},target{};
    switch(call.instruction) {
    case 0x391e77u:slot=0x41b6dcu;target=0x80000123u;break;
    case 0x3914f2u:case 0x391c4au:case 0x391b63u:slot=0x41b680u;target=0x80000115u;break;
    case 0x39156cu:case 0x3915d4u:case 0x391ccfu:case 0x391b7bu:case 0x391bc6u:
        slot=0x41b67cu;target=0x80000126u;break;
    default:return false;
    }
    const auto sp=a.gp[4];
    if(&bank!=&m || call.tail || call.target!=target || u32(m,slot)!=target ||
        u32(m,sp)!=call.instruction+6u)
        throw FormatError("PCM callback media lock frame differs");
    const auto object=u32(m,slot_pointer),section=u32(m,sp+4u);
    if(!object || u8(m,slot_in_use)!=1u || section!=object+0x7cu ||
        u32(m,object)!=media_vtable)
        throw FormatError("PCM callback media lock lost its reserved object");
    bank.validate_mutable_view(section,28u);
    if(target==0x80000123u)locks.initialize(m,section);
    else if(target==0x80000115u)locks.enter(m,section,services);
    else locks.leave(m,section,services);
    a.gp[4]+=8u;
    return true;
}

inline void construct(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    eax=0;
    c.push(0x391df1u,esi);
    esi=ecx;
    store(c.memory,c.observe,0x391df4u,esi+0x60u,0xffffffffu);
    c.push(0x391df8u,edi);
    constexpr std::array fields{
        std::array{0x391df9u,0x38u},std::array{0x391dfcu,0xa8u},std::array{0x391e02u,0x3cu},
        std::array{0x391e05u,0xc4u},std::array{0x391e0bu,0xbcu},std::array{0x391e11u,0x9cu},
        std::array{0x391e17u,0xa0u},std::array{0x391e1du,0x40u},std::array{0x391e20u,0x44u},
        std::array{0x391e23u,0x48u},std::array{0x391e26u,0x4cu},std::array{0x391e29u,0x98u},
        std::array{0x391e2fu,0x5cu},std::array{0x391e32u,0x78u},std::array{0x391e35u,8u},
        std::array{0x391e38u,0x50u},std::array{0x391e3bu,0x54u},std::array{0x391e3eu,0x58u}};
    for(const auto [pc,offset]:fields)store(c.memory,c.observe,pc,esi+offset,eax);
    store(c.memory,c.observe,0x391e41u,esi,media_vtable);
    store(c.memory,c.observe,0x391e49u,esi+0xc8u,1000u);
    ecx=1;
    Flags inc;
    inc.increment(0u,4u,false);
    c.abi.eflags=(c.abi.eflags&~0x8d5u)|inc.bits();
    store(c.memory,c.observe,0x391e54u,esi+4u,ecx);
    store(c.memory,c.observe,0x391e57u,esi+0xc0u,ecx);
    store(c.memory,c.observe,0x391e60u,esi+0x34u,eax);
    store(c.memory,c.observe,0x391e62u,esi+0x34u,eax);
    c.push(0x391e63u,10u);
    ecx=c.pop();
    for(unsigned offset=0xcu;ecx;offset+=4u,--ecx)store(c.memory,c.observe,0x391e69u,esi+offset,eax);
    for(unsigned i=0;i<5u;++i)store(c.memory,c.observe,0x391e6eu+i,esi+0x64u+i*4u,eax);
    edi=esi+0x78u;
    eax=esi+0x7cu;
    c.push(0x391e76u,eax);
    c.push(0x391e77u,0x391e7du);
    c.owner(0x391e77u,u32(c.memory,0x41b6dcu),4u);
    eax=esi+0xb4u;
    store(c.memory,c.observe,0x391e83u,esi+0xb8u,eax);
    store(c.memory,c.observe,0x391e89u,eax,eax);
    edi=c.pop();eax=esi;esi=c.pop();
    pop_return(c.memory,c.abi);
}

inline void add_reference(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x391a8cu,ebp);
    ebp=esp;
    eax=u32(c.memory,ebp+8u)+0x9cu;
    store(c.memory,c.observe,0x391a97u,ebp+8u,eax);
    ecx=u32(c.memory,ebp+8u);
    const auto count=u32(c.memory,ecx);
    eax=count+1u;
    store(c.memory,c.observe,0x391aa2u,ecx,eax);
    Flags flags;
    flags.cf=eax==0u;
    flags.increment(count,4u,false);
    c.abi.eflags=(c.abi.eflags&~0x8d5u)|flags.bits();
    ebp=c.pop();
    pop_return(c.memory,c.abi,4u);
}

inline void sample_rate(Call &c) {
    constexpr std::array rates{48000u,44100u,32000u,22050u,16000u,11025u,8000u};
    const auto index=argument(c.memory,c.abi,0u);
    c.abi.gp[0]=index<rates.size()?rates[index]:0u;
    logic_flags(c.abi,0,4u);
    pop_return(c.memory,c.abi,4u);
}

inline void wave_format(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x391cdfu,esi);
    esi=u32(c.memory,esp+0xcu);
    c.push(0x391ce4u,edi);
    edi=u32(c.memory,esp+0xcu);
    store16(c.memory,c.observe,0x391ce9u,esi,1u);
    c.push(0x391ceeu,u32(c.memory,edi+0x10u));
    ecx=edi;
    c.push(0x391cf3u,0x391cf8u);
    sample_rate(c);
    store(c.memory,c.observe,0x391cf8u,esi+4u,eax);
    low16(eax,u16(c.memory,edi+0x14u));
    store16(c.memory,c.observe,0x391cffu,esi+0x10u,0u);
    store16(c.memory,c.observe,0x391d04u,esi+2u,eax);
    low16(eax,eax<<1u);
    store16(c.memory,c.observe,0x391d0bu,esi+0xcu,eax);
    eax=(eax&0xffffu)*u32(c.memory,esi+4u);
    store(c.memory,c.observe,0x391d16u,esi+8u,eax);
    edi=c.pop();
    store16(c.memory,c.observe,0x391d1au,esi+0xeu,16u);
    eax=0;
    logic_flags(c.abi,eax,4u);
    esi=c.pop();
    pop_return(c.memory,c.abi,8u);
}

inline void open_decoder(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x3914dau,ebp);ebp=esp;
    c.push(0x3914ddu,ecx);c.push(0x3914deu,ebx);c.push(0x3914dfu,esi);
    esi=u32(c.memory,ebp+8u);
    c.push(0x3914e3u,edi);
    ecx=esi;
    c.push(0x3914e6u,0x3914ebu);
    pcm_media_release::wait_for_submitted_packets(c);
    ebx=esi+0x7cu;
    c.push(0x3914eeu,ebx);
    store(c.memory,c.observe,0x3914efu,ebp-4u,ebx);
    c.push(0x3914f2u,0x3914f8u);
    c.owner(0x3914f2u,u32(c.memory,0x41b680u),4u);
    edi=0;
    const auto callback=u32(c.memory,esi+0x48u);
    compare_flags(c.abi,callback,edi);
    store(c.memory,c.observe,0x3914fdu,esi+0x40u,edi);
    store(c.memory,c.observe,0x391500u,esi+0x44u,edi);
    bool ready=callback!=0;
    if(!ready) {
        c.push(0x391509u,edi);c.push(0x39150au,edi);c.push(0x39150bu,edi);
        c.push(0x39150cu,u32(c.memory,esi+0x60u));
        c.push(0x39150fu,0x391514u);
        c.owner(0x39150fu,0x2dc378u,16u);
        ecx=esi+0x64u;
        eax=u32(c.memory,esi+0xc4u)?ecx:0u;
        logic_flags(c.abi,eax,4u);
        c.push(0x391523u,eax);
        eax=ebp+8u;
        c.push(0x391527u,eax);
        c.push(0x391528u,u32(c.memory,esi+0xa4u));
        store(c.memory,c.observe,0x39152eu,esi+0x6cu,edi);
        c.push(0x391531u,u32(c.memory,esi+0x38u));
        store(c.memory,c.observe,0x391534u,esi+0x70u,edi);
        c.push(0x391537u,u32(c.memory,esi+0x60u));
        c.push(0x39153au,0x39153fu);
        c.owner(0x39153au,0x2dc131u,20u);
        ready=eax!=0;
        const auto asynchronous=u32(c.memory,esi+0xc4u);
        compare_flags(c.abi,asynchronous,edi);
        if(asynchronous) {
            c.push(0x391555u,1u);
            eax=ebp+8u;
            c.push(0x39155au,eax);
            eax=esi+0x64u;
            c.push(0x39155eu,eax);
            c.push(0x39155fu,u32(c.memory,esi+0x60u));
            c.push(0x391562u,0x391567u);
            c.owner(0x391562u,0x2dbc9bu,16u);
            logic_flags(c.abi,eax,4u);
            ready=eax!=0;
        }
    }
    if(ready) {
        c.push(0x391593u,esi);ebx=esi+0x34u;
        c.push(0x391597u,ebx);
        c.push(0x391598u,0x39159du);
        c.owner(0x391598u,0x3921beu,8u);
        logic_flags(c.abi,eax,4u);
        if(!eax) {
            c.push(0x3915a8u,u32(c.memory,ebx));
            c.push(0x3915aau,0x3915afu);
            c.owner(0x3915aau,0x392b89u,4u);
            logic_flags(c.abi,eax,4u);
            if(!eax) {
                eax=esi+0xcu;
                c.push(0x3915b6u,eax);c.push(0x3915b7u,u32(c.memory,ebx));
                c.push(0x3915b9u,0x3915beu);
                c.owner(0x3915b9u,0x39220au,8u);
                logic_flags(c.abi,eax,4u);
                if(!eax) {
                    const auto file_type=u32(c.memory,esi+0x28u);
                    compare_flags(c.abi,file_type,edi);
                    if(!file_type)store(c.memory,c.observe,0x3915c7u,esi+0xc0u,1u);
                    else edi=open_failed;
                } else edi=open_failed;
            } else edi=open_failed;
        } else edi=open_failed;
        c.push(0x3915d1u,u32(c.memory,ebp-4u));
        c.push(0x3915d4u,0x3915dau);
        c.owner(0x3915d4u,u32(c.memory,0x41b67cu),4u);
        eax=edi;
    } else {
        c.push(0x39156bu,ebx);
        c.push(0x39156cu,0x391572u);
        c.owner(0x39156cu,u32(c.memory,0x41b67cu),4u);
        c.push(0x391572u,0x391577u);
        c.owner(0x391572u,0x2dbc2eu,0u);
        logic_flags(c.abi,eax,4u);
        const bool win32=std::bit_cast<std::int32_t>(eax)>0;
        c.push(win32?0x391582u:0x39157bu,win32?0x391587u:0x391580u);
        c.owner(win32?0x391582u:0x39157bu,0x2dbc2eu,0u);
        if(win32) {
            eax=(eax&0xffffu)|0x80070000u;
            logic_flags(c.abi,eax,4u);
        }
    }
    edi=c.pop();esi=c.pop();ebx=c.pop();esp=ebp;ebp=c.pop();
    pop_return(c.memory,c.abi,4u);
}

inline void initialize(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x391d26u,ebp);ebp=esp;
    eax=u32(c.memory,ebp+0x10u);
    c.push(0x391d2cu,esi);esi=ecx;
    store(c.memory,c.observe,0x391d2fu,esi+0xc4u,0);
    store(c.memory,c.observe,0x391d36u,esi+0xa4u,0);
    logic_flags(c.abi,0,4u);
    store(c.memory,c.observe,0x391d3du,esi+0xc8u,eax);
    eax=u32(c.memory,ebp+8u);
    store(c.memory,c.observe,0x391d46u,esi+0x48u,eax);
    eax=u32(c.memory,ebp+0xcu);
    store(c.memory,c.observe,0x391d4cu,esi+0x4cu,eax);
    eax=esi+0xacu;
    store(c.memory,c.observe,0x391d55u,esi+0xb0u,eax);
    store(c.memory,c.observe,0x391d5bu,eax,eax);
    eax=esi+0xb4u;
    c.push(0x391d63u,edi);
    store(c.memory,c.observe,0x391d64u,esi+0xb8u,eax);
    store(c.memory,c.observe,0x391d6au,eax,eax);
    eax=u32(c.memory,esi);
    c.push(0x391d6eu,esi);
    c.push(0x391d6fu,0x391d71u);
    c.owner(0x391d6fu,u32(c.memory,eax),4u);
    eax=u32(c.memory,esi);
    c.push(0x391d73u,esi);
    c.push(0x391d74u,0x391d77u);
    c.owner(0x391d74u,u32(c.memory,eax+0x18u),4u);
    edi=eax;
    logic_flags(c.abi,edi,4u);
    if(std::bit_cast<std::int32_t>(edi)>=0) {
        const auto output=u32(c.memory,ebp+0x14u);
        compare_flags(c.abi,output,0u);
        if(output) {
            c.push(0x391d83u,output);
            c.push(0x391d86u,esi);
            c.push(0x391d87u,0x391d8cu);
            wave_format(c);
        }
    }
    eax=edi;
    edi=c.pop();esi=c.pop();ebp=c.pop();
    pop_return(c.memory,c.abi,16u);
}

inline void factory(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x391e90u,ebp);ebp=esp;
    const auto timeout=u32(c.memory,ebp+0x10u);
    compare_flags(c.abi,timeout,0u);
    if(!timeout)store(c.memory,c.observe,0x391e99u,ebp+0x10u,1000u);
    const auto callback=u32(c.memory,ebp+8u);
    compare_flags(c.abi,callback,0u);
    if(!callback) {
        eax=u32(c.memory,ebp+0x18u);
        store(c.memory,c.observe,0x391ea9u,eax,0u);
        logic_flags(c.abi,0u,4u);
        eax=open_failed;
    } else {
        c.push(0x391eb3u,esi);
        c.push(0x391eb4u,0x6482a001u);
        c.push(0x391eb9u,0xccu);
        c.push(0x391ebeu,0x391ec3u);
        c.owner(0x391ebeu,0x12280u,8u);
        logic_flags(c.abi,eax,4u);
        if(eax) {
            ecx=eax;
            c.push(0x391ec9u,0x391eceu);
            construct(c);
            esi=eax;
        } else esi=0;
        logic_flags(c.abi,esi,4u);
        if(esi) {
            c.push(0x391edfu,edi);
            c.push(0x391ee0u,u32(c.memory,ebp+0x14u));
            ecx=esi;
            c.push(0x391ee5u,u32(c.memory,ebp+0x10u));
            c.push(0x391ee8u,u32(c.memory,ebp+0xcu));
            c.push(0x391eebu,u32(c.memory,ebp+8u));
            c.push(0x391eeeu,0x391ef3u);
            initialize(c);
            edi=eax;
            logic_flags(c.abi,edi,4u);
            eax=u32(c.memory,ebp+0x18u);
            if(std::bit_cast<std::int32_t>(edi)>=0)store(c.memory,c.observe,0x391efcu,eax,esi);
            else {
                store(c.memory,c.observe,0x391f00u,eax,0u);
                logic_flags(c.abi,0u,4u);
                eax=u32(c.memory,esi);
                c.push(0x391f05u,esi);
                c.push(0x391f06u,0x391f09u);
                c.owner(0x391f06u,u32(c.memory,eax+4u),4u);
            }
            eax=edi;
            edi=c.pop();
        } else eax=0x8007000eu;
        esi=c.pop();
    }
    ebp=c.pop();
    pop_return(c.memory,c.abi,20u);
}

inline void factory_wrapper(Call &c) {
    c.push(0x391f11u,c.abi.gp[5]);
    c.abi.gp[5]=c.abi.gp[4];
    c.abi.gp[5]=c.pop();
    factory(c);
}

// The PCM codec's attach method replaces the previous media object before
// accounting for the new queue entry and requesting its callback decoder.
inline void attach_codec(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    Flags flags;
    esp=flags.minus(esp,0x14u,4u);
    c.abi.eflags=(c.abi.eflags&~0x8d5u)|flags.bits();
    c.push(0x2b7f53u,edi);edi=ecx;
    c.push(0x2b7f56u,0x2b7f5bu);
    c.owner(0x2b7f56u,0x2b7e80u,0u);
    ecx=u32(c.memory,esp+0x1cu);
    const auto prior=u8(c.memory,ecx+2u);
    const auto updated=(prior&0xc7u)|((prior+8u)&0x38u);
    source_eligibility::low8(edx,updated);
    logic_flags(c.abi,updated);
    eax=edi+8u;
    c.push(0x2b7f7au,eax);
    store8(c.memory,c.observe,0x2b7f7bu,ecx+2u,edx);
    ecx=esp+8u;
    c.push(0x2b7f82u,ecx);c.push(0x2b7f83u,1u);c.push(0x2b7f85u,edi);c.push(0x2b7f86u,0x2b81a0u);
    c.push(0x2b7f8bu,0x2b7f90u);
    c.owner(0x2b7f8bu,0x391f11u,20u);
    edi=c.pop();
    esp=flags.plus(esp,0x14u,4u);
    c.abi.eflags=(c.abi.eflags&~0x8d5u)|flags.bits();
    pop_return(c.memory,c.abi,4u);
}

// The decoder fetches a window of bytes from the current queued chunk. The
// cache owner supplies the data address and its temporary reference.
inline void read_chunk(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    eax=u32(c.memory,eax+4u);
    const auto shifted=std::uint8_t(u8(c.memory,eax+2u)<<2u);
    source_eligibility::low8(ecx,shifted);
    edx=std::uint32_t(std::int32_t(std::bit_cast<std::int8_t>(shifted))>>5);
    c.push(0x2b812fu,esi);
    esi=u32(c.memory,eax+edx*4u+0x18u);
    edx=esi;
    c.push(0x2b8136u,0x2b813bu);
    c.owner(0x2b8136u,0x21f360u,0u);
    const auto size=u32(c.memory,esi+4u)&0x3fffffffu;
    eax=edi<=size?eax+edi:0u;
    edx=u32(c.memory,esp+8u);
    ecx=u32(c.memory,0x50ebdcu);
    store(c.memory,c.observe,0x2b8158u,edx,eax);
    eax=(u32(c.memory,esi+8u)&0xffffu)*16u;
    edx=u32(c.memory,ecx+0x44u);
    const auto references=u8(c.memory,eax+edx+5u);
    eax+=edx;
    if(references)store8(c.memory,c.observe,0x2b8174u,eax+5u,references-1u);
    eax=(u32(c.memory,esi+4u)&0x3fffffffu)-edi;
    ecx=std::min(eax,ebx);
    logic_flags(c.abi,ecx,4u);
    esi=c.pop();
    if(ecx)compare_flags(c.abi,eax,ebx);
    else logic_flags(c.abi,0,4u);
    eax=ecx;
    pop_return(c.memory,c.abi,4u);
}

inline void read_chunk_callback(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    eax=u32(c.memory,esp+0x10u);
    c.push(0x2b81a4u,ebx);ebx=u32(c.memory,esp+0x10u);
    c.push(0x2b81a9u,edi);edi=u32(c.memory,esp+0x10u);
    c.push(0x2b81aeu,eax);eax=u32(c.memory,esp+0x10u);
    c.push(0x2b81b3u,0x2b81b8u);
    read_chunk(c);
    edi=c.pop();ebx=c.pop();
    pop_return(c.memory,c.abi,16u);
}
} // namespace pcm_media_factory

inline std::span<const Kernel> pcm_media_factory_kernels() {
    using namespace pcm_media_factory;
    using source_eligibility::run;
    static constexpr Kernel entries[]{
        {0x2b7f50u,run<attach_codec>,{0xf9u,0u,0u},true},
        {0x2b8120u,run<read_chunk>,{0xfbu,0u,0u},true},
        {0x2b81a0u,run<read_chunk_callback>,{0xfbu,0u,0u},true},
        {0x3914dau,run<open_decoder>,{0xf9u,0u,0u},true},
        {0x391928u,run<sample_rate>},
        {0x391a8cu,run<add_reference>},
        {0x391cdfu,run<wave_format>},
        {0x391d26u,run<initialize>,{0xf9u,0u,0u},true},
        {0x391defu,run<construct>,{0xf9u,0u,0u},true},
        {0x391e90u,run<factory>,{0xf9u,0u,0u},true},
        {0x391f11u,run<factory_wrapper>,{0xf9u,0u,0u},true},
    };
    return entries;
}
} // namespace halo2::native_tu15_sound
