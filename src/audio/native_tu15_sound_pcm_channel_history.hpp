#pragma once

#include "audio/native_tu15_sound_pcm_bit_reservoir.hpp"

namespace halo2::native_tu15_sound::pcm_channel_history {
using source_eligibility::Call;
using pcm_bits::signed_word;

struct SampleStores {
    std::uint32_t product,prior_signs,conversion;
    std::int32_t conversion_slot;
    std::uint32_t output;
};

// The original unrolls sixteen samples in each direction. Each lane has
// its own conversion slot and store instruction.
inline constexpr std::array<SampleStores,16> backwards_stores{{
        {0x397526u,0u,0x39752cu,36,0x397548u},
        {0x397566u,0x397569u,0x39756fu,-52,0x39758bu},
        {0x3975a9u,0x3975acu,0x3975b2u,-28,0x3975ceu},
        {0x3975ecu,0x3975efu,0x3975f5u,60,0x397611u},
        {0x39762fu,0x397632u,0x397638u,-12,0x397654u},
        {0x397672u,0x397675u,0x39767bu,20,0x397697u},
        {0x3976b5u,0x3976b8u,0x3976beu,-44,0x3976dau},
        {0x3976f8u,0x3976fbu,0x397701u,4,0x39771du},
        {0x39773bu,0x39773eu,0x397744u,52,0x397760u},
        {0x39777eu,0x397781u,0x397787u,44,0x3977a3u},
        {0x3977c1u,0x3977c4u,0x3977cau,28,0x3977e6u},
        {0x397804u,0x397807u,0x39780du,12,0x397829u},
        {0x397847u,0x39784au,0x397850u,-4,0x39786cu},
        {0x39788au,0x39788du,0x397893u,-20,0x3978afu},
        {0x3978cdu,0x3978d0u,0x3978d6u,-36,0x3978f2u},
        {0x397910u,0x397913u,0x397919u,68,0x397937u},
}};
inline constexpr std::array<SampleStores,16> forwards_stores{{
        {0x3979ffu,0u,0x397a05u,68,0x397a21u},
        {0x397a3eu,0x397a41u,0x397a4au,-36,0x397a66u},
        {0x397a83u,0x397a86u,0x397a8fu,-20,0x397aabu},
        {0x397ac8u,0x397acbu,0x397ad4u,-4,0x397af0u},
        {0x397b0du,0x397b10u,0x397b19u,12,0x397b35u},
        {0x397b52u,0x397b55u,0x397b5eu,28,0x397b7au},
        {0x397b97u,0x397b9au,0x397ba3u,44,0x397bbfu},
        {0x397bdcu,0x397bdfu,0x397be8u,52,0x397c04u},
        {0x397c21u,0x397c24u,0x397c2du,4,0x397c49u},
        {0x397c66u,0x397c69u,0x397c72u,-44,0x397c8eu},
        {0x397cabu,0x397caeu,0x397cb7u,20,0x397cd3u},
        {0x397cf0u,0x397cf3u,0x397cfcu,-12,0x397d18u},
        {0x397d35u,0x397d38u,0x397d41u,60,0x397d5du},
        {0x397d7au,0x397d7du,0x397d86u,-28,0x397da2u},
        {0x397dbfu,0x397dc2u,0x397dcbu,-52,0x397de7u},
        {0x397e04u,0x397e07u,0x397e10u,36,0x397e2eu},
}};

struct ConvertedSample {
    std::uint32_t product;
    std::int32_t value;
    std::uint16_t status;
};

template<bool Forward> inline ConvertedSample convert(float coefficient,float window) {
    float product;
    std::int32_t word;
    std::uint16_t status;
    // The original rounds to single before FISTP. Keep its two rounding
    // steps and FISTP's integer-indefinite result on overflow.
    if constexpr(Forward) {
        asm volatile("flds %3; fchs; fmuls %4; fstps %0; flds %0; fistpl %1; fnstsw %2"
            :"=&m"(product),"=&m"(word),"=&m"(status):"m"(coefficient),"m"(window):"st");
    } else {
        asm volatile("flds %3; fmuls %4; fstps %0; flds %0; fistpl %1; fnstsw %2"
            :"=&m"(product),"=&m"(word),"=&m"(status):"m"(coefficient),"m"(window):"st");
    }
    return {std::bit_cast<std::uint32_t>(product),word,status};
}

struct History {
    std::uint32_t stride,signs_address,signs{},position;

    template<bool Forward> void sample(Call &c,const SampleStores &sites) {
        auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
        esi-=4u;
        if constexpr(!Forward)edi-=4u;
        const auto result=convert<Forward>(f32(c.memory,esi),f32(c.memory,edi));
        if constexpr(Forward)edi+=4u;
        store(c.memory,c.observe,sites.product,ebp+0x68u,result.product);
        if(sites.prior_signs)store(c.memory,c.observe,sites.prior_signs,ebp+0x74u,signs);
        store(c.memory,c.observe,sites.conversion,ebp+std::uint32_t(sites.conversion_slot),std::uint32_t(result.value));
        c.abi.x87_status=std::uint16_t((c.abi.x87_status&~0x200u)|(result.status&0x200u));
        const auto bounded=std::clamp(result.value,-65536,65535);
        store16(c.memory,c.observe,sites.output,edx,std::uint32_t(bounded));
        edx+=stride;
        signs=(signs<<1u)|unsigned(bounded<0);
    }

    template<bool Forward> void blocks(Call &c,std::uint32_t blocks_remaining) {
        const auto frame=c.abi.gp[5];
        const auto &sites=Forward?forwards_stores:backwards_stores;
        while(blocks_remaining) {
            for(const auto &site:sites)sample<Forward>(c,site);
            const auto address=signs_address;
            signs_address+=2u;
            store(c.memory,c.observe,Forward?0x397e43u:0x39794cu,frame+0x60u,signs_address);
            store(c.memory,c.observe,Forward?0x397e47u:0x397950u,frame+0x54u,--blocks_remaining);
            store(c.memory,c.observe,Forward?0x397e4au:0x397953u,frame+0x74u,signs);
            store16(c.memory,c.observe,Forward?0x397e4du:0x397956u,address,signs);
        }
    }

    void forward_tail(Call &c,std::uint32_t remaining) {
        if(!remaining)return;
        const auto frame=c.abi.gp[5];
        position+=remaining;
        store(c.memory,c.observe,0x397e62u,frame+0x5cu,position);
        store(c.memory,c.observe,0x397e65u,frame+0x4cu,stride);
        store(c.memory,c.observe,0x397e68u,frame+0x54u,remaining);
        for(unsigned tail=1u;remaining;--remaining,++tail) {
            sample<true>(c,{0x397e77u,0u,0x397e7du,68,0x397e99u});
            store(c.memory,c.observe,0x397ea9u,frame+0x58u,tail);
            store(c.memory,c.observe,0x397eb0u,frame+0x74u,signs);
            store(c.memory,c.observe,0x397ec3u,frame+0x54u,remaining-1u);
        }
    }
};

inline std::uint32_t positive(std::uint32_t value) {return signed_word(value)>0?value:0u;}

// 3974A3 converts the two history ranges before decoding the next frame.
// It writes interleaved low words and one sign word per sixteen conversions.
inline void prepare_history(M &memory,Abi &abi,FP fp,const O &observer,const Services &services) {
    Call c{memory,abi,observer,services};
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=abi.gp;
    c.push(0x3974a3u,ebp);ebp=esp-0x6cu;esp-=0xa0u;
    const auto workspace=u32(memory,ebp+0x74u),channel=u32(memory,ebp+0x78u);
    const auto channels=u16(memory,workspace+0x58u);
    const auto end=u32(memory,workspace+0x398u);
    store(memory,observer,0x3974b5u,ebp+0x74u,0u);
    store(memory,observer,0x3974b9u,ebp+0x58u,0u);
    store(memory,observer,0x3974bdu,ebp+0x64u,channels);
    c.push(0x3974c6u,ebx);c.push(0x3974c7u,esi);
    esi=u32(memory,workspace+0x42cu);
    store(memory,observer,0x3974d4u,ebp+0x4cu,end);
    c.push(0x3974e6u,edi);edi=u32(memory,channel+0x3cu);
    History history{channels*2u,u32(memory,channel+0x44u),0u,s16(memory,channel+0x38u)};
    store(memory,observer,0x3974eau,ebp+0x60u,history.signs_address);
    edx=u32(memory,channel+0x40u);
    store(memory,observer,0x3974f0u,ebp+0x5cu,history.position);

    const auto backwards=positive(3u*u32(memory,workspace+0xa0u)-history.position);
    const auto backwards_blocks=backwards/16u;
    const auto forwards=positive(end-history.position-backwards_blocks*16u);
    if(backwards%16u)
        throw FormatError("WMA backward history extent is not a whole sign group");
    std::optional<Floating> floating;
    if(backwards_blocks || forwards) {
        if(abi.x87_depth>=8u)throw FormatError("WMA history conversion exceeds the original x87 stack extent");
        floating.emplace(abi,fp);
    }
    store(memory,observer,0x397501u,ebp+0x50u,backwards%16u);
    if(backwards_blocks) {
        store(memory,observer,0x39750fu,ebp+0x58u,0u);
        store(memory,observer,0x397513u,ebp+0x54u,backwards_blocks);
        history.position+=backwards_blocks*16u;
        store(memory,observer,0x397519u,ebp+0x5cu,history.position);
        history.blocks<false>(c,backwards_blocks);
    }
    const auto forward_blocks=forwards/16u;
    store(memory,observer,0x3979e0u,ebp+0x50u,forwards%16u);
    if(forward_blocks) {
        store(memory,observer,0x3979e9u,ebp+0x58u,0u);
        // The original advances the position by complete groups here,
        // then adds the actual sample count of the final partial group.
        history.position+=forward_blocks;
        store(memory,observer,0x3979edu,ebp+0x5cu,history.position);
        store(memory,observer,0x3979f0u,ebp+0x54u,forward_blocks);
        history.blocks<true>(c,forward_blocks);
    }
    history.forward_tail(c,forwards%16u);
    ecx=0xffff0000u|(history.position&0xffffu);
    edi=c.pop();esi=c.pop();
    store16(memory,observer,0x397ed1u,channel+0x38u,ecx);
    eax=0;ebx=c.pop();
    Flags flags;esp=flags.plus(ebp,0x6cu,4u);abi.eflags=(abi.eflags&~0x8d5u)|flags.bits();
    ebp=c.pop();pop_return(memory,abi,12u);
}
} // namespace halo2::native_tu15_sound::pcm_channel_history

namespace halo2::native_tu15_sound {
inline std::span<const Kernel> pcm_channel_history_kernels() {
    static constexpr Kernel entries[]{
        {0x3974a3u,pcm_channel_history::prepare_history},
    };
    return entries;
}
} // namespace halo2::native_tu15_sound
