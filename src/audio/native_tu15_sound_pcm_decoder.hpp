#pragma once

#include "audio/native_tu15_sound_eligibility.hpp"

namespace halo2::native_tu15_sound {
namespace pcm_decoder {
using source_eligibility::Call;
using source_eligibility::compare_flags;
using source_eligibility::logic_flags;
using source_eligibility::low16;

constexpr std::uint32_t heap_allocate=0x32cf16u,heap_free=0x32ed91u;
constexpr std::uint32_t unsupported_format=0x80040000u;

// 395265 and 395272 are stdcall thunks around the actual cdecl CRT heap.
inline void core_heap_thunk(Call &c,bool allocate) {
    const auto site=allocate?0x395269u:0x395276u;
    c.push(allocate?0x395265u:0x395272u,argument(c.memory,c.abi,0u));
    c.push(site,site+5u);
    c.owner(site,allocate?heap_allocate:heap_free,0u);
    c.abi.gp[1]=c.pop();
    pop_return(c.memory,c.abi,4u);
}

inline void release_aligned_workspace(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    eax=argument(c.memory,c.abi,0u);
    logic_flags(c.abi,eax,4u);
    if(eax) {
        ecx=u8(c.memory,eax-1u);
        Flags flags;
        eax=flags.minus(eax,ecx,4u);
        c.abi.eflags=(c.abi.eflags&~0x8d5u)|flags.bits();
        c.push(0x395255u,eax);c.push(0x395256u,0x39525bu);
        c.owner(0x395256u,heap_free,0u);
        ecx=c.pop();
    }
    pop_return(c.memory,c.abi,4u);
}

inline void release_workspace(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x39551fu,ebx);c.push(0x395520u,esi);
    esi=u32(c.memory,esp+0xcu);
    c.push(0x395525u,edi);ebx=0;
    const auto release_slot=[&](std::uint32_t offset,std::uint32_t invoke) {
        edi=esi+offset;eax=u32(c.memory,edi);
        compare_flags(c.abi,eax,ebx);
        if(offset==0x3acu)store(c.memory,c.observe,0x395579u,esi+0x3e0u,ebx);
        if(eax) {
            c.push(invoke-1u,eax);c.push(invoke,invoke+5u);
            core_heap_thunk(c,false);
        }
    };
    release_slot(0x3a0u,0x395535u);
    store(c.memory,c.observe,0x39553au,edi,ebx);
    release_slot(0x3b4u,0x395549u);
    c.push(0x39554eu,u32(c.memory,esi+0x3a4u));
    store(c.memory,c.observe,0x395554u,edi,ebx);
    c.push(0x395556u,0x39555bu);release_aligned_workspace(c);
    constexpr std::array slots{
        std::array{0x3e4u,0x395568u},std::array{0x3acu,0x395582u},std::array{0x3b0u,0x395596u},
        std::array{0x3a8u,0x3955aau},std::array{0x3ccu,0x3955beu},std::array{0x3d0u,0x3955d2u},
        std::array{0x3d4u,0x3955e6u},std::array{0x3d8u,0x3955fau},std::array{0x3dcu,0x39560eu}};
    for(const auto [offset,invoke]:slots) {
        release_slot(offset,invoke);
        store(c.memory,c.observe,invoke+5u,edi,ebx);
    }
    release_slot(0x39cu,0x395622u);
    c.push(0x395627u,esi);
    store(c.memory,c.observe,0x395628u,edi,ebx);
    c.push(0x39562au,0x39562fu);core_heap_thunk(c,false);
    edi=c.pop();esi=c.pop();ebx=c.pop();
    pop_return(c.memory,c.abi,4u);
}

inline void destroy_codec_core(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x3942d6u,esi);
    c.push(0x3942d7u,0u);c.push(0x3942d9u,0u);c.push(0x3942dbu,2u);
    c.push(0x3942ddu,0x3942e2u);pop_return(c.memory,c.abi,12u); // 395262 is RET 12.
    esi=u32(c.memory,esp+8u);
    c.push(0x3942e6u,u32(c.memory,esi));
    c.push(0x3942e8u,0x3942edu);release_workspace(c);
    store(c.memory,c.observe,0x3942edu,esi,0u);
    logic_flags(c.abi,0u,4u);
    c.push(0x3942f0u,esi);c.push(0x3942f1u,0x3942f6u);core_heap_thunk(c,false);
    esi=c.pop();pop_return(c.memory,c.abi,4u);
}

inline void create_codec_core(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x3942fau,esi);c.push(0x3942fbu,u32(c.memory,esp+0xcu));
    esi=0;
    c.push(0x394301u,u32(c.memory,esp+0xcu));c.push(0x394305u,esi);
    c.push(0x394306u,0x39430bu);pop_return(c.memory,c.abi,12u);
    c.push(0x39430bu,0x1a0u);c.push(0x394310u,0x394315u);core_heap_thunk(c,true);
    edx=eax;eax=0;compare_flags(c.abi,edx,esi);
    if(edx) {
        c.push(0x394321u,edi);c.push(0x394322u,0x4eu);ecx=c.pop();edi=edx+0x30u;
        constexpr std::array fields{
            std::array{0u,4u,0x394328u},std::array{4u,4u,0x39432au},std::array{8u,2u,0x39432du},
            std::array{0xcu,4u,0x394331u},std::array{0x10u,2u,0x394334u},std::array{0x14u,4u,0x394338u},
            std::array{0x18u,4u,0x39433bu},std::array{0x1cu,4u,0x39433eu},std::array{0x20u,4u,0x394341u},
            std::array{0x24u,2u,0x394344u},std::array{0x26u,2u,0x394348u},std::array{0x28u,4u,0x39434cu}};
        for(const auto [offset,width,pc]:fields)store_bytes(c.memory,c.observe,pc,edx+offset,esi,width);
        store(c.memory,c.observe,0x39434fu,edx+0x2cu,1u);
        for(;ecx;--ecx,edi+=4u)store(c.memory,c.observe,0x394356u,edi,eax);
        for(unsigned i=0;i<14u;++i)store(c.memory,c.observe,0x394358u+6u*i,edx+0x168u+4u*i,esi);
        eax=edx;edi=c.pop();
    }
    esi=c.pop();pop_return(c.memory,c.abi,8u);
}

inline void destroy_codec_handle(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x39421fu,esi);
    c.push(0x394220u,edi);
    edi=u32(c.memory,esp+0xcu);
    esi=u32(c.memory,edi);
    logic_flags(c.abi,esi,4u);
    if(esi) {
        eax=u32(c.memory,esi);
        logic_flags(c.abi,eax,4u);
        if(eax) {
            c.push(0x394231u,eax);
            c.push(0x394232u,0x394237u);
            c.owner(0x394232u,0x3942d6u,4u);
            store(c.memory,c.observe,0x394237u,esi,0u);
            logic_flags(c.abi,0u,4u);
        }
        c.push(0x39423au,esi);
        c.push(0x39423bu,0x394240u);
        c.owner(0x39423bu,heap_free,0u);
        store(c.memory,c.observe,0x394240u,edi,0u);
        ecx=c.pop();
    }
    edi=c.pop();eax=0;
    logic_flags(c.abi,eax,4u);
    esi=c.pop();
    pop_return(c.memory,c.abi,4u);
}

// Retire the core codec and each parsed stream's two allocations first.
// The parser may expose a new table during cleanup, so reload the header,
// row target and count at their original sites before freeing the owner.
inline void destroy(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x3920d7u,ebp);ebp=esp;
    c.push(0x3920dau,ecx);eax=u32(c.memory,ebp+8u);
    c.push(0x3920deu,ebx);c.push(0x3920dfu,esi);
    esi=u32(c.memory,eax);ebx=0;
    if(esi) {
        c.push(0x3920ecu,edi);eax=esi+0x158u;
        c.push(0x3920f3u,eax);c.push(0x3920f4u,0x3920f9u);
        destroy_codec_handle(c);
        edi=esi+0xb8u;
        eax=u32(c.memory,edi);
        compare_flags(c.abi,eax,ebx);
        if(eax) {
            c.push(0x392105u,eax);c.push(0x392106u,0x39210bu);
            c.owner(0x392106u,heap_free,0u);
            ecx=c.pop();
            store(c.memory,c.observe,0x39210cu,edi,ebx);
        }
        eax=u32(c.memory,esi+0xa8u);
        compare_flags(c.abi,eax,ebx);
        if(eax) {
            low16(eax,u16(c.memory,eax));
            const auto count=std::bit_cast<std::int16_t>(std::uint16_t(eax));
            compare_flags(c.abi,eax,ebx,2u);
            if(count>0) {
                store(c.memory,c.observe,0x392124u,ebp-4u,ebx);
                edi=0;
                logic_flags(c.abi,edi,4u);
                do {
                    eax=u32(c.memory,u32(c.memory,esi+0xa8u)+2u);
                    c.push(0x392134u,u32(c.memory,eax+edi+0xau));
                    c.push(0x392138u,0x39213du);
                    c.owner(0x392138u,heap_free,0u);
                    eax=u32(c.memory,u32(c.memory,esi+0xa8u)+2u);
                    c.push(0x392146u,u32(c.memory,eax+edi+2u));
                    c.push(0x39214au,0x39214fu);
                    c.owner(0x39214au,heap_free,0u);
                    eax=u32(c.memory,u32(c.memory,esi+0xa8u)+2u);
                    const auto processed=u32(c.memory,ebp-4u)+1u;
                    store(c.memory,c.observe,0x392158u,ebp-4u,processed);
                    store(c.memory,c.observe,0x39215bu,eax+edi+0xau,ebx);
                    eax=u32(c.memory,u32(c.memory,esi+0xa8u)+2u);
                    store(c.memory,c.observe,0x392168u,eax+edi+2u,ebx);
                    eax=s16(c.memory,u32(c.memory,esi+0xa8u));
                    ecx=c.pop();edi+=0xeu;
                    compare_flags(c.abi,processed,eax);
                    ecx=c.pop();
                    if(processed>=eax)break;
                }while(true);
            }
            // malloc(0) can supply a block for an empty metadata table.
            if(count>0 || (count==0 && u32(c.memory,u32(c.memory,esi+0xa8u)+2u))) {
                eax=u32(c.memory,esi+0xa8u);
                c.push(0x392185u,u32(c.memory,eax+2u));c.push(0x392188u,0x39218du);
                c.owner(0x392188u,heap_free,0u);
                eax=u32(c.memory,esi+0xa8u);
                ecx=c.pop();
                store(c.memory,c.observe,0x392194u,eax+2u,ebx);
            }
            c.push(0x392197u,u32(c.memory,esi+0xa8u));c.push(0x39219du,0x3921a2u);
            c.owner(0x39219du,heap_free,0u);
            ecx=c.pop();
            store(c.memory,c.observe,0x3921a3u,esi+0xa8u,ebx);
        }
        c.push(0x3921a9u,esi);c.push(0x3921aau,0x3921afu);
        c.owner(0x3921aau,heap_free,0u);
        eax=u32(c.memory,ebp+8u);ecx=c.pop();
        store(c.memory,c.observe,0x3921b3u,eax,ebx);
        edi=c.pop();
    }
    esi=c.pop();eax=0;
    logic_flags(c.abi,eax,4u);
    ebx=c.pop();esp=ebp;ebp=c.pop();
    pop_return(c.memory,c.abi,4u);
}

inline void create(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x3921beu,esi);esi=u32(c.memory,esp+8u);
    c.push(0x3921c3u,esi);c.push(0x3921c4u,0x3921c9u);
    destroy(c);
    c.push(0x3921c9u,0x160u);c.push(0x3921ceu,0x3921d3u);
    c.owner(0x3921ceu,heap_allocate,0u);
    edx=eax;eax=0;
    logic_flags(c.abi,edx,4u);
    ecx=c.pop();
    if(edx) {
        c.push(0x3921dfu,edi);
        c.push(0x3921e0u,0x58u);ecx=c.pop();
        edi=edx;
        for(;ecx;--ecx,edi+=4u)store(c.memory,c.observe,0x3921e5u,edi,eax);
        eax=u32(c.memory,esp+0x10u);
        store(c.memory,c.observe,0x3921ebu,edx+0xc4u,eax);
        store(c.memory,c.observe,0x3921f1u,edx+0xc0u,eax);
        store(c.memory,c.observe,0x3921f7u,edx+0xc8u,1u);
        store(c.memory,c.observe,0x392201u,esi,edx);
        eax=0;logic_flags(c.abi,eax,4u);
        edi=c.pop();
    } else {
        Flags flags;
        eax=flags.increment(0u,4u,false);
        c.abi.eflags=(c.abi.eflags&~0x8d5u)|flags.bits();
    }
    esi=c.pop();pop_return(c.memory,c.abi,8u);
}

inline void format(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    ecx=argument(c.memory,c.abi,0u);
    logic_flags(c.abi,ecx,4u);
    if(!ecx) {
        c.push(0x3922dfu,2u);eax=c.pop();
        pop_return(c.memory,c.abi,8u);return;
    }
    eax=argument(c.memory,c.abi,1u);
    logic_flags(c.abi,eax,4u);
    if(!eax) {
        c.push(0x3922dfu,2u);eax=c.pop();
        pop_return(c.memory,c.abi,8u);return;
    }
    edx=u16(c.memory,ecx+0x28u);
    store(c.memory,c.observe,0x392226u,eax,edx);
    edx=u16(c.memory,ecx+0x38u);
    store(c.memory,c.observe,0x39222cu,eax+8u,edx);
    edx=u32(c.memory,ecx+0x2cu);
    constexpr std::array rates{48000u,44100u,32000u,22050u,16000u,11025u,8000u};
    constexpr std::array sites{0x39226eu,0x392274u,0x39227du,0x392286u,0x39228fu,0x392298u,0x3922a1u};
    const auto rate=std::find(rates.begin(),rates.end(),edx);
    if(rate==rates.end()) {
        compare_flags(c.abi,edx,rates.front());
        c.push(0x39226au,7u);eax=c.pop();
        pop_return(c.memory,c.abi,8u);return;
    }
    const auto code=std::uint32_t(rate-rates.begin());
    store(c.memory,c.observe,sites[code],eax+4u,code);
    constexpr std::array fields{
        std::array{0x18u,0xcu,0x3922abu},std::array{0xcu,0x10u,0x3922b1u},
        std::array{0x20u,0x14u,0x3922b7u},std::array{0x24u,0x18u,0x3922bdu},
        std::array{0x150u,0x1cu,0x3922c6u},std::array{0xb4u,0x20u,0x3922cfu}};
    for(const auto [from,to,pc]:fields) {
        edx=u32(c.memory,ecx+from);
        store(c.memory,c.observe,pc,eax+to,edx);
    }
    ecx=u32(c.memory,ecx+0x30u)<<3u;
    store(c.memory,c.observe,0x3922d8u,eax+0x24u,ecx);
    eax=0;logic_flags(c.abi,eax,4u);
    pop_return(c.memory,c.abi,8u);
}

inline void create_codec_handle(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x3941a5u,ebp);ebp=esp;
    c.push(0x3941a8u,esi);c.push(0x3941a9u,4u);
    c.push(0x3941abu,0x3941b0u);c.owner(0x3941abu,heap_allocate,0u);
    esi=eax;logic_flags(c.abi,esi,4u);
    ecx=c.pop();
    if(esi) {
        c.push(0x3941b7u,0u);c.push(0x3941b9u,0u);
        c.push(0x3941bbu,0x3941c0u);c.owner(0x3941bbu,0x3942fau,8u);
        logic_flags(c.abi,eax,4u);
        store(c.memory,c.observe,0x3941c2u,esi,eax);
    }
    if(esi && eax) {
        ecx=u16(c.memory,ebp+0x28u);
        c.push(0x3941d1u,0u);
        c.push(0x3941d3u,u32(c.memory,ebp+0xcu));
        c.push(0x3941d6u,u32(c.memory,ebp+0x10u));
        c.push(0x3941d9u,u32(c.memory,ebp+0x30u));
        c.push(0x3941dcu,u32(c.memory,ebp+0x2cu));
        c.push(0x3941dfu,ecx);
        ecx=u16(c.memory,ebp+0x24u);c.push(0x3941e4u,ecx);
        c.push(0x3941e5u,u32(c.memory,ebp+0x20u));
        ecx=u16(c.memory,ebp+0x1cu);c.push(0x3941ecu,ecx);
        ecx=u16(c.memory,ebp+0x18u);c.push(0x3941f1u,ecx);
        ecx=u16(c.memory,ebp+0x14u);c.push(0x3941f6u,ecx);
        c.push(0x3941f7u,eax);
        c.push(0x3941f8u,0x3941fdu);c.owner(0x3941f8u,0x394f57u,48u);
        ecx=eax;eax=unsupported_format;
        compare_flags(c.abi,ecx,eax);
        if(ecx!=eax) {
            logic_flags(c.abi,ecx,4u);
            if(std::bit_cast<std::int32_t>(ecx)<0)eax=0x80004005u;
            else {
                eax=u32(c.memory,ebp+8u);
                store(c.memory,c.observe,0x394216u,eax,esi);
                eax=0;logic_flags(c.abi,eax,4u);
            }
        }
    } else eax=0x8007000eu;
    esi=c.pop();ebp=c.pop();
    pop_return(c.memory,c.abi,44u);
}

// Parse the callback stream, build its decoder, and publish the packet
// cursors only after the original header and codec checks have passed.
inline void open(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x392b89u,esi);esi=u32(c.memory,esp+8u);
    c.push(0x392b8eu,1u);c.push(0x392b90u,esi);
    c.push(0x392b91u,0x392b96u);c.owner(0x392b91u,0x39393au,8u);
    logic_flags(c.abi,eax,4u);
    if(eax) {
        c.push(0x392b9au,3u);eax=c.pop();
    } else {
        eax=u16(c.memory,esi+0x40u);
        c.push(0x392ba7u,0u);c.push(0x392ba9u,eax);
        constexpr std::array args{
            std::array{0x34u,0x392bb0u},std::array{0x30u,0x392bb7u},std::array{0x38u,0x392bbeu},
            std::array{0x2cu,0x392bc5u},std::array{0x3cu,0x392bccu},std::array{0x28u,0x392bd3u}};
        for(const auto [field,pc]:args) {
            eax=u16(c.memory,esi+field);
            c.push(pc,eax);
        }
        logic_flags(c.abi,0u,4u);
        c.push(0x392bd4u,0x392857u);c.push(0x392bd9u,esi);
        eax=esi+0x158u;
        c.push(0x392be0u,eax);c.push(0x392be1u,0x392be6u);
        create_codec_handle(c);
        compare_flags(c.abi,eax,unsupported_format);
        if(eax==unsupported_format) {
            c.push(0x392bedu,7u);eax=c.pop();
        } else if(eax) {
            Flags flags;
            eax=flags.increment(0u,4u,false);
            c.abi.eflags=(c.abi.eflags&~0x8d5u)|flags.bits();
        } else {
            store(c.memory,c.observe,0x392bfau,esi+0x150u,0u);
            bool valid=true;
            const auto length=u32(c.memory,esi+0x64u);
            compare_flags(c.abi,length,0u);
            if(length) {
                constexpr std::array identifier{0x44u,0x52u,0x4du,0u};
                for(unsigned i=0;i<identifier.size();++i) {
                    const auto byte=u8(c.memory,esi+0x68u+i);
                    compare_flags(c.abi,byte,identifier[i],1u);
                    if(byte!=identifier[i]){valid=false;break;}
                }
                if(valid)store(c.memory,c.observe,0x392c1fu,esi+0x150u,1u);
            }
            if(valid) {
                ecx=u32(c.memory,esi+0x14u);eax=u32(c.memory,esi+0x20u);
                store(c.memory,c.observe,0x392c31u,esi+0x24u,eax);
                if(ecx) {
                    ecx=(ecx-1u)*u32(c.memory,esi+0xcu)+eax;
                    store(c.memory,c.observe,0x392c3du,esi+0x24u,ecx);
                }
                eax=u32(c.memory,esi+8u);
                store(c.memory,c.observe,0x392c43u,esi,eax);
                store(c.memory,c.observe,0x392c45u,esi+4u,eax);
                store(c.memory,c.observe,0x392c48u,esi+0xc8u,3u);
                eax=0;logic_flags(c.abi,eax,4u);
            } else {
                c.push(0x392c58u,12u);eax=c.pop();
            }
        }
    }
    esi=c.pop();pop_return(c.memory,c.abi,4u);
}
} // namespace pcm_decoder

inline std::span<const Kernel> pcm_decoder_kernels() {
    using namespace pcm_decoder;
    using source_eligibility::run;
    static constexpr Kernel entries[]{
        {0x3920d7u,run<destroy>,{0xf9u,0u,0u},true},
        {0x3921beu,run<create>,{0xf9u,0u,0u},true},
        {0x39220au,run<format>},
        {0x392b89u,run<open>,{0xf9u,0u,0u},true},
        {0x3941a5u,run<create_codec_handle>,{0xf9u,0u,0u},true},
        {0x39421fu,run<destroy_codec_handle>,{0xf9u,0u,0u},true},
        {0x3942d6u,run<destroy_codec_core>,{0xf9u,0u,0u},true},
        {0x3942fau,run<create_codec_core>,{0xf9u,0u,0u},true},
        {0x39551fu,run<release_workspace>,{0xf9u,0u,0u},true},
    };
    return entries;
}
} // namespace halo2::native_tu15_sound
