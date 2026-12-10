#pragma once

#include "audio/native_tu15_sound_sdk_buffer_storage.hpp"
#include "audio/native_tu15_sound_sdk_stream_lifecycle.hpp"

namespace halo2::native_tu15_sound::sdk_buffer_restart {
using source_eligibility::Call;
using source_eligibility::compare_flags;
using source_eligibility::logic_flags;
using source_eligibility::low16;
using sdk_packet_dma::save_flags;

// 38C5CE combines the sample storage byte offset with the selected DMA page.
inline void set_sample_address(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    Flags flags;
    c.visit(0x38c5ceu);c.push(0x38c5ceu,ebp);
    c.visit(0x38c5cfu);ebp=esp;
    c.visit(0x38c5d1u);c.push(0x38c5d1u,ecx);
    c.visit(0x38c5d2u);c.push(0x38c5d2u,ecx);
    c.visit(0x38c5d3u);logic_flags(c.abi,0u,4u);store(c.memory,c.observe,0x38c5d3u,ebp-4u,0u);
    c.visit(0x38c5d7u);c.push(0x38c5d7u,esi);
    c.visit(0x38c5d8u);esi=ecx;
    c.visit(0x38c5dau);ecx=ebp-8u;
    c.visit(0x38c5ddu);c.push(0x38c5ddu,0x38c5e2u);sdk_stop::enter_device_scope(c);
    c.visit(0x38c5e2u);eax=u32(c.memory,esi+0x80u);
    c.visit(0x38c5e8u);const auto fixed_page=u8(c.memory,eax+0xau)&0x18u;logic_flags(c.abi,fixed_page);
    c.visit(0x38c5ecu);
    if(fixed_page) {
        c.visit(0x38c5eeu);ecx=u32(c.memory,eax+0xbcu);
        c.visit(0x38c5f4u);ecx&=0xfffu;logic_flags(c.abi,ecx,4u);
        c.visit(0x38c5fau);eax=0x7ffu;
        c.visit(0x38c5ffu);
    } else {
        c.visit(0x38c601u);eax=u32(c.memory,eax+0xbcu);
        c.visit(0x38c607u);ecx=u32(c.memory,ebp+8u);
        c.visit(0x38c60au);edx=0xfffu;
        c.visit(0x38c60fu);eax&=edx;logic_flags(c.abi,eax,4u);
        c.visit(0x38c611u);ecx=flags.plus(ecx,eax,4u);save_flags(c,flags);
        c.visit(0x38c613u);eax=u32(c.memory,esi+0x84u);
        c.visit(0x38c619u);eax=u16(c.memory,eax+8u);
        c.visit(0x38c61du);c.push(0x38c61du,edi);
        c.visit(0x38c61eu);edi=ecx;
        c.visit(0x38c620u);flags.load(c.abi.eflags);edi=flags.right(edi,12u,4u,false);save_flags(c,flags);
        c.visit(0x38c623u);eax=flags.plus(eax,edi,4u);save_flags(c,flags);
        c.visit(0x38c625u);ecx&=edx;logic_flags(c.abi,ecx,4u);
        c.visit(0x38c627u);edi=c.pop();
    }
    c.visit(0x38c628u);flags.load(c.abi.eflags);eax=flags.shift(eax,12u,4u);save_flags(c,flags);
    c.visit(0x38c62bu);eax|=ecx;logic_flags(c.abi,eax,4u);
    c.visit(0x38c62du);ecx=ebp-8u;
    c.visit(0x38c630u);store(c.memory,c.observe,0x38c630u,esi+0x154u,eax);
    c.visit(0x38c636u);c.push(0x38c636u,0x38c63bu);sdk_stop::leave_device_scope(c);
    c.visit(0x38c63bu);esi=c.pop();
    c.visit(0x38c63cu);esp=ebp;ebp=c.pop();
    c.visit(0x38c63du);pop_return(c.memory,c.abi,4u);
}

inline void attach_mapped_samples(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    Flags flags;
    c.visit(0x38cc5eu);c.push(0x38cc5eu,esi);
    c.visit(0x38cc5fu);esi=ecx;
    c.visit(0x38cc61u);c.push(0x38cc61u,edi);
    c.visit(0x38cc62u);ecx=esi+0x12u;
    c.visit(0x38cc65u);edx=0x100u;
    c.visit(0x38cc6au);edi=0;logic_flags(c.abi,edi,4u);
    c.visit(0x38cc6cu);const auto bound=u16(c.memory,ecx)&edx;logic_flags(c.abi,bound,2u);
    c.visit(0x38cc6fu);
    if(!bound) {
        c.visit(0x38cc71u);c.push(0x38cc71u,0x38cc76u);sdk_packet::update_voice_flags<true>(c);
        c.visit(0x38cc76u);eax=u32(c.memory,esi+0x80u);
        c.visit(0x38cc7cu);c.push(0x38cc7cu,u32(c.memory,eax+0xc0u));
        c.visit(0x38cc82u);ecx=u32(c.memory,esi+8u);
        c.visit(0x38cc85u);c.push(0x38cc85u,u32(c.memory,eax+0xbcu));
        c.visit(0x38cc8bu);ecx=flags.plus(ecx,0x60u,4u);save_flags(c,flags);
        c.visit(0x38cc8eu);c.push(0x38cc8eu,0x38cc93u);sdk_buffer_storage::retain_buffer_mapping(c);
        c.visit(0x38cc93u);logic_flags(c.abi,eax,4u);
        c.visit(0x38cc95u);store(c.memory,c.observe,0x38cc95u,esi+0x84u,eax);
        c.visit(0x38cc9bu);
        if(eax) {
            c.visit(0x38ccaeu);eax=u32(c.memory,esi+0x80u);
            c.visit(0x38ccb4u);c.push(0x38ccb4u,u32(c.memory,eax+0xc4u));
            c.visit(0x38ccbau);ecx=esi;
            c.visit(0x38ccbcu);c.push(0x38ccbcu,0x38ccc1u);set_sample_address(c);
            c.visit(0x38ccc1u);
        } else {
            c.visit(0x38cc9du);ecx=esi;
            c.visit(0x38cc9fu);edi=0x8007000eu;
            c.visit(0x38cca4u);c.push(0x38cca4u,0x38cca9u);c.owner(0x38cca4u,0x38c640u,0u);
        }
    }
    c.visit(0x38cca9u);eax=edi;
    c.visit(0x38ccabu);edi=c.pop();
    c.visit(0x38ccacu);esi=c.pop();
    c.visit(0x38ccadu);pop_return(c.memory,c.abi);
}

inline void attach_fixed_samples(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    Flags flags;
    c.visit(0x38ccc3u);c.push(0x38ccc3u,edi);
    c.visit(0x38ccc4u);edi=ecx;
    c.visit(0x38ccc6u);ecx=edi+0x12u;
    c.visit(0x38ccc9u);edx=0x100u;
    c.visit(0x38ccceu);const auto bound=u16(c.memory,ecx)&edx;logic_flags(c.abi,bound,2u);
    c.visit(0x38ccd1u);
    if(!bound) {
        c.visit(0x38ccd3u);c.push(0x38ccd3u,esi);
        c.visit(0x38ccd4u);c.push(0x38ccd4u,0x38ccd9u);sdk_packet::update_voice_flags<true>(c);
        c.visit(0x38ccd9u);c.push(0x38ccd9u,0x20u);
        c.visit(0x38ccdbu);ecx=edi;
        c.visit(0x38ccddu);c.push(0x38ccddu,0x38cce2u);sdk_packet_dma::samples_to_bytes(c);
        c.visit(0x38cce2u);esi=edi+0x80u;
        c.visit(0x38cce8u);ecx=u32(c.memory,esi);
        c.visit(0x38cceau);edx=u32(c.memory,ecx+0xd4u);
        c.visit(0x38ccf0u);edx=flags.minus(edx,0xbu,4u);save_flags(c,flags);
        c.visit(0x38ccf3u);edx*=eax;
        c.visit(0x38ccf6u);edx=flags.plus(edx,u32(c.memory,0x391410u),4u);save_flags(c,flags);
        c.visit(0x38ccfcu);c.push(0x38ccfcu,eax);
        c.visit(0x38ccfdu);c.push(0x38ccfdu,edx);
        c.visit(0x38ccfeu);c.push(0x38ccfeu,0x38cd03u);sdk_buffer_storage::set_buffer_storage(c);
        c.visit(0x38cd03u);eax=u32(c.memory,esi);
        c.visit(0x38cd05u);c.push(0x38cd05u,u32(c.memory,eax+0xc4u));
        c.visit(0x38cd0bu);ecx=edi;
        c.visit(0x38cd0du);c.push(0x38cd0du,0x38cd12u);set_sample_address(c);
        c.visit(0x38cd12u);esi=c.pop();
    }
    c.visit(0x38cd13u);edi=c.pop();
    c.visit(0x38cd14u);pop_return(c.memory,c.abi);
}

// 38CDB4 keeps the activation status unless sample mapping itself fails.
inline void prepare_buffer(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.visit(0x38cdb4u);c.push(0x38cdb4u,esi);
    c.visit(0x38cdb5u);c.push(0x38cdb5u,edi);
    c.visit(0x38cdb6u);esi=ecx;
    c.visit(0x38cdb8u);c.push(0x38cdb8u,0x38cdbdu);c.owner(0x38cdb8u,0x38bb89u,0u);
    c.visit(0x38cdbdu);edi=eax;
    c.visit(0x38cdbfu);logic_flags(c.abi,edi,4u);
    c.visit(0x38cdc1u);
    if(std::bit_cast<std::int32_t>(edi)>=0) {
        c.visit(0x38cdc3u);eax=u32(c.memory,esi+0x80u);
        c.visit(0x38cdc9u);ecx=u32(c.memory,eax+8u);
        c.visit(0x38cdccu);const auto special=(ecx>>8u)&0x20u;logic_flags(c.abi,special);
        c.visit(0x38cdcfu);
        if(!special) {
            c.visit(0x38cdd1u);const auto fixed=ecx&0x180000u;logic_flags(c.abi,fixed,4u);
            c.visit(0x38cdd7u);
            if(fixed) {
                c.visit(0x38cdd9u);ecx=esi;
                c.visit(0x38cddbu);c.push(0x38cddbu,0x38cde0u);attach_fixed_samples(c);
                c.visit(0x38cde0u);
            } else {
                c.visit(0x38cde2u);const auto data=u32(c.memory,eax+0xbcu);compare_flags(c.abi,data,0u);
                c.visit(0x38cde9u);
                if(data) {
                    c.visit(0x38cdebu);const auto extent=u32(c.memory,eax+0xc0u);compare_flags(c.abi,extent,0u);
                    c.visit(0x38cdf2u);
                    if(extent) {
                        c.visit(0x38cdf4u);ecx=esi;
                        c.visit(0x38cdf6u);c.push(0x38cdf6u,0x38cdfbu);attach_mapped_samples(c);
                        c.visit(0x38cdfbu);edi=eax;
                    }
                }
            }
        }
    }
    c.visit(0x38cdfdu);eax=edi;
    c.visit(0x38cdffu);edi=c.pop();
    c.visit(0x38ce00u);esi=c.pop();
    c.visit(0x38ce01u);pop_return(c.memory,c.abi);
}

struct FifoWaitSites {
    std::uint32_t read, shift, compare, branch;
};

inline void wait_for_commands(Call &c,FifoWaitSites sites,std::uint32_t &available,std::uint32_t required) {
    Flags flags;
    do {
        c.visit(sites.read);available=u32(c.memory,0xfe820010u);
        c.visit(sites.shift);flags.load(c.abi.eflags);available=flags.right(available,2u,4u,false);save_flags(c,flags);
        c.visit(sites.compare);compare_flags(c.abi,available,required);
        c.visit(sites.branch);
    } while(available<required);
}

// 38C683 applies the authored loop or extent, programs every hardware slot,
// and only then starts the voice and cancels the pending release callback.
inline void start_at_buffer_origin(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    Flags flags;
    c.visit(0x38c683u);c.push(0x38c683u,ebp);
    c.visit(0x38c684u);ebp=esp;
    c.visit(0x38c686u);esp=flags.minus(esp,0x10u,4u);save_flags(c,flags);
    c.visit(0x38c689u);logic_flags(c.abi,0u,4u);store(c.memory,c.observe,0x38c689u,ebp-0xcu,0u);
    c.visit(0x38c68du);c.push(0x38c68du,ebx);
    c.visit(0x38c68eu);c.push(0x38c68eu,esi);
    c.visit(0x38c68fu);esi=ecx;
    c.visit(0x38c691u);c.push(0x38c691u,edi);
    c.visit(0x38c692u);ecx=ebp-0x10u;
    c.visit(0x38c695u);c.push(0x38c695u,0x38c69au);sdk_stop::enter_device_scope(c);
    c.visit(0x38c69au);const auto looping=u8(c.memory,ebp+8u)&1u;logic_flags(c.abi,looping);
    c.visit(0x38c69eu);ecx=esi;
    c.visit(0x38c6a0u);
    if(looping) {
        c.visit(0x38c6a2u);const auto requested=u8(c.memory,esi+0x17u)|2u;
        logic_flags(c.abi,requested);store8(c.memory,c.observe,0x38c6a2u,esi+0x17u,requested);
        c.visit(0x38c6a6u);edi=u32(c.memory,esi+0x80u);
        c.visit(0x38c6acu);ebx=u32(c.memory,edi+0xccu);
        c.visit(0x38c6b2u);c.push(0x38c6b2u,ebx);
        c.visit(0x38c6b3u);c.push(0x38c6b3u,0x38c6b8u);sdk_packet_dma::bytes_to_samples(c);
        c.visit(0x38c6b8u);store(c.memory,c.observe,0x38c6b8u,ebp-4u,eax);
        c.visit(0x38c6bbu);eax=u32(c.memory,edi+0xd0u);
        c.visit(0x38c6c1u);eax=flags.plus(eax,ebx,4u);save_flags(c,flags);
        c.visit(0x38c6c3u);c.push(0x38c6c3u,eax);
        c.visit(0x38c6c4u);ecx=esi;
        c.visit(0x38c6c6u);c.push(0x38c6c6u,0x38c6cbu);sdk_packet_dma::bytes_to_samples(c);
        c.visit(0x38c6cbu);ecx=esi+0x12u;
        c.visit(0x38c6ceu);low16(edx,0x200u);
        c.visit(0x38c6d2u);ebx=eax;
        c.visit(0x38c6d4u);c.push(0x38c6d4u,0x38c6d9u);sdk_packet::update_voice_flags<true>(c);
        c.visit(0x38c6d9u);
    } else {
        c.visit(0x38c6dbu);eax=u32(c.memory,esi+0x80u);
        c.visit(0x38c6e1u);const auto requested=u8(c.memory,esi+0x17u)&0xfdu;
        logic_flags(c.abi,requested);store8(c.memory,c.observe,0x38c6e1u,esi+0x17u,requested);
        c.visit(0x38c6e5u);c.push(0x38c6e5u,u32(c.memory,eax+0xc8u));
        c.visit(0x38c6ebu);logic_flags(c.abi,0u,4u);store(c.memory,c.observe,0x38c6ebu,ebp-4u,0u);
        c.visit(0x38c6efu);c.push(0x38c6efu,0x38c6f4u);sdk_packet_dma::bytes_to_samples(c);
        c.visit(0x38c6f4u);ecx=esi+0x12u;
        c.visit(0x38c6f7u);low16(edx,0xfdffu);
        c.visit(0x38c6fbu);ebx=eax;
        c.visit(0x38c6fdu);c.push(0x38c6fdu,0x38c702u);sdk_packet::update_voice_flags<false>(c);
    }
    c.visit(0x38c702u);eax=u32(c.memory,esi+0x80u);
    c.visit(0x38c708u);eax=u8(c.memory,eax+0xfu);
    c.visit(0x38c70cu);flags.load(c.abi.eflags);eax=flags.shift(eax,1u,4u);save_flags(c,flags);
    c.visit(0x38c70eu);c.push(0x38c70eu,8u);
    c.visit(0x38c710u);edx=0u;
    c.visit(0x38c711u);ecx=c.pop();
    c.visit(0x38c712u);edx=eax%ecx;eax/=ecx;
    c.visit(0x38c714u);ecx=u8(c.memory,esi+0x64u);
    c.visit(0x38c718u);edx=ecx;
    c.visit(0x38c71au);flags.load(c.abi.eflags);ebx=flags.increment(ebx,4u,true);save_flags(c,flags);
    c.visit(0x38c71bu);edx=flags.shift(edx,3u,4u);save_flags(c,flags);
    c.visit(0x38c71eu);store(c.memory,c.observe,0x38c71eu,ebp-8u,eax);
    wait_for_commands(c,{0x38c721u,0x38c726u,0x38c729u,0x38c72bu},eax,edx);
    c.visit(0x38c72du);eax=0u;logic_flags(c.abi,eax,4u);
    c.visit(0x38c72fu);logic_flags(c.abi,ecx,4u);
    c.visit(0x38c731u);
    if(ecx) {
        c.visit(0x38c733u);ecx=u32(c.memory,ebp+8u);
        c.visit(0x38c736u);ecx&=2u;logic_flags(c.abi,ecx,4u);
        c.visit(0x38c739u);store(c.memory,c.observe,0x38c739u,ebp+8u,ecx);
        c.visit(0x38c73cu);edi=0u;logic_flags(c.abi,edi,4u);
        c.visit(0x38c73eu);edx=esi+0xcu;
        do {
            c.visit(0x38c741u);logic_flags(c.abi,eax,4u);
            c.visit(0x38c743u);ecx=u16(c.memory,edx);
            c.visit(0x38c746u);store(c.memory,c.observe,0x38c746u,0xfe8202f8u,ecx);
            c.visit(0x38c74cu);store(c.memory,c.observe,0x38c74cu,0xfe8202fcu,1u);
            c.visit(0x38c756u);ecx=u32(c.memory,esi+0x14u);
            c.visit(0x38c759u);
            if(eax) {c.visit(0x38c75bu);ecx|=0x400000u;logic_flags(c.abi,ecx,4u);}
            c.visit(0x38c761u);store(c.memory,c.observe,0x38c761u,0xfe820304u,ecx);
            c.visit(0x38c767u);ecx=u32(c.memory,esi+0x154u);
            c.visit(0x38c76du);ecx=flags.plus(ecx,edi,4u);save_flags(c,flags);
            c.visit(0x38c76fu);store(c.memory,c.observe,0x38c76fu,0xfe8203a0u,ecx);
            c.visit(0x38c775u);ecx=u32(c.memory,ebp-4u);
            c.visit(0x38c778u);store(c.memory,c.observe,0x38c778u,0xfe8203dcu,ebx);
            c.visit(0x38c77eu);store(c.memory,c.observe,0x38c77eu,0xfe8203a4u,ecx);
            c.visit(0x38c784u);ecx=0u;logic_flags(c.abi,ecx,4u);
            c.visit(0x38c786u);const auto reset=u32(c.memory,ebp+8u);compare_flags(c.abi,reset,ecx);
            c.visit(0x38c789u);
            if(reset) {c.visit(0x38c78bu);store(c.memory,c.observe,0x38c78bu,0xfe8203d8u,ecx);}
            c.visit(0x38c791u);edi=flags.plus(edi,u32(c.memory,ebp-8u),4u);save_flags(c,flags);
            c.visit(0x38c794u);store(c.memory,c.observe,0x38c794u,0xfe8202fcu,ecx);
            c.visit(0x38c79au);ecx=u8(c.memory,esi+0x64u);
            c.visit(0x38c79eu);eax=flags.increment(eax,4u,false);save_flags(c,flags);
            c.visit(0x38c79fu);edx=flags.increment(edx,4u,false);save_flags(c,flags);
            c.visit(0x38c7a0u);edx=flags.increment(edx,4u,false);save_flags(c,flags);
            c.visit(0x38c7a1u);compare_flags(c.abi,eax,ecx);
            c.visit(0x38c7a3u);
        } while(eax<ecx);
    }
    c.visit(0x38c7a5u);ecx=ebp-0x10u;
    c.visit(0x38c7a8u);c.push(0x38c7a8u,0x38c7adu);sdk_stop::leave_device_scope(c);
    c.visit(0x38c7adu);ecx=esi;
    c.visit(0x38c7afu);c.push(0x38c7afu,0x38c7b4u);c.owner(0x38c7afu,0x38c3e3u,0u);
    c.visit(0x38c7b4u);eax=u32(c.memory,esi);
    c.visit(0x38c7b6u);c.push(0x38c7b6u,1u);
    c.visit(0x38c7b8u);ecx=esi;
    c.visit(0x38c7bau);const auto cancel=u32(c.memory,eax+0x20u);
    c.push(0x38c7bau,0x38c7bdu);c.owner(0x38c7bau,cancel,4u);
    c.visit(0x38c7bdu);edi=c.pop();
    c.visit(0x38c7beu);esi=c.pop();
    c.visit(0x38c7bfu);ebx=c.pop();
    c.visit(0x38c7c0u);esp=ebp;ebp=c.pop();
    c.visit(0x38c7c1u);pop_return(c.memory,c.abi,4u);
}

// 38C7C4 primes the slots, waits for their current DMA state, and restarts at
// the saved byte cursor after restoring the retained voice parameters.
inline void start_at_saved_cursor(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    Flags flags;
    c.visit(0x38c7c4u);c.push(0x38c7c4u,ebp);
    c.visit(0x38c7c5u);ebp=esp;
    c.visit(0x38c7c7u);esp=flags.minus(esp,0x2cu,4u);save_flags(c,flags);
    c.visit(0x38c7cau);c.push(0x38c7cau,ebx);
    c.visit(0x38c7cbu);c.push(0x38c7cbu,esi);
    c.visit(0x38c7ccu);c.push(0x38c7ccu,edi);
    c.visit(0x38c7cdu);esi=ecx;
    c.visit(0x38c7cfu);c.push(0x38c7cfu,9u);
    c.visit(0x38c7d1u);ecx=c.pop();
    c.visit(0x38c7d2u);eax=0xffffffffu;logic_flags(c.abi,eax,4u);
    c.visit(0x38c7d5u);edi=ebp-0x2cu;
    for(;;) {
        c.visit(0x38c7d8u);
        if(!ecx)break;
        store(c.memory,c.observe,0x38c7d8u,edi,eax);
        edi+=(c.abi.eflags&0x400u)?0xfffffffcu:4u;
        --ecx;
    }
    c.visit(0x38c7dau);ebx=0u;logic_flags(c.abi,ebx,4u);
    c.visit(0x38c7dcu);ecx=ebp-8u;
    c.visit(0x38c7dfu);store(c.memory,c.observe,0x38c7dfu,ebp-4u,ebx);
    c.visit(0x38c7e2u);c.push(0x38c7e2u,0x38c7e7u);sdk_stop::enter_device_scope(c);
    c.visit(0x38c7e7u);ecx=u8(c.memory,esi+0x64u);
    c.visit(0x38c7ebu);const auto looping=u8(c.memory,esi+0x17u)|2u;
    logic_flags(c.abi,looping);store8(c.memory,c.observe,0x38c7ebu,esi+0x17u,looping);
    c.visit(0x38c7efu);eax=ecx*5u;
    c.visit(0x38c7f2u);flags.load(c.abi.eflags);eax=flags.shift(eax,1u,4u);save_flags(c,flags);
    wait_for_commands(c,{0x38c7f4u,0x38c7fau,0x38c7fdu,0x38c7ffu},edx,eax);
    c.visit(0x38c801u);edi=0u;logic_flags(c.abi,edi,4u);
    c.visit(0x38c803u);eax=0u;logic_flags(c.abi,eax,4u);
    c.visit(0x38c805u);edi=1u;logic_flags(c.abi,edi,4u);
    c.visit(0x38c806u);compare_flags(c.abi,ecx,ebx);
    c.visit(0x38c808u);
    if(ecx>ebx) {
        c.visit(0x38c80au);edx=esi+0xcu;
        do {
            c.visit(0x38c80du);compare_flags(c.abi,eax,ebx);
            c.visit(0x38c80fu);ecx=u16(c.memory,edx);
            c.visit(0x38c812u);store(c.memory,c.observe,0x38c812u,0xfe8202f8u,ecx);
            c.visit(0x38c818u);store(c.memory,c.observe,0x38c818u,0xfe8202fcu,edi);
            c.visit(0x38c81eu);ecx=u32(c.memory,esi+0x14u);
            c.visit(0x38c821u);
            if(eax!=ebx) {c.visit(0x38c823u);ecx|=0x400000u;logic_flags(c.abi,ecx,4u);}
            c.visit(0x38c829u);store(c.memory,c.observe,0x38c829u,0xfe820304u,ecx);
            c.visit(0x38c82fu);ecx=u32(c.memory,ebp+eax*4u-0x2cu);
            c.visit(0x38c833u);store(c.memory,c.observe,0x38c833u,0xfe820360u,ecx);
            c.visit(0x38c839u);ecx=u32(c.memory,ebp+eax*4u-0x20u);
            c.visit(0x38c83du);store(c.memory,c.observe,0x38c83du,0xfe820364u,ecx);
            c.visit(0x38c843u);ecx=u32(c.memory,ebp+eax*4u-0x14u);
            c.visit(0x38c847u);store(c.memory,c.observe,0x38c847u,0xfe820368u,ecx);
            c.visit(0x38c84du);ecx=u32(c.memory,esi+0x154u);
            c.visit(0x38c853u);store(c.memory,c.observe,0x38c853u,0xfe8203a0u,ecx);
            c.visit(0x38c859u);store(c.memory,c.observe,0x38c859u,0xfe8203dcu,0x20u);
            c.visit(0x38c863u);store(c.memory,c.observe,0x38c863u,0xfe8203a4u,ebx);
            c.visit(0x38c869u);store(c.memory,c.observe,0x38c869u,0xfe8202fcu,ebx);
            c.visit(0x38c86fu);ecx=u8(c.memory,esi+0x64u);
            flags.load(c.abi.eflags);
            c.visit(0x38c873u);eax=flags.increment(eax,4u,false);save_flags(c,flags);
            c.visit(0x38c874u);edx=flags.increment(edx,4u,false);save_flags(c,flags);
            c.visit(0x38c875u);edx=flags.increment(edx,4u,false);save_flags(c,flags);
            c.visit(0x38c876u);compare_flags(c.abi,eax,ecx);
            c.visit(0x38c878u);
        } while(eax<ecx);
    }
    c.visit(0x38c87au);ecx=ebp-8u;
    c.visit(0x38c87du);c.push(0x38c87du,0x38c882u);sdk_stop::leave_device_scope(c);
    c.visit(0x38c882u);ecx=esi;
    c.visit(0x38c884u);c.push(0x38c884u,0x38c889u);c.owner(0x38c884u,0x38c3e3u,0u);
    c.visit(0x38c889u);eax=u8(c.memory,esi+0x64u);
    c.visit(0x38c88du);eax=u16(c.memory,esi+eax*2u+0xau);
    c.visit(0x38c892u);ecx=u32(c.memory,0x391390u);
    c.visit(0x38c898u);flags.load(c.abi.eflags);eax=flags.shift(eax,7u,4u);save_flags(c,flags);
    c.visit(0x38c89bu);eax+=ecx+0x54u;
    for(;;) {
        c.visit(0x38c89fu);const auto waiting=u32(c.memory,eax)&0x100000u;logic_flags(c.abi,waiting,4u);
        c.visit(0x38c8a5u);
        if(!waiting)break;
    }
    c.visit(0x38c8a7u);c.push(0x38c8a7u,u32(c.memory,ebp+0xcu));
    c.visit(0x38c8aau);ecx=esi;
    c.visit(0x38c8acu);c.push(0x38c8acu,0x38c8b1u);start_at_buffer_origin(c);
    c.visit(0x38c8b1u);ecx=ebp-8u;
    c.visit(0x38c8b4u);c.push(0x38c8b4u,0x38c8b9u);sdk_stop::enter_device_scope(c);
    c.visit(0x38c8b9u);eax=ebp-0x2cu;
    c.visit(0x38c8bcu);c.push(0x38c8bcu,eax);
    c.visit(0x38c8bdu);ecx=esi;
    c.visit(0x38c8bfu);c.push(0x38c8bfu,0x38c8c4u);c.owner(0x38c8bfu,0x38ac77u,4u);
    c.visit(0x38c8c4u);c.push(0x38c8c4u,u32(c.memory,ebp+8u));
    c.visit(0x38c8c7u);ecx=esi;
    c.visit(0x38c8c9u);c.push(0x38c8c9u,0x38c8ceu);sdk_packet_dma::bytes_to_samples(c);
    c.visit(0x38c8ceu);edx=u8(c.memory,esi+0x64u);
    c.visit(0x38c8d2u);ecx=edx;
    c.visit(0x38c8d4u);ecx*=7u;
    wait_for_commands(c,{0x38c8d7u,0x38c8ddu,0x38c8e0u,0x38c8e2u},ebx,ecx);
    c.visit(0x38c8e4u);ecx=0u;logic_flags(c.abi,ecx,4u);
    c.visit(0x38c8e6u);logic_flags(c.abi,edx,4u);
    c.visit(0x38c8e8u);
    if(edx) {
        c.visit(0x38c8eau);edx=esi+0xcu;
        do {
            c.visit(0x38c8edu);ebx=u16(c.memory,edx);
            c.visit(0x38c8f0u);store(c.memory,c.observe,0x38c8f0u,0xfe8202f8u,ebx);
            c.visit(0x38c8f6u);store(c.memory,c.observe,0x38c8f6u,0xfe8202fcu,edi);
            c.visit(0x38c8fcu);ebx=u32(c.memory,ebp+ecx*4u-0x2cu);
            c.visit(0x38c900u);store(c.memory,c.observe,0x38c900u,0xfe820360u,ebx);
            c.visit(0x38c906u);ebx=u32(c.memory,ebp+ecx*4u-0x20u);
            c.visit(0x38c90au);store(c.memory,c.observe,0x38c90au,0xfe820364u,ebx);
            c.visit(0x38c910u);ebx=u32(c.memory,ebp+ecx*4u-0x14u);
            c.visit(0x38c914u);store(c.memory,c.observe,0x38c914u,0xfe820368u,ebx);
            c.visit(0x38c91au);store(c.memory,c.observe,0x38c91au,0xfe8203d8u,eax);
            c.visit(0x38c91fu);store(c.memory,c.observe,0x38c91fu,0xfe8202fcu,0u);
            c.visit(0x38c929u);ebx=u8(c.memory,esi+0x64u);
            flags.load(c.abi.eflags);
            c.visit(0x38c92du);ecx=flags.increment(ecx,4u,false);save_flags(c,flags);
            c.visit(0x38c92eu);edx=flags.increment(edx,4u,false);save_flags(c,flags);
            c.visit(0x38c92fu);edx=flags.increment(edx,4u,false);save_flags(c,flags);
            c.visit(0x38c930u);compare_flags(c.abi,ecx,ebx);
            c.visit(0x38c932u);
        } while(ecx<ebx);
    }
    c.visit(0x38c934u);ecx=ebp-8u;
    c.visit(0x38c937u);c.push(0x38c937u,0x38c93cu);sdk_stop::leave_device_scope(c);
    c.visit(0x38c93cu);edi=c.pop();
    c.visit(0x38c93du);esi=c.pop();
    c.visit(0x38c93eu);ebx=c.pop();
    c.visit(0x38c93fu);esp=ebp;ebp=c.pop();
    c.visit(0x38c940u);pop_return(c.memory,c.abi,8u);
}

inline void restart_buffer(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.visit(0x38ce02u);c.push(0x38ce02u,ebx);
    c.visit(0x38ce03u);c.push(0x38ce03u,ebp);
    c.visit(0x38ce04u);c.push(0x38ce04u,esi);
    c.visit(0x38ce05u);esi=ecx;
    c.visit(0x38ce07u);eax=u32(c.memory,esi+0x80u);
    c.visit(0x38ce0du);const auto override=u32(c.memory,eax+8u)&0x182000u;logic_flags(c.abi,override,4u);
    c.visit(0x38ce14u);c.push(0x38ce14u,edi);
    c.visit(0x38ce15u);
    if(override) {
        c.visit(0x38ce17u);ebx=0u;logic_flags(c.abi,ebx,4u);
        c.visit(0x38ce19u);ebx=1u;logic_flags(c.abi,ebx,4u);
        c.visit(0x38ce1au);
    } else {c.visit(0x38ce1cu);ebx=u32(c.memory,esp+0x14u);}
    c.visit(0x38ce20u);ecx=esi;
    c.visit(0x38ce22u);c.push(0x38ce22u,0x38ce27u);prepare_buffer(c);
    c.visit(0x38ce27u);ebp=eax;
    c.visit(0x38ce29u);edi=0u;logic_flags(c.abi,edi,4u);
    c.visit(0x38ce2bu);compare_flags(c.abi,ebp,edi);
    c.visit(0x38ce2du);
    if(std::bit_cast<std::int32_t>(ebp)>=0) {
        c.visit(0x38ce2fu);const auto pause=ebx&4u;logic_flags(c.abi,pause);
        c.visit(0x38ce32u);
        if(pause) {
            c.visit(0x38ce34u);const auto paused=u8(c.memory,esi+0x12u)&0x42u;logic_flags(c.abi,paused);
            c.visit(0x38ce38u);
            if(!paused) {
                c.visit(0x38ce3au);c.push(0x38ce3au,0x40u);
                c.visit(0x38ce3cu);ecx=esi;
                c.visit(0x38ce3eu);c.push(0x38ce3eu,0x38ce43u);sdk_stream_lifecycle::commit_voice_state(c);
                c.visit(0x38ce43u);ebp=eax;
            }
        }
        c.visit(0x38ce45u);compare_flags(c.abi,ebp,edi);
        c.visit(0x38ce47u);
        if(std::bit_cast<std::int32_t>(ebp)>=0) {
            c.visit(0x38ce49u);eax=u32(c.memory,esi+0x80u);
            c.visit(0x38ce4fu);const auto direct=u8(c.memory,eax+9u)&0x20u;logic_flags(c.abi,direct);
            c.visit(0x38ce53u);
            if(direct) {
                c.visit(0x38ce55u);ecx=esi;
                c.visit(0x38ce57u);c.push(0x38ce57u,0x38ce5cu);c.owner(0x38ce57u,0x38c3e3u,0u);
                c.visit(0x38ce5cu);
            } else {
                c.visit(0x38ce5eu);const auto reset=ebx&2u;logic_flags(c.abi,reset);
                c.visit(0x38ce61u);bool use_saved=!reset;
                if(use_saved) {
                    c.visit(0x38ce63u);const auto state=u16(c.memory,esi+0x12u)&0x446u;logic_flags(c.abi,state,2u);
                    c.visit(0x38ce69u);use_saved=!state;
                }
                if(use_saved) {
                    c.visit(0x38ce6bu);eax=u32(c.memory,esi+0x148u);
                    c.visit(0x38ce71u);
                } else {c.visit(0x38ce73u);eax=0u;logic_flags(c.abi,eax,4u);}
                c.visit(0x38ce75u);compare_flags(c.abi,eax,edi);
                c.visit(0x38ce77u);store(c.memory,c.observe,0x38ce77u,esi+0x148u,edi);
                c.visit(0x38ce7du);ecx=esi;
                c.visit(0x38ce7fu);c.push(0x38ce7fu,ebx);
                c.visit(0x38ce80u);
                if(eax!=edi) {
                    c.visit(0x38ce82u);c.push(0x38ce82u,eax);
                    c.visit(0x38ce83u);c.push(0x38ce83u,0x38ce88u);start_at_saved_cursor(c);
                    c.visit(0x38ce88u);
                } else {
                    c.visit(0x38ce8au);c.push(0x38ce8au,0x38ce8fu);start_at_buffer_origin(c);
                }
                c.visit(0x38ce8fu);eax=u32(c.memory,esi+0x80u);
                c.visit(0x38ce95u);const auto events=u32(c.memory,eax+0xdcu);compare_flags(c.abi,events,edi);
                c.visit(0x38ce9bu);
                if(events!=edi) {
                    c.visit(0x38ce9du);eax=u32(c.memory,esi);
                    c.visit(0x38ce9fu);c.push(0x38ce9fu,edi);
                    c.visit(0x38cea0u);c.push(0x38cea0u,edi);
                    c.visit(0x38cea1u);c.push(0x38cea1u,edi);
                    c.visit(0x38cea2u);c.push(0x38cea2u,2u);
                    c.visit(0x38cea4u);ecx=esi;
                    c.visit(0x38cea6u);const auto schedule=u32(c.memory,eax+0x1cu);
                    c.push(0x38cea6u,0x38cea9u);c.owner(0x38cea6u,schedule,16u);
                }
            }
        }
    }
    c.visit(0x38cea9u);edi=c.pop();
    c.visit(0x38ceaau);esi=c.pop();
    c.visit(0x38ceabu);eax=ebp;
    c.visit(0x38ceadu);ebp=c.pop();
    c.visit(0x38ceaeu);ebx=c.pop();
    c.visit(0x38ceafu);pop_return(c.memory,c.abi,4u);
}

} // namespace halo2::native_tu15_sound::sdk_buffer_restart
