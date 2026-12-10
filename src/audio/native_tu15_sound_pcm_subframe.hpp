#pragma once

#include "audio/native_tu15_sound_pcm_subframe_state.hpp"

namespace halo2::native_tu15_sound::pcm_subframe {

inline bool save_status(Call &c,std::uint32_t site) {
    const auto eax=c.abi.gp[0];
    logic_flags(c.abi,eax,4u);store(c.memory,c.observe,site,c.abi.gp[5]+8u,eax);
    return signed_word(eax)>=0;
}

struct BitRead {std::uint32_t output_push,width_push,reader_push,call,status;};

inline bool read_bits(Call &c,BitRead sites,std::uint32_t width,bool reader_in_edi=false) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    eax=ebp-4u;c.push(sites.output_push,eax);c.push(sites.width_push,width);
    if(!reader_in_edi)eax=ebx+0x30u;
    c.push(sites.reader_push,reader_in_edi?edi:eax);c.push(sites.call,sites.call+5u);
    c.owner(sites.call,0x3973c5u,12u);
    return save_status(c,sites.status);
}

inline void window_size(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    ecx=pcm_bits::shift_left(1u,u32(c.memory,ebp-4u));
    const auto frame=signed_word(u32(c.memory,esi+0x31cu)),divisor=signed_word(ecx);
    eax=std::uint32_t(frame/divisor);edx=std::uint32_t(frame%divisor);
}

enum class HeaderProgress {proceed,returned,bad_window};

inline HeaderProgress read_window_sizes(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    edi=1u;eax=esi+0x80u;edx=0;
    const auto windows=u32(c.memory,eax);
    if(windows>edi) {
        store(c.memory,c.observe,0x399cdbu,ebp+8u,windows);
        do {ecx=++edx;eax=pcm_bits::shift_right(windows,ecx);}while(eax>edi);
    }
    ecx=0;
    if(edx>edi)do {eax=pcm_bits::shift_right(edx,++ecx);}while(eax>edi);
    c.push(0x399cf9u,12u);++ecx;edi=ebx+0x30u;c.push(0x399cffu,edi);
    store(c.memory,c.observe,0x399d00u,ebp-0x10u,ecx);
    c.push(0x399d03u,0x399d08u);c.owner(0x399d03u,0x39723eu,8u);
    if(!save_status(c,0x399d0au))return HeaderProgress::returned;

    const auto first=u32(c.memory,esi+0x78u);
    compare_flags(c.abi,first,0u);
    if(first) {
        const auto width=u32(c.memory,ebp-0x10u);
        if(!read_bits(c,{0x399d1cu,0x399d1du,0x399d20u,0x399d21u,0x399d28u},width,true))
            return HeaderProgress::returned;
        window_size(c);store(c.memory,c.observe,0x399d44u,ebp-0xcu,eax);
        if(!read_bits(c,{0x399d4au,0x399d4bu,0x399d4eu,0x399d4fu,0x399d56u},width,true))
            return HeaderProgress::returned;
        edi=u32(c.memory,esi+0x31cu);
        store(c.memory,c.observe,0x399d6du,esi+0x78u,0u);
        window_size(c);store(c.memory,c.observe,0x399d78u,ebp-8u,eax);
        eax=u32(c.memory,esi+0x88u);
        for(const auto size:{u32(c.memory,ebp-0xcu),u32(c.memory,ebp-8u)}) {
            compare_flags(c.abi,size,eax);
            if(signed_word(size)<signed_word(eax))return HeaderProgress::bad_window;
            compare_flags(c.abi,size,edi);
            if(signed_word(size)>signed_word(edi))return HeaderProgress::bad_window;
        }
    }

    if(!read_bits(c,{0x399d98u,0x399d99u,0x399d9fu,0x399da0u,0x399da7u},u32(c.memory,ebp-0x10u)))
        return HeaderProgress::returned;
    edi=u32(c.memory,esi+0x31cu);window_size(c);
    const auto minimum=u32(c.memory,esi+0x88u);
    compare_flags(c.abi,eax,minimum);
    if(signed_word(eax)<signed_word(minimum))return HeaderProgress::bad_window;
    compare_flags(c.abi,eax,edi);
    return signed_word(eax)>signed_word(edi)?HeaderProgress::bad_window:HeaderProgress::proceed;
}

inline bool set_channel_activity(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    const auto channels=u16(c.memory,esi+0x58u);low16(eax,channels);
    compare_flags(c.abi,channels,1u,2u);
    if(channels==1u) {
        if(!read_bits(c,{0x399e11u,0x399e12u,0x399e17u,0x399e18u,0x399e1fu},1u))return false;
        edx=u32(c.memory,ebp-4u);ecx=u32(c.memory,esi+0x3a0u);
        store(c.memory,c.observe,0x399e33u,ecx+0x24u,edx);
        eax=ecx;ecx=unsigned(!u32(c.memory,eax+0x24u));
        store(c.memory,c.observe,0x399e40u,ebp-0x14u,ecx);
    } else if(channels==2u) {
        edi=ebx+0x30u;
        if(!read_bits(c,{0x399e55u,0x399e56u,0x399e5bu,0x399e5cu,0x399e63u},1u,true))return false;
        eax=u32(c.memory,ebp-4u);store(c.memory,c.observe,0x399e6fu,esi+0x338u,eax);
        if(!read_bits(c,{0x399e78u,0x399e79u,0x399e7bu,0x399e7cu,0x399e83u},1u,true))return false;
        eax=u32(c.memory,esi+0x3a0u);ecx=u32(c.memory,ebp-4u);
        store(c.memory,c.observe,0x399e95u,eax+0x24u,ecx);
        if(!read_bits(c,{0x399e9bu,0x399e9cu,0x399e9eu,0x399e9fu,0x399ea6u},1u,true))return false;
        eax=u32(c.memory,esi+0x3a0u);ecx=u32(c.memory,ebp-4u);
        store(c.memory,c.observe,0x399eb8u,eax+0x94u,ecx);
        edi=u32(c.memory,esi+0x3a0u);
        eax=unsigned(!u32(c.memory,edi+0x94u));ecx=unsigned(!u32(c.memory,edi+0x24u));
        edi+=0x70u;c.push(0x399edau,edi);c.push(0x399edbu,ebx);
        eax&=ecx;logic_flags(c.abi,eax,4u);
        store(c.memory,c.observe,0x399edeu,ebp-0x14u,eax);
        c.push(0x399ee1u,0x399ee6u);c.owner(0x399ee1u,0x39971fu,8u);
    }
    return true;
}

inline void finish_header(Call &c) {
    store(c.memory,c.observe,0x39a08fu,c.abi.gp[3]+0x1cu,6u);
}

inline HeaderProgress open_header(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    const auto variable=u32(c.memory,esi+0x68u);
    compare_flags(c.abi,variable,0u);
    if(variable) {
        const auto progress=read_window_sizes(c);
        if(progress!=HeaderProgress::proceed)return progress;
    }
    c.push(0x399ddbu,u32(c.memory,ebp-8u));c.push(0x399ddeu,u32(c.memory,ebp-0xcu));
    c.push(0x399de1u,eax);c.push(0x399de2u,ebx);
    c.push(0x399de3u,0x399de8u);c.owner(0x399de3u,0x394bcfu,16u);
    if(!save_status(c,0x399deau))return HeaderProgress::returned;
    c.push(0x399df3u,esi);c.push(0x399df4u,0x399df9u);c.owner(0x399df4u,0x395edeu,4u);
    if(!save_status(c,0x399dfbu) || !set_channel_activity(c))return HeaderProgress::returned;
    eax=1u;edi=0;
    const auto silent=u32(c.memory,ebp-0x14u);
    compare_flags(c.abi,silent,0u);store(c.memory,c.observe,0x399eeeu,esi+0x344u,eax);
    if(!silent) {
        store(c.memory,c.observe,0x399f18u,ebx+0x1cu,eax);
        return HeaderProgress::proceed;
    }
    const auto special=u32(c.memory,esi+0x334u);
    compare_flags(c.abi,special,0u);
    if(!special) {
        c.push(0x399efeu,u32(c.memory,ebp+0xcu));c.push(0x399f01u,ebx);
        c.push(0x399f02u,0x399f07u);c.owner(0x399f02u,0x3997eeu,8u);
        store(c.memory,c.observe,0x399f07u,ebp+8u,eax);
    }
    const auto status=u32(c.memory,ebp+8u);compare_flags(c.abi,status,0u);
    if(signed_word(status)>=0)finish_header(c);
    return HeaderProgress::returned;
}

inline bool read_gain_index(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x399f1bu,21u);edi=ebx+0x30u;c.push(0x399f20u,edi);
    c.push(0x399f21u,0x399f26u);c.owner(0x399f21u,0x39723eu,8u);
    if(!save_status(c,0x399f28u))return false;
    do {
        if(!read_bits(c,{0x399f44u,0x399f45u,0x399f47u,0x399f48u,0x399f4fu},7u,true))return false;
        ecx=u32(c.memory,ebp-4u);compare_flags(c.abi,ecx,127u);
        if(ecx==127u)store(c.memory,c.observe,0x399f3bu,esi+0x344u,u32(c.memory,esi+0x344u)+ecx);
    }while(ecx==127u);
    eax=esi+0x344u;
    const auto previous=u32(c.memory,eax);
    Flags flags;const auto index=flags.plus(previous,ecx,4u);c.abi.eflags=(c.abi.eflags&~0x8d5u)|flags.bits();
    store(c.memory,c.observe,0x399f5fu,eax,index);
    c.push(0x399f61u,index);c.push(0x399f63u,esi);
    c.push(0x399f64u,0x399f69u);c.owner(0x399f64u,0x396149u,8u);
    store16(c.memory,c.observe,0x399f69u,ebx+0x24u,0u);
    low16(eax,u16(c.memory,esi+0x3c0u));
    store16(c.memory,c.observe,0x399f75u,ebx+0x26u,eax);
    store(c.memory,c.observe,0x399f79u,ebx+0x1cu,2u);
    return true;
}

inline bool read_spectral_header(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    const auto spectral=u32(c.memory,esi+0x30u);
    compare_flags(c.abi,spectral,1u);
    if(spectral==1u) {
        c.push(0x399f86u,u32(c.memory,ebp+0xcu));c.push(0x399f89u,ebx);
        c.push(0x399f8au,0x399f8fu);c.owner(0x399f8au,0x39991cu,8u);
        if(!save_status(c,0x399f91u))return false;
    }
    store(c.memory,c.observe,0x399f9au,ebx+0x1cu,4u);
    return true;
}

inline bool stage_channel_runs(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    eax=ebx+0x30u;c.push(0x399fa4u,1u);c.push(0x399fa6u,eax);
    c.push(0x399fa7u,0x399facu);c.owner(0x399fa7u,0x39723eu,8u);
    if(!save_status(c,0x399faeu))return false;
    const auto channels=u16(c.memory,esi+0x58u);
    for(unsigned channel=0;channel<(channels==2u?2u:1u);++channel) {
        eax=u32(c.memory,esi+0x3a0u)+channel*0x70u;
        ecx=u32(c.memory,eax+0x20u);
        edx=(u32(c.memory,esi+0x31cu)<<(channel+1u))-ecx;
        edi=u32(c.memory,esi+0x3a4u)+edx*2u;
        store(c.memory,c.observe,channel?0x39a004u:0x399fd3u,eax,edi);
        eax=0;logic_flags(c.abi,eax,4u);
        for(;ecx;--ecx,edi+=2u)store16(c.memory,c.observe,channel?0x39a008u:0x399fd7u,edi,0u);
    }
    edi=esi+u32(c.memory,esi+0x70u)*4u+0x204u;
    eax=1u;store(c.memory,c.observe,0x39a018u,edi,1u);
    const auto variable=u32(c.memory,esi+0x68u);
    compare_flags(c.abi,variable,0u);
    if(variable) {
        const auto windows=u32(c.memory,esi+0x174u);
        compare_flags(c.abi,windows,1u);
        if(signed_word(windows)>1) {
            if(!read_bits(c,{0x39a02bu,0x39a02cu,0x39a031u,0x39a032u,0x39a039u},1u))
                return false;
            eax=u32(c.memory,ebp-4u);
            store(c.memory,c.observe,0x39a041u,edi,eax);
            eax=u32(c.memory,ebp+0xcu);
            store(c.memory,c.observe,0x39a046u,eax,u32(c.memory,eax)+1u);
        }
    }
    store16(c.memory,c.observe,0x39a048u,ebx+0x24u,0u);
    store16(c.memory,c.observe,0x39a04du,ebx+0x26u,0u);
    store(c.memory,c.observe,0x39a052u,ebx+0x1cu,5u);
    return true;
}

inline bool read_noise_bands(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    const auto version=u32(c.memory,esi+0x44u);compare_flags(c.abi,version,1u);
    if(version==1u) {
        if(!read_bits(c,{0x39a0d6u,0x39a0d7u,0x39a0dcu,0x39a0ddu,0x39a0e4u},5u))return false;
        eax=u32(c.memory,ebp-4u)+10u;
        store(c.memory,c.observe,0x39a0efu,edi,eax);
        eax=u32(c.memory,ebp+0xcu);
        store(c.memory,c.observe,0x39a0f4u,eax,u32(c.memory,eax)+5u);
        store16(c.memory,c.observe,0x39a157u,ebx+0x26u,u16(c.memory,ebx+0x26u)+1u);
    }
    for(;;) {
        eax=s16(c.memory,ebx+0x26u);const auto count=u32(c.memory,esi+0x350u);
        compare_flags(c.abi,eax,count);
        if(signed_word(eax)>=signed_word(count))break;
        c.push(0x39a0f9u,0u);
        eax=ebp-0x10u;c.push(0x39a0feu,eax);eax=ebp-4u;c.push(0x39a102u,eax);
        eax=ebx+0x30u;c.push(0x39a106u,eax);c.push(0x39a107u,0x39ca98u);
        c.push(0x39a10cu,0x39a111u);c.owner(0x39a10cu,0x39c527u,20u);
        if(!save_status(c,0x39a113u))return false;
        c.push(0x39a11cu,u32(c.memory,ebp-4u));eax=ebx+0x30u;c.push(0x39a122u,eax);
        c.push(0x39a123u,0x39a128u);c.owner(0x39a123u,0x3972adu,8u);
        if(!save_status(c,0x39a12au))return false;
        const auto index=s16(c.memory,ebx+0x26u);
        edx=u32(c.memory,ebp-0x10u)-60u;
        store(c.memory,c.observe,0x39a137u,ebp-0x10u,edx);
        if(!index) {c.push(0x39a140u,36u);eax=c.pop();}
        else eax=u32(c.memory,edi+index*4u-4u);
        ecx=index;eax+=edx;
        store(c.memory,c.observe,0x39a154u,edi+ecx*4u,eax);
        store16(c.memory,c.observe,0x39a157u,ebx+0x26u,u16(c.memory,ebx+0x26u)+1u);
    }
    eax=u32(c.memory,esi+u32(c.memory,esi+0x70u)*4u+0x178u);
    store(c.memory,c.observe,0x39a171u,esi+0x7cu,eax);
    store16(c.memory,c.observe,0x39a174u,ebx+0x26u,0u);
    return true;
}

inline bool decode_noise_channel(Call &c,std::uint32_t channel) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    const auto selected=u32(c.memory,channel+0x24u);
    compare_flags(c.abi,selected,0u);
    store(c.memory,c.observe,0x39a0b1u,ebp-0xcu,channel);
    if(selected) {
        edi=u32(c.memory,channel+4u);
        eax=u32(c.memory,ebp-0x14u);
        const auto active=u32(c.memory,eax);compare_flags(c.abi,active,1u);
        if(active==1u && !read_noise_bands(c))return false;
        eax=u32(c.memory,ebp-0x14u);compare_flags(c.abi,u32(c.memory,eax),0u);
        if(u32(c.memory,eax)) {
            edx=u32(c.memory,edi);ecx=1u;eax=esi+0x350u;
            const auto size=u32(c.memory,eax);
            compare_flags(c.abi,size,ecx);
            store(c.memory,c.observe,0x39a18eu,ebp-8u,ecx);
            if(signed_word(size)>1) {
                eax=size;
                for(;ecx<size;) {
                    const auto band=u32(c.memory,edi+ecx*4u);
                    if(signed_word(band)>signed_word(edx))edx=band;
                    store(c.memory,c.observe,0x39a19eu,ebp-8u,++ecx);
                }
            }
            eax=channel;store(c.memory,c.observe,0x39a1acu,eax+0x34u,edx);
        }
    } else {
        eax=u32(c.memory,ebp-0x14u);
        const auto active=u32(c.memory,eax);compare_flags(c.abi,active,1u);
        if(active==1u) {
            edi=u32(c.memory,channel+4u);edx=u32(c.memory,esi+0x350u)<<2u;
            eax=0;logic_flags(c.abi,eax,4u);
            for(ecx=edx>>2u;ecx;--ecx,edi+=4u)store(c.memory,c.observe,0x39a1cfu,edi,0u);
            eax=channel;store(c.memory,c.observe,0x39a1dbu,eax+0x34u,0u);
        }
    }
    store16(c.memory,c.observe,0x39a1dfu,ebx+0x24u,u16(c.memory,ebx+0x24u)+1u);
    return true;
}

inline bool read_noise_header(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    const auto mode=u32(c.memory,esi+0x334u);
    compare_flags(c.abi,mode,1u);
    eax=esi+u32(c.memory,esi+0x70u)*4u+0x204u;
    store(c.memory,c.observe,0x39a06au,ebp-0x14u,eax);
    if(mode!=1u) {
        c.push(0x39a073u,u32(c.memory,ebp+0xcu));c.push(0x39a076u,ebx);
        c.push(0x39a077u,0x39a07cu);c.owner(0x39a077u,0x3997eeu,8u);
        if(!save_status(c,0x39a07eu))return false;
        const auto spectral=u32(c.memory,esi+0x30u);compare_flags(c.abi,spectral,1u);
        if(spectral==1u) {
            c.push(0x39a089u,ebx);c.push(0x39a08au,0x39a08fu);c.owner(0x39a08au,0x399b3cu,4u);
        }
        return true;
    }
    for(;;) {
        eax=u16(c.memory,esi+0x58u);ecx=s16(c.memory,ebx+0x24u);
        compare_flags(c.abi,ecx,eax);
        if(signed_word(ecx)>=signed_word(eax))return true;
        eax=u32(c.memory,esi+0x3a0u)+ecx*0x70u;
        if(!decode_noise_channel(c,eax))return false;
    }
}

// 399C72 drives the original resumable subframe-header phases.
inline void read_subframe(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x399c72u,ebp);ebp=esp;esp-=0x14u;c.push(0x399c78u,ebx);
    ebx=u32(c.memory,ebp+8u);ecx=u32(c.memory,ebx+0x1cu);eax=0;
    compare_flags(c.abi,ecx,0u);const auto phase=ecx;
    c.push(0x399c83u,esi);esi=u32(c.memory,ebx);c.push(0x399c86u,edi);
    store(c.memory,c.observe,0x399c87u,ebp-0xcu,0u);
    store(c.memory,c.observe,0x399c8au,ebp-8u,0u);
    store(c.memory,c.observe,0x399c8du,ebp+8u,0u);
    const auto beginning=!phase?open_header(c):HeaderProgress::proceed;
    if(beginning==HeaderProgress::proceed) {
        if(phase>5u)compare_flags(c.abi,phase,signed_word(phase)<1?1u:5u);
        if((phase>1u || read_gain_index(c)) &&
            (phase>3u || read_spectral_header(c)) &&
            (phase>4u || stage_channel_runs(c)) &&
            (phase>5u || read_noise_header(c)))finish_header(c);
    }
    eax=beginning==HeaderProgress::bad_window?skip_packet:u32(c.memory,ebp+8u);
    edi=c.pop();esi=c.pop();ebx=c.pop();esp=ebp;ebp=c.pop();pop_return(c.memory,c.abi,8u);
}
} // namespace halo2::native_tu15_sound::pcm_subframe

namespace halo2::native_tu15_sound {
inline std::span<const Kernel> pcm_subframe_kernels() {
    using namespace pcm_subframe;
    static constexpr Kernel entries[]{
        {0x399c72u,source_eligibility::run<read_subframe>,{0xf9u,0u,0xffu},true},
        {0x394bcfu,source_eligibility::run<advance_windows>},
        {0x396149u,source_eligibility::run<coefficient_width>},
        {0x39971fu,source_eligibility::run<select_channel_tables>},
    };
    return entries;
}
} // namespace halo2::native_tu15_sound
