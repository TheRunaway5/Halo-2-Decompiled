#pragma once
#include "physics/runtime/native_tu15_update_estimates.hpp"
#include "physics/runtime/native_tu15_update_shape_base.hpp"

namespace halo2::native_update_common::actions {

// The first two vectors are the local anchor points. Four more form
// the two bases. The first normal and third normal define the final
// cross axis. Keep the scratch vector and the estimate calls observable.
template<class State, class Route, class Estimate>
struct ConstraintAxes : ShapeCalls<0x1d65a0, State, Route> {
    using Base = ShapeCalls<0x1d65a0, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::x;
    using Base::aligned_frame; using Base::leave;
    using Base::load_vector; using Base::store_vector;
    Estimates<4> &estimates;
    Estimate service;

    void anchors() {
        g[edx] = f.read(0x1d65a9, g[ebp]+8);
        f.store(0x1d65ac, g[eax], g[ecx]);
        g[ecx] = f.read(0x1d65ae, g[ebp]+12);
        f.store(0x1d65b1, g[eax]+4, g[edx]);
        x[0] = load_vector(0x1d65b4, g[ecx]);
        const Fields args(s.memory, g[ebp]+16, 8);
        g[edx] = f.field(0x1d65b7, args, 0);
        g[ecx] = f.field(0x1d65ba, args, 4);
        store_vector(0x1d65bd, g[eax]+16, x[0]);
        x[0] = load_vector(0x1d65c1, g[edx]);
        g[edx] = f.read(0x1d65c4, g[ebp]+24);
        store_vector(0x1d65c7, g[eax]+32, x[0]);
        x[0] = load_vector(0x1d65cb, g[ecx]);
        store_vector(0x1d65ce, g[eax]+48, x[0]);
        x[0] = load_vector(0x1d65d2, g[edx]);
        store_vector(0x1d65d5, g[eax]+64, x[0]);
    }

    struct Sites {
        Word input, squared, estimate, rounded, reload, output;
    };
    static constexpr Sites sites[] = {
        {0x1d65d9,0x1d6604,0x1d6608,0x1d660c,0x1d6611,0x1d6644},
        {0x1d6648,0x1d666b,0x1d666f,0x1d6673,0x1d6678,0x1d66a0},
        {0x1d66ab,0x1d66ce,0x1d66d2,0x1d66d9,0x1d66de,0x1d6706},
        {0x1d6711,0x1d6734,0x1d6738,0x1d673c,0x1d6741,0x1d6763}
    };

    template<unsigned Index>
    void normalize(Word offset) {
        constexpr auto pc = sites[Index];
        constexpr unsigned y = Index ? 4 : 1, z = Index ? 5 : 2;
        x[3] = load_vector(pc.input, g[eax]+offset);
        x[0] = native_packed_sse::multiply(x[3], x[3]);
        x[y] = _mm_shuffle_ps(x[0], x[0], 85);
        x[y] = moves::add_ss(x[y], x[0]);
        x[z] = _mm_shuffle_ps(x[0], x[0], 170);
        x[0] = x[z];
        if constexpr (!Index) x[2] = f.scalar(0x1d65f8, 0x46a0cc);
        x[0] = moves::add_ss(x[0], x[y]);
        store_vector(pc.squared, g[esp], x[0]);
        estimates.invoke<0x1d65a0>(f, service, pc.estimate, y);
        if constexpr (Index == 2) g[edx] = f.read(0x1d66d6, g[ebp]+32);
        f.write_scalar(pc.rounded, g[esp], x[y]);
        x[4] = load_vector(pc.reload, g[esp]);
        if constexpr (!Index) x[1] = f.scalar(0x1d6615, 0x46a0e4);
        x[0] = mul_ss(x[0], x[4]);
        x[0] = mul_ss(x[0], x[4]);
        if constexpr (!Index) g[ecx] = f.read(0x1d6625, g[ebp]+28);
        // The final refinement consumes the two constants. Earlier
        // iterations must leave them live, including upper scalar lanes.
        if constexpr (Index == 3) {
            x[1] = _mm_sub_ss(x[1], x[0]);
            x[2] = mul_ss(x[2], x[4]);
            x[2] = mul_ss(x[2], x[1]);
            x[0] = _mm_shuffle_ps(x[2], x[2], 0);
            x[0] = native_packed_sse::multiply(x[0], x[3]);
            store_vector(pc.output, g[eax]+offset, x[0]);
        } else {
            x[5] = _mm_sub_ss(x[1], x[0]);
            x[0] = mul_ss(x[2], x[4]);
            x[0] = mul_ss(x[0], x[5]);
            x[4] = _mm_shuffle_ps(x[0], x[0], 0);
            x[4] = native_packed_sse::multiply(x[4], x[3]);
            store_vector(pc.output, g[eax]+offset, x[4]);
        }
    }

    Word run() {
        aligned_frame(16);
        anchors();
        normalize<0>(48);
        normalize<1>(64);
        x[0] = load_vector(0x1d66a4, g[ecx]);
        store_vector(0x1d66a7, g[eax]+96, x[0]);
        normalize<2>(96);
        x[0] = load_vector(0x1d670a, g[edx]);
        store_vector(0x1d670d, g[eax]+112, x[0]);
        normalize<3>(112);
        x[0] = load_vector(0x1d6767, g[eax]+48);
        x[1] = load_vector(0x1d676b, g[eax]+96);
        x[2] = _mm_shuffle_ps(x[0], x[0], 201);
        x[3] = _mm_shuffle_ps(x[1], x[1], 210);
        x[3] = native_packed_sse::multiply(x[3], x[2]);
        x[2] = _mm_shuffle_ps(x[0], x[0], 210);
        x[0] = _mm_shuffle_ps(x[1], x[1], 201);
        x[0] = native_packed_sse::multiply(x[0], x[2]);
        x[0] = _mm_sub_ps(x[0], x[3]);
        store_vector(0x1d6794, g[eax]+80, x[0]);
        g[esp] = g[ebp];
        return leave(0x1d679a, 28, ebp);
    }
};

template<class State, class Reference, class Route, class Estimate>
Word normalize_constraint_axes(State &s, Reference reference, Route route, Estimate estimate) {
    Estimates<4> estimates;
    return execute<0x1d65a0>(s, [&](State &v) {
        reference(v, estimates);
        if (estimates.recorded != estimates.consumed) throw std::logic_error("Unused constraint estimate");
    }, [&](moves::Frame<State> &frame) {
        return ConstraintAxes<State, Route, Estimate>{{{{frame, route}}}, estimates, estimate}.run();
    });
}
} // namespace halo2::native_update_common::actions
