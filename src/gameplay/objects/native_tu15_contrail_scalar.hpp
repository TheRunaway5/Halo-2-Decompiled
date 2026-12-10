#pragma once

#include "gameplay/objects/native_tu15_factory_contrail.hpp"

namespace halo2::native_tu15_contrail_reset {
using native_tu15_weapon_reload::Frame;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ecx;
using native_world_leaves_detail::esi;
using physics_step_detail::add;
using physics_step_detail::ext;
using physics_step_detail::f;
using physics_step_detail::mul;
using physics_step_detail::si;
using physics_step_detail::u;

// The definition can scale either endpoint by the attachment's function
// value. The game random stream selects an interpolant, returned in ST(0).
template<class State>
void sample_scalar(State& state) {
    Frame frame{state};
    auto& [random, selector, mask, unused, stack, base, bit, end] = frame.gp;
    auto& flags = frame.flags;
    auto& x = state.xmm;
    frame.push(0x17ed80u,selector);
    state.set(eax,frame.read(0x17ed81u,stack + 0xcu,1),1);
    frame.push(0x17ed85u,bit);
    frame.at(0x17ed86u); bit = 1;
    frame.at(0x17ed8bu); state.set(ecx,random,1);
    frame.at(0x17ed8du); bit = flags.shift(bit,selector & 0xffu,4);
    frame.store(0x17ed8fu,stack + 4u,4,u(_mm_cvtss_f32(x[1])));
    frame.at(0x17ed95u); flags.logic(mask & bit,4);
    frame.pop(0x17ed97u,esi);
    frame.at(0x17ed98u);
    if (!flags.zf) {
        frame.at(0x17ed9au); x[0] = x[2];
        frame.at(0x17ed9du); x[0] = _mm_mul_ss(x[0],x[1]);
        frame.store(0x17eda1u,stack,4,u(_mm_cvtss_f32(x[0])));
    }
    x[0] = _mm_set_ss(f(frame.read(0x17eda6u,stack + 8u)));
    frame.at(0x17edacu); selector = flags.logic(0,4);
    frame.at(0x17edaeu); state.set(ecx,random,1);
    frame.at(0x17edb0u); state.set(ecx,flags.increment(selector,1,false),1);
    frame.at(0x17edb2u); random = 1;
    frame.at(0x17edb7u); random = flags.shift(random,selector & 0xffu,4);
    frame.at(0x17edb9u); x[0] = _mm_sub_ss(x[0],x[1]);
    frame.store(0x17edbdu,stack + 0xcu,4,u(_mm_cvtss_f32(x[0])));
    frame.at(0x17edc3u); flags.logic(mask & random,4);
    frame.at(0x17edc5u);
    if (!flags.zf) {
        frame.at(0x17edc7u); x[0] = _mm_mul_ss(x[0],x[2]);
        frame.store(0x17edcbu,stack + 0xcu,4,u(_mm_cvtss_f32(x[0])));
    }

    selector = frame.read(0x17edd1u,0x4f3cd8u);
    random = frame.read(0x17edd7u,selector + 4u);
    frame.at(0x17eddau); random = flags.product(random,0x19660du);
    frame.at(0x17ede0u); random = flags.plus(random,0x3c6ef35fu,4);
    frame.store(0x17ede5u,selector + 4u,4,random);
    frame.at(0x17ede8u); random = flags.right(random,16,4,false);
    frame.at(0x17edebu); flags.logic(random,4);
    frame.store(0x17ededu,stack + 8u,4,random);
    state.fp.push(static_cast<long double>(si(frame.read(0x17edf1u,stack + 8u))));
    frame.at(0x17edf5u);
    if (flags.sf != flags.of)
        state.fp.st(0) = add(state.fp.st(0),ext(f(frame.read(0x17edf7u,0x46a0c8u))));
    state.fp.st(0) = mul(state.fp.st(0),ext(f(frame.read(0x17edfdu,0x46a160u))));
    state.fp.st(0) = mul(state.fp.st(0),ext(f(frame.read(0x17ee03u,stack + 0xcu))));
    state.fp.st(0) = add(state.fp.st(0),ext(f(frame.read(0x17ee07u,stack))));
    frame.pop(0x17ee0au,ecx);
    frame.finish(0x17ee0bu,8);
}

}
