#pragma once

#include "halo2/detail/native_point_transform.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"
#include <array>
#include <bit>

namespace halo2::native_observed_point_transform {

template<bool Literal,class State>
class Transform {
    using Word=std::uint32_t;
    using Port=native_object_tick_detail::boundary::Port<State,true,Literal>;
    enum Register : unsigned {eax,ecx,edx,ebx,esp};
    State &state;
    Port port;
    decltype(State::gp) &gp=state.gp;
    decltype(State::xmm) &xmm=state.xmm;
    decltype(State::flags) &flags=state.flags;

    void at(Word site) {port.at(site);}
    __m128 scalar(Word site,Word address) {
        return _mm_set_ss(std::bit_cast<float>(port.read(site,address,4u)));
    }
    void mul(Word site,unsigned dest,unsigned src) {
        at(site);
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        asm volatile("mulss %1,%0" : "+x"(xmm[dest]) : "x"(xmm[src]) : "memory");
#else
        xmm[dest]=_mm_mul_ss(xmm[dest],xmm[src]);
#endif
    }
    void add(Word site,unsigned dest,unsigned src) {
        at(site);
        add_input(dest,xmm[src]);
    }
    void add_input(unsigned dest,__m128 value) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        asm volatile("addss %1,%0" : "+x"(xmm[dest]) : "x"(value) : "memory");
#else
        xmm[dest]=_mm_add_ss(xmm[dest],value);
#endif
    }
    void store_output(Word site,unsigned lane) {
        port.store(site,gp[edx]+4u*lane,4u,std::bit_cast<Word>(_mm_cvtss_f32(xmm[3])));
    }

public:
    explicit Transform(State &state) : state(state),port(state,nullptr,nullptr,{}) {}
    void open() {
        gp[ecx]=port.read(0x145070u,gp[esp]+4u,4u);
        xmm[3]=scalar(0x145074u,gp[ecx]+native_point_transform::scale_offset);
        flags.scalar_compare(xmm[3],scalar(0x145078u,native_point_transform::unit_scale_address),true);
        constexpr Word load_sites[]{0x14507fu,0x145083u,0x145088u};
        for (unsigned lane=0;lane<native_point_transform::size;++lane)
            xmm[lane]=scalar(load_sites[lane],gp[eax]+4u*lane);
    }
    bool needs_scale() {
        at(0x14508du);
        state.set(eax,flags.bits()|2u,1u,8u);
        at(0x14508eu);
        flags.logic((gp[eax]>>8u)&0x44u,1u);
        at(0x145091u);
        return flags.pf;
    }
    void scale(unsigned lane) {
        constexpr Word reload[]{0,0x14509au,0x1450a5u};
        constexpr Word product[]{0x145093u,0x14509eu,0x1450a9u};
        constexpr Word move[]{0x145097u,0x1450a2u,0x1450adu};
        if (lane) xmm[3]=scalar(reload[lane],gp[ecx]+native_point_transform::scale_offset);
        mul(product[lane],3u,lane);
        at(move[lane]);
        xmm[lane]=xmm[3];
    }
    void output(unsigned lane,native_point_transform::BasisRow row) {
        if (lane==2u) {
            // The last row no longer needs the original XMM1/XMM2.
            xmm[3]=scalar(0x145109u,gp[ecx]+row.z);
            mul(0x14510eu,3u,2u);
            xmm[2]=scalar(0x145112u,gp[ecx]+row.y);
            mul(0x145117u,2u,1u);
            xmm[1]=scalar(0x14511bu,gp[ecx]+row.x);
            add(0x145120u,3u,2u);
            mul(0x145124u,1u,0u);
            add(0x145128u,3u,1u);
            add_input(3u,scalar(0x14512cu,gp[ecx]+row.translation));
            store_output(0x145131u,lane);
            return;
        }
        constexpr std::array<std::array<Word,10>,2> sites{{
            {0x1450b0u,0x1450b5u,0x1450bau,0x1450beu,0x1450c2u,0x1450c6u,0x1450cbu,0x1450cfu,0x1450d3u,0x1450d8u},
            {0x1450dcu,0x1450e1u,0x1450e6u,0x1450eau,0x1450eeu,0x1450f2u,0x1450f7u,0x1450fbu,0x1450ffu,0x145104u}
        }};
        const auto &[z,y,mul_z,mul_y,sum_xy,x,mul_x,sum_z,translate,store]=sites[lane];
        xmm[3]=scalar(z,gp[ecx]+row.z);
        xmm[4]=scalar(y,gp[ecx]+row.y);
        mul(mul_z,3u,2u);
        mul(mul_y,4u,1u);
        add(sum_xy,3u,4u);
        xmm[4]=scalar(x,gp[ecx]+row.x);
        mul(mul_x,4u,0u);
        add(sum_z,3u,4u);
        add_input(3u,scalar(translate,gp[ecx]+row.translation));
        store_output(store,lane);
    }
    void finish() {
        at(0x145136u);
        gp[eax]=gp[edx];
        port.ret(0x145138u,4u);
    }
};

template<bool Literal,class State>
void run(State &state) {
    Transform<Literal,State> transform(state);
    native_point_transform::run(transform);
}

} // namespace halo2::native_observed_point_transform
