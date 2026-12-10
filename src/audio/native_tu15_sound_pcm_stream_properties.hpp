#pragma once

#include "audio/native_tu15_sound_pcm_parser.hpp"

namespace halo2::native_tu15_sound::pcm_parser {

inline bool invalid_stream_format(Call &c) {
    Flags flags;
    c.abi.gp[0]=flags.increment(0u,4u,false);
    c.abi.eflags=(c.abi.eflags&~0x8d5u)|flags.bits();
    return false;
}

inline bool short_stream_properties(Call &c) {
    c.push(0x3930ddu,3u);c.abi.gp[0]=c.pop();
    return false;
}

inline bool stream_format(Call &c,std::uint32_t decoder,std::uint32_t length) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    ecx=eax+54u;
    const auto available=u32(c.memory,ebp+0xcu);
    compare_flags(c.abi,ecx,available);
    if(ecx>available)return short_stream_properties(c);
    ecx=ebp+8u;
    c.push(0x3930e8u,ecx);c.push(0x3930e9u,length);
    eax=u32(c.memory,decoder)+54u;
    c.push(0x3930efu,eax);c.push(0x3930f0u,u32(c.memory,decoder+0xc0u));c.push(0x3930f6u,decoder);
    c.push(0x3930f7u,0x3930fcu);c.owner(0x3930f7u,0x391dcau,20u);
    const auto size=u32(c.memory,ebp-4u);
    compare_flags(c.abi,eax,size);
    if(eax!=size)return short_stream_properties(c);
    edx=eax+54u;eax=u32(c.memory,ebp+8u);
    const auto format=u16(c.memory,eax);
    ecx=format-0x160u;
    if(ecx) {
        --ecx;
        if(ecx)return invalid_stream_format(c);
    }
    const bool version_two=format==0x161u;
    const auto minimum=version_two?28u:22u;
    compare_flags(c.abi,size,minimum);
    if(size<minimum)return invalid_stream_format(c);
    store16(c.memory,c.observe,version_two?0x393123u:0x39315au,decoder+0x28u,version_two?2u:1u);
    ecx=u32(c.memory,eax+4u);store(c.memory,c.observe,version_two?0x39312cu:0x393163u,decoder+0x2cu,ecx);
    ecx=u32(c.memory,eax+8u);store(c.memory,c.observe,version_two?0x393132u:0x393169u,decoder+0x30u,ecx);
    ecx=u16(c.memory,eax+0xcu);store(c.memory,c.observe,version_two?0x393139u:0x393170u,decoder+0x34u,ecx);
    low16(ecx,u16(c.memory,eax+2u));store16(c.memory,c.observe,version_two?0x393140u:0x393177u,decoder+0x38u,ecx);
    low16(ecx,u16(c.memory,eax+(version_two?0x16u:0x14u)));
    if(version_two) {
        eax=u32(c.memory,eax+0x12u);store(c.memory,c.observe,0x39314bu,decoder+0x3cu,eax);
        store16(c.memory,c.observe,0x39314eu,decoder+0x40u,ecx);
    } else {
        store16(c.memory,c.observe,0x39317fu,decoder+0x40u,ecx);
        eax=u16(c.memory,eax+0x12u);store(c.memory,c.observe,0x393187u,decoder+0x3cu,eax);
    }
    return true;
}

inline bool stream_error_correction(Call &c,std::uint32_t decoder) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x393199u,4u);ecx=c.pop();eax=0;
    unsigned count{};
    if(match_guid(c,0x39c6ecu,ebp-0x1cu))count=9u;
    else {
        c.push(0x3931aeu,4u);ecx=c.pop();eax=0;
        if(!match_guid(c,0x39c6dcu,ebp-0x1cu))return invalid_stream_format(c);
        count=8u;
    }
    c.push(count==9u?0x3931aau:0x3931c3u,count);esi=c.pop();
    eax=esi+edx;
    const auto size=u32(c.memory,ebp+0xcu);
    compare_flags(c.abi,eax,size);
    if(eax>size)return short_stream_properties(c);
    eax=ebp+8u;
    c.push(0x3931d5u,eax);eax=u32(c.memory,decoder);c.push(0x3931d8u,esi);
    eax+=edx;
    c.push(0x3931dbu,eax);c.push(0x3931dcu,u32(c.memory,decoder+0xc0u));c.push(0x3931e2u,decoder);
    c.push(0x3931e3u,0x3931e8u);c.owner(0x3931e3u,0x391dcau,20u);
    compare_flags(c.abi,eax,esi);
    if(eax!=esi)return short_stream_properties(c);
    c.push(0x3931f0u,4u);ecx=c.pop();eax=0;
    if(match_guid(c,0x39c6ecu,ebp-0x1cu)) {
        eax=u32(c.memory,u32(c.memory,ebp+8u));
        store(c.memory,c.observe,0x393206u,decoder+0x10u,eax);
    } else {
        c.push(0x39320bu,4u);ecx=c.pop();eax=0;
        if(!match_guid(c,0x39c6dcu,ebp-0x1cu))return invalid_stream_format(c);
        eax=u32(c.memory,ebp+8u);edx=u8(c.memory,eax);
        ecx=((eax+1u)&0xffffu)*edx;
        store(c.memory,c.observe,0x39322fu,decoder+0x10u,ecx);
        if(u8(c.memory,eax)>1u)return invalid_stream_format(c);
    }
    return true;
}

inline bool audio_stream_properties(Call &c,std::uint32_t decoder) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    eax=u32(c.memory,ebp-4u);edx&=0x7fu;
    store16(c.memory,c.observe,0x3930c8u,decoder+0xbcu,edx);
    if(eax) {
        if(!stream_format(c,decoder,eax))return false;
    } else edx=u32(c.memory,ebp-8u);
    if(u32(c.memory,ebp-0xcu) && !stream_error_correction(c,decoder))return false;
    eax=u32(c.memory,decoder+0x10u);
    const auto block_size=u32(c.memory,decoder+0x34u);
    if(!block_size)throw FormatError("PCM stream properties require a nonzero source block size");
    edx=eax%block_size;eax/=block_size;
    ecx=u16(c.memory,decoder+0x38u);
    eax=eax*ecx*u32(c.memory,decoder+0x3cu)*2u;
    store(c.memory,c.observe,0x393250u,decoder+0x10u,eax);
    return true;
}

inline void stream_properties(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x392f6au,ebp);ebp=esp;esp-=0x2cu;
    c.push(0x392f70u,ebx);ebx=u32(c.memory,ebp+8u);
    logic_flags(c.abi,ebx,4u);
    if(!ebx) {c.push(0x392f78u,2u);eax=c.pop();}
    else {
        const auto bytes=u32(c.memory,ebp+0xcu)-24u;
        store(c.memory,c.observe,0x392f80u,ebp+0xcu,bytes);
        c.push(0x392f84u,esi);c.push(0x392f85u,54u);esi=c.pop();
        compare_flags(c.abi,bytes,esi);
        bool available=bytes>=esi;
        if(available) {
            request_bytes(c,ebx,ebp+8u,54u,{0x392f98u,0x392f99u,0x392f9au,0x392f9cu,0x392fa2u,0x392fa3u});
            compare_flags(c.abi,eax,esi);available=eax==esi;
        }
        if(!available) {c.push(0x392f8du,3u);eax=c.pop();}
        else {
            eax=u32(c.memory,ebp+8u);
            store(c.memory,c.observe,0x392fb1u,ebp-0x2cu,u32(c.memory,eax));
            c.push(0x392fb4u,edi);c.push(0x392fb5u,4u);edi=c.pop();
            store(c.memory,c.observe,0x392fc6u,ebp-8u,esi);
            // The prefix exposes two packed GUIDs, two byte counts and a stream number.
            constexpr std::array kind_sites{0x392fb1u,0x392fc0u,0x392fd7u,0x392fe1u,0x392feau,0x392ff3u,
                0x392ffcu,0x393005u,0x39300eu,0x393017u,0x393020u};
            constexpr std::array correction_sites{0x39302au,0x393035u,0x393041u,0x39304bu,0x393054u,0x39305du,
                0x393063u,0x39306bu,0x393078u,0x393081u,0x39308cu};
            // The first word was stored before saving EDI. Copy the remaining fields in order.
            store16(c.memory,c.observe,0x392fc0u,ebp-0x28u,u16(c.memory,eax+4u));
            store16(c.memory,c.observe,0x392fd7u,ebp-0x26u,u16(c.memory,eax+6u));
            for(unsigned i=0;i<8u;++i)store8(c.memory,c.observe,kind_sites[i+3u],ebp-0x24u+i,u8(c.memory,eax+8u+i));
            eax=copy_guid(c,eax+16u,ebp-0x1cu,correction_sites)+8u;
            store(c.memory,c.observe,0x393096u,ebp-4u,u32(c.memory,eax));
            store(c.memory,c.observe,0x3930a6u,ebp-0xcu,u32(c.memory,eax+4u));
            low16(edx,u16(c.memory,eax+8u));
            store(c.memory,c.observe,0x3930abu,ebp+8u,eax+14u);
            eax=0;
            if(!match_guid(c,0x39c6fcu,ebp-0x2cu) || audio_stream_properties(c,ebx)) {
                eax=u32(c.memory,ebp+0xcu);
                store(c.memory,c.observe,0x393256u,ebx,u32(c.memory,ebx)+eax);
                eax=0;logic_flags(c.abi,eax,4u);
            }
            edi=c.pop();
        }
        esi=c.pop();
    }
    ebx=c.pop();esp=ebp;ebp=c.pop();pop_return(c.memory,c.abi,12u);
}
} // namespace halo2::native_tu15_sound::pcm_parser

namespace halo2::native_tu15_sound {
inline std::span<const Kernel> pcm_stream_properties_kernels() {
    static constexpr Kernel entries[]{
        {0x392f6au,source_eligibility::run<pcm_parser::stream_properties>,{0xf9u,0u,0u},true},
    };
    return entries;
}
} // namespace halo2::native_tu15_sound
