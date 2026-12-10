#pragma once

#include "audio/native_tu15_sound_eligibility.hpp"

namespace halo2::native_tu15_sound {
namespace pcm_parser {
using source_eligibility::Call;
using source_eligibility::compare_flags;
using source_eligibility::logic_flags;
using source_eligibility::low8;
using source_eligibility::low16;

inline void read_buffered(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x391979u,ebp);ebp=esp;
    eax=u32(c.memory,ebp+8u);
    c.push(0x39197fu,ebx);c.push(0x391980u,esi);
    esi=u32(c.memory,ecx+0x50u);
    if(!esi)throw FormatError("PCM buffered media read has a zero source block size");
    edx=eax%esi;
    const bool whole_block=u32(c.memory,ecx+0x88u)!=0;
    c.push(0x391995u,edi);
    edi=u32(c.memory,ebp+0xcu);
    eax=esi+(whole_block?0u:32u);
    store(c.memory,c.observe,0x39199eu,ebp+0xcu,edi);
    ebx=edx+edi;
    if(ebx>eax)store(c.memory,c.observe,0x3919aau,ebp+0xcu,esi-edx);
    const auto bounded=u8(c.memory,ecx+0x40u)&0x10u;
    logic_flags(c.abi,bounded);
    bool admitted=true;
    if(bounded) {
        eax=u32(c.memory,ecx+0x5cu)-u32(c.memory,ecx+0x4cu);
        esi=u32(c.memory,ebp+8u)+edi;
        compare_flags(c.abi,esi,eax);
        admitted=esi<=eax;
    }
    if(admitted) {
        Flags flags;
        eax=flags.plus(u32(c.memory,ecx+0x34u),edx,4u);
        c.abi.eflags=(c.abi.eflags&~0x8d5u)|flags.bits();
        edx=u32(c.memory,ebp+0x10u);
        store(c.memory,c.observe,0x3919ceu,edx,eax);
        eax=u32(c.memory,ebp+8u);
        store(c.memory,c.observe,0x3919d3u,ecx+0x38u,eax);
        eax=u32(c.memory,ebp+0xcu);
    } else {eax=0;logic_flags(c.abi,eax,4u);}
    edi=c.pop();esi=c.pop();ebx=c.pop();ebp=c.pop();
    pop_return(c.memory,c.abi,12u);
}

inline void read_media(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x391c21u,ebp);ebp=esp;
    c.push(0x391c24u,ecx);c.push(0x391c25u,ecx);c.push(0x391c26u,esi);
    esi=ecx;
    eax=u32(c.memory,esi+0x48u);
    logic_flags(c.abi,eax,4u);
    if(eax) {
        c.push(0x391c30u,u32(c.memory,ebp+0x10u));
        c.push(0x391c33u,u32(c.memory,ebp+0xcu));
        c.push(0x391c36u,u32(c.memory,ebp+8u));
        c.push(0x391c39u,u32(c.memory,esi+0x4cu));
        c.push(0x391c3cu,0x391c3eu);c.owner(0x391c3cu,eax,16u);
    } else {
        eax=esi+0x7cu;
        c.push(0x391c46u,eax);store(c.memory,c.observe,0x391c47u,ebp-4u,eax);
        c.push(0x391c4au,0x391c50u);c.owner(0x391c4au,u32(c.memory,0x41b680u),4u);
        ecx=u32(c.memory,esi+0xa4u);
        const auto count=u32(c.memory,ebp+0xcu);
        compare_flags(c.abi,count,ecx);
        if(count<=ecx) {
            eax=u32(c.memory,esi+0x40u);
            c.push(0x391c62u,ebx);ebx=u32(c.memory,ebp+8u);
            c.push(0x391c66u,edi);edx=eax+ecx;edi=edx-ebx;
            bool available=count<=edi;
            if(available && (ebx<eax || ebx>edx)) {
                c.push(0x391c7bu,0u);edi=esi+0xc4u;
                c.push(0x391c83u,u32(c.memory,edi));
                store(c.memory,c.observe,0x391c85u,esi+0x44u,ebx);
                c.push(0x391c88u,ecx);c.push(0x391c89u,u32(c.memory,esi+0x38u));
                ecx=esi;
                c.push(0x391c8eu,0x391c93u);c.owner(0x391c8eu,0x3916d3u,16u);
                compare_flags(c.abi,u32(c.memory,edi),0u);
                if(u32(c.memory,edi)) {
                    c.push(0x391c98u,1u);eax=ebp-8u;c.push(0x391c9du,eax);
                    eax=esi+0x64u;c.push(0x391ca1u,eax);c.push(0x391ca2u,u32(c.memory,esi+0x60u));
                    c.push(0x391ca5u,0x391caau);c.owner(0x391ca5u,0x2dbc9bu,16u);
                    available=eax!=0;
                    if(!available) {
                        c.push(0x391caeu,0x391cb3u);c.owner(0x391caeu,0x2dbc2eu,0u);
                        c.push(0x391cb3u,0x391cb8u);c.owner(0x391cb3u,0x2dbc2eu,0u);
                    }
                }
            }
            if(available) {
                eax=u32(c.memory,esi+0x38u)-u32(c.memory,esi+0x40u);
                ecx=u32(c.memory,ebp+0x10u);c.push(0x391cc5u,u32(c.memory,ebp-4u));
                Flags flags;eax=flags.plus(eax,ebx,4u);
                c.abi.eflags=(c.abi.eflags&~0x8d5u)|flags.bits();
                store(c.memory,c.observe,0x391ccau,ecx,eax);
                store(c.memory,c.observe,0x391cccu,esi+0x44u,ebx);
                c.push(0x391ccfu,0x391cd5u);c.owner(0x391ccfu,u32(c.memory,0x41b67cu),4u);
                eax=u32(c.memory,ebp+0xcu);
            } else {eax=0;logic_flags(c.abi,eax,4u);}
            edi=c.pop();ebx=c.pop();
        } else {eax=0;logic_flags(c.abi,eax,4u);}
    }
    esi=c.pop();esp=ebp;ebp=c.pop();
    pop_return(c.memory,c.abi,12u);
}

inline void read_dispatch(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x391dcau,ebp);ebp=esp;
    c.push(0x391dcdu,u32(c.memory,ebp+0x18u));
    ecx=u32(c.memory,ebp+0xcu);
    const auto mode=u32(c.memory,ecx+4u);
    compare_flags(c.abi,mode,1u);
    c.push(0x391dd7u,u32(c.memory,ebp+0x14u));
    c.push(0x391ddau,u32(c.memory,ebp+0x10u));
    if(mode==1u) {c.push(0x391ddfu,0x391de4u);read_media(c);}
    else {c.push(0x391de6u,0x391debu);read_buffered(c);}
    ebp=c.pop();pop_return(c.memory,c.abi,20u);
}

inline void request_bytes(Call &c,std::uint32_t decoder,std::uint32_t output,std::uint32_t count,
    const std::array<std::uint32_t,6> &sites) {
    c.abi.gp[0]=output;
    c.push(sites[0],output);c.push(sites[1],count);
    c.push(sites[2],u32(c.memory,decoder));c.push(sites[3],u32(c.memory,decoder+0xc0u));
    c.push(sites[4],decoder);c.push(sites[5],sites[5]+5u);
    c.owner(sites[5],0x391dcau,20u);
}

// Exact REPE CMPSD stopping position. Register state is observable at the
// next payload dispatch, including the first mismatching word's advances.
inline bool match_guid(Call &c,std::uint32_t expected,std::uint32_t actual) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    esi=expected;edi=actual;ecx=4;
    do {
        const auto want=u32(c.memory,esi),got=u32(c.memory,edi);
        compare_flags(c.abi,want,got);
        esi+=4u;edi+=4u;--ecx;
        if(want!=got)return false;
    }while(ecx);
    return true;
}

// Read the source's packed GUID with its original word/byte store order.
inline std::uint32_t copy_guid(Call &c,std::uint32_t source,std::uint32_t output,
    std::span<const std::uint32_t,11> sites) {
    unsigned offset=0;
    store(c.memory,c.observe,sites[0],output,u32(c.memory,source));offset+=4;
    for(unsigned i=1;i<3;++i,offset+=2)
        store16(c.memory,c.observe,sites[i],output+offset,u16(c.memory,source+offset));
    for(unsigned i=3;i<sites.size();++i,++offset)
        store8(c.memory,c.observe,sites[i],output+offset,u8(c.memory,source+offset));
    return source+16u;
}

inline void header(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x392dc0u,ebp);ebp=esp;esp-=0x1cu;
    c.push(0x392dc6u,ebx);ebx=u32(c.memory,ebp+8u);
    logic_flags(c.abi,ebx,4u);
    if(!ebx) {c.push(0x392dceu,2u);eax=c.pop();}
    else {
        request_bytes(c,ebx,ebp-4u,30u,{0x392dd8u,0x392dd9u,0x392ddbu,0x392dddu,0x392de3u,0x392de4u});
        compare_flags(c.abi,eax,30u);
        if(eax!=30u) {c.push(0x392deeu,3u);eax=c.pop();}
        else {
            store(c.memory,c.observe,0x392df5u,ebx,u32(c.memory,ebx)+30u);
            eax=u32(c.memory,ebp-4u);ecx=u32(c.memory,eax);
            c.push(0x392dfdu,esi);c.push(0x392dfeu,edi);
            c.push(0x392dffu,4u);
            constexpr std::array sites{0x392e01u,0x392e12u,0x392e1eu,0x392e28u,0x392e31u,0x392e3au,
                0x392e43u,0x392e4cu,0x392e55u,0x392e5eu,0x392e67u};
            ecx=c.pop();eax=copy_guid(c,eax,ebp-0x1cu,sites);
            store(c.memory,c.observe,0x392e6cu,ebp-0xcu,u32(c.memory,eax));
            store(c.memory,c.observe,0x392e78u,ebp-8u,u32(c.memory,eax+4u));
            eax+=28u-16u;
            const auto first=u8(c.memory,eax++);
            store8(c.memory,c.observe,0x392e7eu,ebp+0xbu,first);
            edx=0;
            bool valid=match_guid(c,0x39c67cu,ebp-0x1cu);
            edi=c.pop();store(c.memory,c.observe,0x392e8eu,ebp-4u,eax);esi=c.pop();
            if(valid) {
                compare_flags(c.abi,first,1u,1u);valid=first==1u;
                if(valid) {const auto second=u8(c.memory,eax);compare_flags(c.abi,second,2u,1u);valid=second==2u;}
            }
            if(valid) {
                eax=u32(c.memory,ebp-0xcu);store(c.memory,c.observe,0x392ea2u,ebx+8u,eax);
                eax=0;logic_flags(c.abi,eax,4u);
            } else {c.push(0x392ea9u,4u);eax=c.pop();}
        }
    }
    ebx=c.pop();esp=ebp;ebp=c.pop();
    pop_return(c.memory,c.abi,8u);
}

inline void object_header(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x392d09u,ebp);ebp=esp;
    c.push(0x392d0cu,esi);esi=u32(c.memory,ebp+8u);
    logic_flags(c.abi,esi,4u);
    if(!esi) {c.push(0x392d14u,2u);eax=c.pop();}
    else {
        request_bytes(c,esi,ebp+8u,24u,{0x392d1bu,0x392d1cu,0x392d1eu,0x392d20u,0x392d26u,0x392d27u});
        compare_flags(c.abi,eax,24u);
        if(eax!=24u) {c.push(0x392d31u,3u);eax=c.pop();}
        else {
            store(c.memory,c.observe,0x392d39u,esi,u32(c.memory,esi)+24u);
            eax=u32(c.memory,ebp+8u);ecx=u32(c.memory,ebp+0xcu);
            constexpr std::array sites{0x392d4au,0x392d54u,0x392d60u,0x392d6au,0x392d73u,0x392d7cu,
                0x392d85u,0x392d8eu,0x392d97u,0x392d9du,0x392da6u};
            eax=copy_guid(c,eax,ecx,sites);
            ecx=u32(c.memory,ebp+0x10u);
            store(c.memory,c.observe,0x392dacu,ebp+8u,eax);
            edx=u32(c.memory,eax);store(c.memory,c.observe,0x392db1u,ecx,edx);
            eax=u32(c.memory,eax+4u);store(c.memory,c.observe,0x392db6u,ecx+4u,eax);
            eax=0;logic_flags(c.abi,eax,4u);
        }
    }
    esi=c.pop();ebp=c.pop();pop_return(c.memory,c.abi,12u);
}

// The unsigned high word is scaled at x87 precision, rounded to single
// precision and truncated by CVTTSS2SI before adding the low-word quotient.
inline void duration(M &m,Abi &a,FP fp,const O &observe,const Services &services) {
    Call c{m,a,observe,services};
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=a.gp;
    c.push(0x392c5du,ebp);ebp=esp;c.push(0x392c60u,ecx);
    eax=u32(m,ebp+0xcu);
    const auto high=std::bit_cast<std::int32_t>(eax);
    c.push(0x392c69u,esi);
    const auto scale=f32(m,0x421378u);
    float single{};
    std::uint16_t status{};
    if(a.x87_depth>=8)throw FormatError("PCM header duration has no available source x87 slot");
    Floating floating(a,fp);
    if(high<0) {
        const auto correction=f32(m,0x46a0c8u);
        asm volatile("fildl %2\n\tfadds %4\n\tfmuls %3\n\tfstps %0\n\tfnstsw %1"
            :"=m"(single),"=m"(status):"m"(high),"m"(scale),"m"(correction):"st");
    } else {
        asm volatile("fildl %2\n\tfmuls %3\n\tfstps %0\n\tfnstsw %1"
            :"=m"(single),"=m"(status):"m"(high),"m"(scale):"st");
    }
    a.x87_status=std::uint16_t((a.x87_status&~0x200u)|(status&0x200u));
    c.push(0x392c78u,ecx);store(m,observe,0x392c79u,esp,std::bit_cast<std::uint32_t>(single));
    c.push(0x392c7cu,0x392c81u);
    ecx=std::uint32_t(_mm_cvttss_si32(_mm_set_ss(single)));
    pop_return(m,a,4u);
    eax=u32(m,ebp+8u);edx=eax%10000u;eax/=10000u;
    esi=c.pop();
    Flags flags;eax=flags.plus(eax,ecx,4u);a.eflags=(a.eflags&~0x8d5u)|flags.bits();
    esp=ebp;ebp=c.pop();pop_return(m,a,8u);
}

inline void file_properties(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x392eb1u,ebp);ebp=esp;esp-=0x18u;
    c.push(0x392eb7u,esi);esi=u32(c.memory,ebp+8u);
    logic_flags(c.abi,esi,4u);
    if(!esi) {c.push(0x392ebfu,2u);eax=c.pop();}
    else {
        const auto bytes=u32(c.memory,ebp+0xcu)-24u;
        store(c.memory,c.observe,0x392ec3u,ebp+0xcu,bytes);
        compare_flags(c.abi,bytes,80u);
        bool available=bytes>=80u;
        if(available) {
            request_bytes(c,esi,ebp+8u,80u,{0x392ed0u,0x392ed1u,0x392ed3u,0x392ed5u,0x392edbu,0x392edcu});
            compare_flags(c.abi,eax,80u);available=eax==80u;
        }
        if(!available) {c.push(0x392ee6u,3u);eax=c.pop();}
        else {
            eax=u32(c.memory,ebp+8u)+0x20u;store(c.memory,c.observe,0x392ef1u,ebp+8u,eax);
            ecx=u32(c.memory,eax+4u);edx=u32(c.memory,eax);
            eax+=0x10u;store(c.memory,c.observe,0x392efcu,ebp+8u,eax);
            store(c.memory,c.observe,0x392effu,ebp-0xcu,ecx);
            ecx=u32(c.memory,eax);eax+=8u;store(c.memory,c.observe,0x392f07u,ebp-8u,ecx);
            ecx=u32(c.memory,eax-4u);store(c.memory,c.observe,0x392f0du,ebp+8u,eax);
            c.push(0x392f10u,ebx);store(c.memory,c.observe,0x392f11u,ebp-4u,ecx);
            ecx=u32(c.memory,eax+4u);c.push(0x392f17u,edi);edi=u32(c.memory,eax);
            eax+=0xcu;store(c.memory,c.observe,0x392f1du,ebp+8u,eax);
            ebx=u32(c.memory,eax);eax+=4u;store(c.memory,c.observe,0x392f25u,ebp+8u,eax);
            store(c.memory,c.observe,0x392f28u,ebp-0x14u,ecx);
            ecx=u32(c.memory,eax);eax+=8u;store(c.memory,c.observe,0x392f32u,ebp+8u,eax);
            if(ebx==ecx && (edx || u32(c.memory,ebp-0xcu))) {
                c.push(0x392f40u,u32(c.memory,ebp-4u));
                store(c.memory,c.observe,0x392f43u,esi+0xcu,ecx);
                c.push(0x392f46u,u32(c.memory,ebp-8u));
                store(c.memory,c.observe,0x392f49u,esi+0x14u,edx);
                c.push(0x392f4cu,0x392f51u);c.owner(0x392f4cu,0x392c5du,8u);
                store(c.memory,c.observe,0x392f51u,esi+0x18u,eax);
                eax=u32(c.memory,ebp+0xcu);
                store(c.memory,c.observe,0x392f57u,esi,u32(c.memory,esi)+eax);
                store(c.memory,c.observe,0x392f59u,esi+0x1cu,edi);
                eax=0;logic_flags(c.abi,eax,4u);
            } else {
                Flags flags;eax=flags.increment(0u,4u,false);
                c.abi.eflags=(c.abi.eflags&~0x8d5u)|flags.bits();
            }
            edi=c.pop();ebx=c.pop();
        }
    }
    esi=c.pop();esp=ebp;ebp=c.pop();pop_return(c.memory,c.abi,12u);
}

inline void content_description(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x393467u,ebp);ebp=esp;
    c.push(0x39346au,esi);esi=u32(c.memory,ebp+8u);
    logic_flags(c.abi,esi,4u);
    if(!esi) {c.push(0x393472u,2u);eax=c.pop();}
    else {
        c.push(0x39347au,edi);edi=u32(c.memory,ebp+0xcu)-24u;
        compare_flags(c.abi,edi,10u);
        bool available=edi>=10u;
        if(available) {
            request_bytes(c,esi,ebp+8u,10u,{0x39348eu,0x39348fu,0x393491u,0x393493u,0x393499u,0x39349au});
            compare_flags(c.abi,eax,10u);available=eax==10u;
        }
        if(!available) {c.push(0x393486u,3u);eax=c.pop();}
        else {
            eax=u32(c.memory,ebp+8u);
            low16(ecx,u16(c.memory,eax));store16(c.memory,c.observe,0x3934aau,esi+0x9cu,ecx);
            c.push(0x3934b1u,2u);ecx=c.pop();eax+=ecx;
            store(c.memory,c.observe,0x3934b6u,ebp+8u,eax);
            constexpr std::array sites{std::array{0x3934beu,0x3934c1u},std::array{0x3934cdu,0x3934d0u},
                std::array{0x3934dcu,0x3934dfu}};
            unsigned field=0x9eu;
            for(const auto [cursor,write]:sites) {
                low16(edx,u16(c.memory,eax));eax+=ecx;
                store(c.memory,c.observe,cursor,ebp+8u,eax);
                store16(c.memory,c.observe,write,esi+field,edx);field+=2u;
            }
            low16(eax,u16(c.memory,eax));store16(c.memory,c.observe,0x3934e9u,esi+0xa4u,eax);
            eax=u32(c.memory,esi);ecx=eax+10u;eax+=edi;
            store(c.memory,c.observe,0x3934f7u,esi,eax);
            store(c.memory,c.observe,0x3934f9u,esi+0x98u,ecx);
            eax=0;logic_flags(c.abi,eax,4u);
        }
        edi=c.pop();
    }
    esi=c.pop();ebp=c.pop();pop_return(c.memory,c.abi,8u);
}

inline void parse(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x39393au,ebp);ebp=esp;esp-=0x18u;
    c.push(0x393940u,ebx);ebx=u32(c.memory,ebp+8u);
    c.push(0x393944u,esi);esi=0;compare_flags(c.abi,ebx,esi);
    if(!ebx) {c.push(0x39394bu,2u);eax=c.pop();}
    else {
        c.push(0x393953u,u32(c.memory,ebp+0xcu));
        store(c.memory,c.observe,0x393956u,ebx,esi);c.push(0x393958u,ebx);
        store(c.memory,c.observe,0x393959u,ebx+0x98u,esi);
        for(unsigned i=0;i<5u;++i)store16(c.memory,c.observe,0x39395fu+i*7u,ebx+0x9cu+i*2u,esi);
        c.push(0x393982u,0x393987u);header(c);
        compare_flags(c.abi,eax,esi);
        if(eax==esi) {
            eax=u32(c.memory,ebx+8u)+50u;
            store(c.memory,c.observe,0x39398fu,ebx+8u,eax);
            const auto cursor=u32(c.memory,ebx);
            compare_flags(c.abi,cursor,eax);c.push(0x393998u,edi);
            store(c.memory,c.observe,0x393999u,ebx+0x20u,eax);
            const bool remaining=cursor<eax;
            if(!remaining) {eax=0;logic_flags(c.abi,eax,4u);}
            while(remaining) {
                esi=0;eax=ebp-8u;c.push(0x3939a9u,eax);
                eax=ebp-0x18u;c.push(0x3939adu,eax);c.push(0x3939aeu,ebx);
                c.push(0x3939afu,0x3939b4u);object_header(c);
                compare_flags(c.abi,eax,esi);
                if(eax!=esi)break;
                c.push(0x3939bcu,4u);eax=c.pop();
                std::uint32_t child{},site{};
                bool wants_policy=false;
                const auto policy=u32(c.memory,ebp+0xcu);
                edx=0;
                if(match_guid(c,0x39c68cu,ebp-0x18u)) {child=0x392eb1u;site=0x3939d6u;wants_policy=true;}
                else if(match_guid(c,0x39c69cu,ebp-0x18u) || match_guid(c,0x39c74cu,ebp-0x18u)) {
                    child=0x392f6au;site=0x393a86u;wants_policy=true;
                } else if(match_guid(c,0x39c70cu,ebp-0x18u)) {child=0x393261u;site=0x393a18u;}
                else if(match_guid(c,0x39c6acu,ebp-0x18u)) {child=0x393467u;site=0x393a33u;}
                else if(match_guid(c,0x39c71cu,ebp-0x18u)) {
                    compare_flags(c.abi,policy,edx);
                    if(policy) {child=0x393507u;site=0x393a53u;}
                } else {
                    eax=0;
                    if(match_guid(c,0x39c73cu,ebp-0x18u)) {child=0x393859u;site=0x393a78u;}
                }
                if(child) {
                    if(wants_policy)c.push(site-7u,policy);
                    c.push(site-4u,u32(c.memory,ebp-8u));c.push(site-1u,ebx);
                    c.push(site,site+5u);c.owner(site,child,wants_policy?12u:8u);
                    logic_flags(c.abi,eax,4u);
                    if(eax)break;
                } else {
                    eax=u32(c.memory,ebp-8u)-24u;
                    store(c.memory,c.observe,0x393a60u,ebx,u32(c.memory,ebx)+eax);
                }
                eax=u32(c.memory,ebx);
                const auto end=u32(c.memory,ebx+0x20u);
                compare_flags(c.abi,eax,end);
                if(eax>=end) {eax=0;logic_flags(c.abi,eax,4u);break;}
            }
            edi=c.pop();
        }
    }
    esi=c.pop();ebx=c.pop();esp=ebp;ebp=c.pop();pop_return(c.memory,c.abi,8u);
}
} // namespace pcm_parser

inline std::span<const Kernel> pcm_parser_kernels() {
    using namespace pcm_parser;
    using source_eligibility::run;
    static constexpr Kernel entries[]{
        {0x391979u,run<read_buffered>},
        {0x391c21u,run<read_media>,{0xf9u,0u,0u},true},
        {0x391dcau,run<read_dispatch>,{0xf9u,0u,0u},true},
        {0x392c5du,duration},
        {0x392dc0u,run<header>,{0xf9u,0u,0u},true},
        {0x392d09u,run<object_header>,{0xf9u,0u,0u},true},
        {0x392eb1u,run<file_properties>,{0xf9u,0u,0u},true},
        {0x393467u,run<content_description>,{0xf9u,0u,0u},true},
        {0x39393au,run<parse>,{0xf9u,0u,0u},true},
    };
    return entries;
}
} // namespace halo2::native_tu15_sound
