#pragma once

#include "audio/native_tu15_sound_source_stop.hpp"

namespace halo2::native_tu15_sound {
namespace sdk_stop {
using source_eligibility::Call;
using source_eligibility::compare_flags;
using source_eligibility::logic_flags;
using source_eligibility::low8;
using source_eligibility::low16;
using source_stop::acquire_sdk_exclusion;
using source_stop::release_sdk_exclusion;

constexpr std::uint32_t sdk_disabled=0x390becu,failed=0x80004005u;

// 38A154's public control modes. The queued restart and retained device
// flag commits stay with their actual worker/voice owners.
inline void control_voice(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    const auto mode=eax=u32(c.memory,esp+4u);
    logic_flags(c.abi,mode,4u);
    c.push(0x38a15au,esi);
    esi=ecx;
    const auto flags_address=esi+0x12u;
    if(mode==0u) {
        c.push(0x38a15fu,edi);
        edi=flags_address;
        const auto pending=u8(c.memory,edi)&0x20u;
        logic_flags(c.abi,pending);
        if(pending) {
            low16(eax,u16(c.memory,edi)&0xffdfu);
            logic_flags(c.abi,eax&0xffffu,2u);
            store16(c.memory,c.observe,0x38a16fu,edi,eax);
            c.push(0x38a172u,0x38a177u);
            c.owner(0x38a172u,0x389dceu,0u);
        }
        eax=u16(c.memory,edi)&0xffbbu;
        logic_flags(c.abi,eax,4u);
        c.push(0x38a17du,eax);
        ecx=esi;
        c.push(0x38a180u,0x38a185u);
        c.owner(0x38a180u,0x38b2dau,4u);
        edi=c.pop();
    } else if(mode<=3u) {
        if(mode==3u) {
            low8(eax,u8(c.memory,flags_address)&3u);
            compare_flags(c.abi,eax,3u,1u);
            if(eax!=3u) {
                const auto requested=u16(c.memory,flags_address)|0x20u;
                store16(c.memory,c.observe,0x38a1d1u,flags_address,requested);
                eax=0;
                logic_flags(c.abi,eax,4u);
                esi=c.pop();
                pop_return(c.memory,c.abi,4u);
                return;
            }
        }
        const auto flags=u16(c.memory,flags_address);
        if(mode==1u)eax=(flags&0xffbfu)|4u;
        if(mode==2u)eax=(flags&0xfffbu)|0x40u;
        if(mode==3u)eax=flags&0xffbbu;
        logic_flags(c.abi,eax,4u);
        c.push(0x38a1bfu,eax);
        ecx=esi;
        c.push(0x38a1c2u,0x38a1c7u);
        c.owner(0x38a1c2u,0x38b2dau,4u);
    } else {
        compare_flags(c.abi,mode,3u);
        eax=failed;
    }
    esi=c.pop();
    pop_return(c.memory,c.abi,4u);
}

// The short 383D70/383D92 exclusion pair borrows the device worker only if
// the caller's original execution level is below 2.
inline void enter_device_scope(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    Flags flags;
    c.visit(0x383d70u);c.push(0x383d70u,esi);
    c.visit(0x383d71u);esi=ecx;
    c.visit(0x383d73u);eax=u8(c.memory,c.abi.fs_base+0x24u);
    c.visit(0x383d7bu);low8(ecx,2u);
    c.visit(0x383d7du);compare_flags(c.abi,eax,ecx,1u);
    c.visit(0x383d7fu);flags.load(c.abi.eflags);eax=flags.borrow(eax,eax,4u);
    c.abi.eflags=(c.abi.eflags&~0x8d5u)|flags.bits();
    c.visit(0x383d81u);eax=flags.minus(0u,eax,4u);
    c.abi.eflags=(c.abi.eflags&~0x8d5u)|flags.bits();
    c.visit(0x383d83u);
    store(c.memory,c.observe,0x383d83u,esi+4u,eax);
    c.visit(0x383d86u);
    if(eax) {
        c.visit(0x383d88u);
        const auto target=u32(c.memory,0x41b7acu);
        c.push(0x383d88u,0x383d8eu);
        c.owner(0x383d88u,target,0u);
        c.visit(0x383d8eu);
        store8(c.memory,c.observe,0x383d8eu,esi,eax);
    }
    c.visit(0x383d90u);esi=c.pop();
    c.visit(0x383d91u);pop_return(c.memory,c.abi);
}

inline void leave_device_scope(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.visit(0x383d92u);c.push(0x383d92u,esi);
    c.visit(0x383d93u);esi=ecx;
    c.visit(0x383d95u);const auto owned=u32(c.memory,esi+4u);compare_flags(c.abi,owned,0u);
    c.visit(0x383d99u);
    if(owned) {
        c.visit(0x383d9bu);low8(ecx,u8(c.memory,esi));
        c.visit(0x383d9du);
        const auto target=u32(c.memory,0x41b6fcu);
        c.push(0x383d9du,0x383da3u);
        c.owner(0x383d9du,target,0u);
        c.visit(0x383da3u);logic_flags(c.abi,0u,4u);
        store(c.memory,c.observe,0x383da3u,esi+4u,0u);
    }
    c.visit(0x383da7u);esi=c.pop();
    c.visit(0x383da8u);pop_return(c.memory,c.abi);
}

// Immediate FlushEx updates the source envelope selector before invoking
// the worker. Its separate notification uses the current voice vtable.
inline void flush_voice(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x3895ffu,ebp);
    ebp=esp;
    c.push(0x389602u,ecx);
    c.push(0x389603u,ecx);
    c.push(0x389604u,esi);
    c.push(0x389605u,edi);
    esi=ecx;edi=0;
    ecx=ebp-8u;
    store(c.memory,c.observe,0x38960du,ebp-4u,0u);
    c.push(0x389610u,0x389615u);
    enter_device_scope(c);
    const auto state=u8(c.memory,esi+0x12u)&3u;
    low8(eax,state);
    compare_flags(c.abi,state,3u,1u);
    if(state==3u) {
        const auto flags=u8(c.memory,ebp+8u);
        if(flags&6u) {
            const auto previous=u16(c.memory,esi+0x12u);
            const auto updated=(flags&4u)?previous|0x1000u:previous&0xefffu;
            if(flags&4u)low16(eax,updated);
            logic_flags(c.abi,updated,2u);
            store16(c.memory,c.observe,(flags&4u)?0x389632u:0x389638u,esi+0x12u,updated);
            ecx=esi;
            c.push(0x389640u,0x389645u);
            c.owner(0x389640u,0x38b202u,0u);
        } else {
            logic_flags(c.abi,flags&6u);
            c.push(0x389647u,edi);
            ecx=esi;
            c.push(0x38964au,0x38964fu);
            c.owner(0x38964au,0x38bfd8u,4u);
        }
        const auto suppressed=u8(c.memory,ebp+8u)&4u;
        logic_flags(c.abi,suppressed);
        if(!suppressed) {
            eax=u32(c.memory,esi);
            c.push(0x389657u,edi);
            c.push(0x389658u,edi);
            c.push(0x389659u,edi);
            c.push(0x38965au,3u);
            ecx=esi;
            const auto notify=u32(c.memory,eax+0x1cu);
            c.push(0x38965eu,0x389661u);
            c.owner(0x38965eu,notify,16u);
        }
    }
    ecx=ebp-8u;
    c.push(0x389664u,0x389669u);
    leave_device_scope(c);
    edi=c.pop();eax=0;
    logic_flags(c.abi,eax,4u);
    esi=c.pop();esp=ebp;ebp=c.pop();
    pop_return(c.memory,c.abi,4u);
}

inline void schedule_flush(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x389ab0u,ebp);ebp=esp;
    eax=u32(c.memory,ebp+8u);
    c.push(0x389ab6u,esi);
    c.push(0x389ab7u,edi);
    edi=0;
    eax|=u32(c.memory,ebp+0xcu);
    logic_flags(c.abi,eax,4u);
    esi=ecx;
    bool scheduled=false;
    if(eax) {
        c.push(0x389ac1u,u32(c.memory,ebp+0x10u));
        eax=u32(c.memory,esi);
        c.push(0x389ac6u,u32(c.memory,ebp+0xcu));
        c.push(0x389ac9u,u32(c.memory,ebp+8u));
        c.push(0x389accu,4u);
        const auto submit=u32(c.memory,eax+0x1cu);
        c.push(0x389aceu,0x389ad1u);
        c.owner(0x389aceu,submit,16u);
        logic_flags(c.abi,eax,4u);
        scheduled=eax!=0;
    }
    if(!scheduled) {
        c.push(0x389ad5u,u32(c.memory,ebp+0x10u));
        ecx=esi;
        c.push(0x389adau,0x389adfu);
        flush_voice(c);
        edi=eax;
    }
    eax=edi;
    edi=c.pop();esi=c.pop();ebp=c.pop();
    pop_return(c.memory,c.abi,12u);
}

// 385902 jumps directly to the public control body at 384E7C.
inline void sdk_stop(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x384e7cu,esi);
    c.push(0x384e7du,0x384e82u);
    acquire_sdk_exclusion(c);
    const auto disabled=u32(c.memory,sdk_disabled);
    compare_flags(c.abi,disabled,0u);
    esi=eax&0xffu;
    if(!disabled) {
        eax=u32(c.memory,esp+8u);
        ecx=u32(c.memory,eax+0x24u);
        c.push(0x384eabu,edi);
        c.push(0x384eacu,u32(c.memory,esp+0x10u));
        c.push(0x384eb0u,0x384eb5u);
        control_voice(c);
        edi=eax;
    }
    logic_flags(c.abi,esi,4u);
    if(esi)release_sdk_exclusion(c,disabled?0x384e92u:0x384ebbu,disabled?0x384e97u:0x384ec0u);
    if(disabled)eax=failed;
    else {eax=edi;edi=c.pop();}
    esi=c.pop();
    pop_return(c.memory,c.abi,8u);
}

inline void sdk_stop_extended(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x384ecdu,ebp);ebp=esp;
    c.push(0x384ed0u,esi);
    c.push(0x384ed1u,0x384ed6u);
    acquire_sdk_exclusion(c);
    const auto disabled=u32(c.memory,sdk_disabled);
    compare_flags(c.abi,disabled,0u);
    esi=eax&0xffu;
    if(!disabled) {
        const auto flags=u32(c.memory,ebp+0x14u);
        compare_flags(c.abi,flags,0u);
        eax=u32(c.memory,ebp+8u);
        ecx=u32(c.memory,eax+0x24u);
        c.push(0x384f02u,edi);
        if(flags) {
            c.push(0x384f05u,flags);
            c.push(0x384f08u,u32(c.memory,ebp+0x10u));
            c.push(0x384f0bu,u32(c.memory,ebp+0xcu));
            c.push(0x384f0eu,0x384f13u);
            schedule_flush(c);
            edi=eax;
        } else {
            c.push(0x384f17u,0u);
            c.push(0x384f19u,0x384f1eu);
            c.owner(0x384f19u,0x389cdeu,4u);
            edi=0;
        }
    }
    logic_flags(c.abi,esi,4u);
    if(esi)release_sdk_exclusion(c,disabled?0x384ee6u:0x384f24u,disabled?0x384eebu:0x384f29u);
    if(disabled)eax=failed;
    else {eax=edi;edi=c.pop();}
    esi=c.pop();ebp=c.pop();
    pop_return(c.memory,c.abi,16u);
}

inline void sdk_stop_extended_wrapper(Call &c) {
    for(const auto site:{0x385907u,0x38590bu,0x38590fu,0x385913u})
        c.push(site,u32(c.memory,c.abi.gp[4]+0x10u));
    c.push(0x385917u,0x38591cu);
    sdk_stop_extended(c);
    pop_return(c.memory,c.abi,16u);
}
} // namespace sdk_stop

inline std::span<const Kernel> sdk_stop_kernels() {
    using namespace sdk_stop;
    using source_eligibility::run;
    static constexpr Kernel entries[]{
        {0x384e7cu,run<sdk_stop::sdk_stop>,{0xf9u,0u,0u},true},
        {0x385902u,run<sdk_stop::sdk_stop>,{0xf9u,0u,0u},true},
        {0x384ecdu,run<sdk_stop_extended>,{0xf9u,0u,0u},true},
        {0x385907u,run<sdk_stop_extended_wrapper>,{0xf9u,0u,0u},true},
        {0x38a154u,run<control_voice>,{0xf9u,0u,0u},true},
        {0x389ab0u,run<schedule_flush>,{0xf9u,0u,0u},true},
        {0x3895ffu,run<flush_voice>,{0xf9u,0u,0u},true},
    };
    return entries;
}
} // namespace halo2::native_tu15_sound
