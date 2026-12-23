#pragma once
#include "rendering/models/native_tu15_model_bitmap.hpp"
#include "physics/runtime/native_tu15_portal_predicate_leaves.hpp"

namespace halo2::native_model_bitmap {
// Distinct physical children of the TU1.5 D4350 light probe result.
// A call crosses the original return-address store before entering its owner.
template<class State> struct HitCalls {
    using Child=void (*)(State&);
    using Dispatch=void (*)(State&,Word,Word,bool);
    Dispatch dispatch;
    Child run_d42b0,run_1404d0,run_140510,run_d5130,run_d54d0,run_d5ae0,run_d5b70;
    Child run_d5300,run_d5610,run_d5700;
    ColorCall<State> run_1349e0;
    Child run_24470,run_241a0,run_d58e0;
    ColorCall<State> run_24570;
    // CombatAction keeps the x87 C1 bit at the six loads and discards
    // after the two color-length spills. The Model provider clears it.
    bool retain_c1{};
};

template<class State> struct HitFrame : Frame<State,0> {
    using Base=Frame<State,0>;
    using Base::s;
    using Base::gp;
    using Base::flags;
    using Base::at;
    using Base::read;
    using Base::store;
    using Base::push;
    using Base::pop;
    using Base::finish;
    const HitCalls<State>& calls;
    decltype(WorldState::xmm)& x=s.xmm;

    void invoke(Word site,typename HitCalls<State>::Child child) {
        push(site,site+5);
        child(s);
    }
    void invoke(Word site,ColorCall<State> child) {
        push(site,site+5);
        child(s,site);
    }
    __m128 scalar(Word site,Word address) {
        return _mm_set_ss(f(read(site,address)));
    }
    void save(Word site,Word address,unsigned lane) {
        store(site,address,4,u(_mm_cvtss_f32(x[lane])));
    }
    void multiply(unsigned lane,unsigned by) {
        x[lane]=native_tu15_leaves::ordered_mul_ss(x[lane],x[by]);
    }
    void add(unsigned lane,unsigned by) {
        x[lane]=native_tu15_leaves::ordered_add_ss(x[lane],x[by]);
    }
};
} // namespace halo2::native_model_bitmap
