#pragma once

#include "physics/runtime/native_tu15_mopp_ray_scale_tail.hpp"

namespace halo2::native_mopp_ray_split_bytes_detail {

inline bool reference_split_bytes() noexcept {
    static const bool reference=[] {
        const auto *value=std::getenv("HALO2_REFERENCE_MOPP_RAY_SPLIT_BYTES");
        return (value&&*value) || native_mopp_ray_traversal_detail::reference() ||
            native_raw_x87_detail::scoped_access_reference();
    }();
    return reference;
}

inline bool reference_diagonal_split_bytes() noexcept {
    static const bool reference=[] {
        const auto *value=std::getenv("HALO2_REFERENCE_MOPP_RAY_DIAGONAL_SPLIT_BYTES");
        return value && *value;
    }();
    return reference;
}

template<std::uint32_t Entry=0x30ad0cu,class State,class Spill>
std::uint32_t split_bytes(State &s,Spill spill) {
    constexpr bool Diagonal = Entry != 0x30ad0cu;
    static_assert(!Diagonal || Entry==0x30ac06u || Entry==0x30ac42u || Entry==0x30ac84u || Entry==0x30acc6u);
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    if(reference_split_bytes() || s.image!=SourcePhysicsContactImage::TitleUpdate15 ||
       s.observe || s.fp.count>6u || !native_raw_x87_detail::supported(s))return 0;
    if constexpr(Diagonal)
        if(reference_diagonal_split_bytes())return 0;
    const auto *cursor=native_mopp_ray_scale_tail_detail::admitted_cursor(s);
    if(s.services.instruction ? !cursor : s.instruction_cursor!=nullptr)return 0;
    using namespace physics_step_detail;
    auto &g=s.gp;
    const auto read=[&](std::uint32_t address,auto &value) {
        return native_raw_x87_detail::direct_read(s.memory,address,std::as_writable_bytes(std::span{&value,1}));
    };
    const auto publish=[&](std::uint32_t pc) {if(cursor)*cursor->position=pc;};
    const auto store=[&](std::uint32_t pc,unsigned offset,std::uint32_t value,bool pop,unsigned expected_depth) {
        publish(pc);
        const auto address=g[4]+offset;
        const bool direct=s.memory.try_callback_free_write(address,std::as_bytes(std::span{&value,1}));
        if(!direct)w(s.memory,s.observe,pc,address,4u,value);
        if(pop)s.fp.pop();
        return direct || (s.fp.count==expected_depth && native_raw_x87_detail::supported(s) &&
            native_mopp_ray_scale_tail_detail::provider_continuation(s,cursor));
    };

    const auto depth=s.fp.count;
    std::uint8_t byte;
    std::uint32_t word;
    if constexpr(Diagonal) {
        // Keep each byte bias, register destination and store order. The
        // stream may overlap the stack slot holding the decoded distances.
        constexpr bool Sum = Entry == 0x30ac06u;
        constexpr bool minus_z = Entry == 0x30ac42u;
        constexpr bool minus_y = Entry == 0x30ac84u;
        struct Sites {
            std::uint32_t fetch_second,first,adjust,load_first,second,spill_first,load_second,spill_second;
            std::array<std::uint32_t,2> coordinates;
            std::uint32_t transfer;
        };
        constexpr Sites sites = Sum ?
            Sites{0x30ac0du,0x30ac11u,0x30ac15u,0x30ac18u,0x30ac1cu,0x30ac20u,0x30ac24u,0x30ac28u,
                  {0x30ac2cu,0x30ac34u},0x30ac3du} :
                minus_z ?
            Sites{0x30ac4cu,0x30ac50u,0x30ac54u,0x30ac5au,0x30ac5eu,0x30ac62u,0x30ac66u,0x30ac6au,
                  {0x30ac6eu,0x30ac76u},0x30ac7fu} : minus_y ?
            Sites{0x30ac92u,0x30ac8eu,0x30ac9au,0x30ac96u,0x30aca4u,0x30aca0u,0x30aca8u,0x30acacu,
                  {0x30acb0u,0x30acb8u},0x30acc1u} :
            Sites{0x30acd2u,0x30acd6u,0x30acdau,0x30ace2u,0x30ace6u,0x30aceau,0x30aceeu,0x30acf2u,
                  {0x30acf6u,0x30acfeu},0x30ad07u};
        const auto adjust=[&](std::uint32_t value) {
            if constexpr(Sum)return value;
            else return s.flags.minus(value,(minus_y || minus_z) ? 0x55u : 0xaau,4);
        };
        if(!read(g[6]+1u,byte))return 0;
        g[0]=adjust(byte);
        if constexpr(minus_y) {
            // (x - y) + z writes the first distance before reading byte
            // two and spills that distance before saving the second.
            g[0]*=3u;
            if(!store(sites.first,0x14u,g[0],false,depth))return sites.fetch_second;
            if(!read(g[6]+2u,byte))return sites.fetch_second;
            g[0]=byte;
            if(!read(g[4]+0x14u,word))return sites.load_first;
            s.fp.push(static_cast<long double>(si(word)));
            g[0]=adjust(g[0]);
            g[1]=g[0]*3u;
            publish(sites.spill_first);
            if(!store(sites.spill_first,0x20u,spill(s.fp.st(0),s.fp.status),true,depth))return sites.second;
            if(!store(sites.second,0x14u,g[1],false,depth))return sites.load_second;
        } else {
            constexpr auto first = minus_z ? 1u : 2u;
            constexpr auto second = minus_z ? 2u : 0u;
            g[first]=g[0]*3u;
            if(!read(g[6]+2u,byte))return sites.fetch_second;
            g[0]=byte;
            if(!store(sites.first,0x14u,g[first],false,depth))return sites.adjust;
            g[0]=adjust(g[0]);
            g[second]=g[0]*3u;
            if(!read(g[4]+0x14u,word))return sites.load_first;
            s.fp.push(static_cast<long double>(si(word)));
            if(!store(sites.second,0x14u,g[second],false,depth+1u))return sites.spill_first;
            publish(sites.spill_first);
            if(!store(sites.spill_first,0x20u,spill(s.fp.st(0),s.fp.status),true,depth))return sites.load_second;
        }
        if(!read(g[4]+0x14u,word))return sites.load_second;
        s.fp.push(static_cast<long double>(si(word)));
        publish(sites.spill_second);
        if(!store(sites.spill_second,0x1cu,spill(s.fp.st(0),s.fp.status),true,depth))return sites.coordinates[0];

        // Bind each endpoint after all stores. If any coordinate needs a
        // provider, rejoin at the endpoint's FLD with its entire input live.
        // Save C1 before exporting the extended result. A rounded FADD/FSUB
        // sets it independently of the host compiler's own x87 spills.
        for(unsigned endpoint=0;endpoint<2u;++endpoint) {
            std::array<std::uint32_t,3> xyz;
            if(!read(g[7]+16u*endpoint,xyz))return sites.coordinates[endpoint];
            long double value;
            std::uint16_t status;
            if constexpr(Sum)
                asm volatile("flds %4\n\tfadds %3\n\tfadds %2\n\tfnstsw %1\n\tfstpt %0"
                    :"=m"(value),"=m"(status):"m"(xyz[0]),"m"(xyz[1]),"m"(xyz[2]):"st");
            else if constexpr(minus_z)
                asm volatile("flds %3\n\tfadds %2\n\tfsubs %4\n\tfnstsw %1\n\tfstpt %0"
                    :"=m"(value),"=m"(status):"m"(xyz[0]),"m"(xyz[1]),"m"(xyz[2]):"st");
            else if constexpr(minus_y)
                asm volatile("flds %2\n\tfsubs %3\n\tfadds %4\n\tfnstsw %1\n\tfstpt %0"
                    :"=m"(value),"=m"(status):"m"(xyz[0]),"m"(xyz[1]),"m"(xyz[2]):"st");
            else
                asm volatile("flds %2\n\tfsubs %3\n\tfsubs %4\n\tfnstsw %1\n\tfstpt %0"
                    :"=m"(value),"=m"(status):"m"(xyz[0]),"m"(xyz[1]),"m"(xyz[2]):"st");
            s.fp.push(value);
            s.fp.status=(s.fp.status&~0x200u)|(status&0x200u);
        }
        publish(sites.transfer);
        return 0x30adc9u;
    }
    if(!read(g[6]+1u,byte))return 0;
    g[1]=byte;
    if(!read(g[6]+2u,byte))return 0x30ad10u;
    g[2]=byte;
    if(!store(0x30ad14u,0x14u,g[1],false,depth))return 0x30ad18u;
    g[6]=s.flags.plus(g[6],3u,4);
    g[0]=s.flags.plus(g[0],0xffffffe0u,4);
    if(!read(g[4]+0x14u,word))return 0x30ad1eu;
    s.fp.push(static_cast<long double>(si(word)));
    g[1]=s.flags.logic(0,4);
    if(!store(0x30ad24u,0x3cu,g[0],false,depth+1u))return 0x30ad28u;
    if(!store(0x30ad28u,0x24u,g[1],false,depth+1u))return 0x30ad2cu;
    publish(0x30ad2cu);
    if(!store(0x30ad2cu,0x1cu,spill(s.fp.st(0),s.fp.status),false,depth+1u))return 0x30ad30u;
    if(!store(0x30ad30u,0x14u,g[2],false,depth+1u))return 0x30ad34u;
    if(!read(0x46a0d0u,word))return 0x30ad34u;
    s.fp.st(0)=add(s.fp.st(0),ext(f(word)));
    publish(0x30ad3au);
    if(!store(0x30ad3au,0x20u,spill(s.fp.st(0),s.fp.status),true,depth))return 0x30ad3eu;
    if(!read(g[7]+g[0]*4u,word))return 0x30ad3eu;
    s.fp.push(ext(f(word)));
    if(!read(g[7]+16u+g[0]*4u,word))return 0x30ad41u;
    s.fp.push(ext(f(word)));
    publish(0x30ad45u);
    return 0x30ade0u;
#else
    (void)s;(void)spill;
    return 0;
#endif
}

} // namespace halo2::native_mopp_ray_split_bytes_detail
