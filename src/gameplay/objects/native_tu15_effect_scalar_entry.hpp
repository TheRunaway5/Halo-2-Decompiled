#pragma once

#include "gameplay/objects/native_tu15_object_scalar_transfer.hpp"
#include "gameplay/objects/native_tu15_object_function_scalar_source_owner.hpp"
#include "physics/runtime/native_tu15_frame_live_state.hpp"
#include "physics/runtime/native_tu15_live_support_fp_scope.hpp"

namespace halo2::native_object_scalar_transfer {
// The caller's window proved all loads and retired all writes through
// BCBAC. Enter the authenticated BCB70 evaluator with those live values.
// BCC43 replaces the output argument with a body pointer. All row,
// inheritance and result reads after a child use the current stack.
template<class Live, class Io, class Children>
struct AuthoredFrame : native_object_function_scalar_detail::Frame<Live, Io, Children> {
    Live &live;
    const Prepared &input;
    void open() {
        auto &g = live.gp;
        g[4] -= 36u;
        live.xmm[4] = _mm_setzero_ps();
        g[3] = input.function.object;
        g[5] = input.function.output;
        g[1] = input.rows;
        g[6] = 12u * (g[3] & 0xffffu);
        g[2] = input.body;
        live.flags.logic(0, 4); // BCBA2 XOR EAX,EAX followed by MOV AX
        g[0] = input.flags;
        g[7] = input.function.name;
    }
};

template<class Live, class Children>
void evaluate_authored(Live &live, const Prepared &input, Children &children) {
    native_object_function_scalar_detail::SourceIo<true, true> io;
    AuthoredFrame<Live, decltype(io), Children> frame{{live, io, children}, live, input};
    native_object_function_scalar_detail::evaluate(frame);
}

template<class Live, class Children>
void deliver_authored(Parent &parent, const Prepared &input, Children children) {
    Live live{parent.memory, parent.observe, parent.services, parent.image};
    native_frame_tick::copy_live_state(live, parent);
    try { evaluate_authored(live, input, children); }
    catch (...) { native_frame_tick::copy_live_state(parent, live); throw; }
    native_frame_tick::copy_live_state(parent, live);
}

// The audio caller owns an ABI packet. Import it directly into the
// same LiveState as the source public entry. Retain a stopped child's
// registers and FP status before restoring the host environment.
template<class Live, class Children>
void deliver_audio_authored(SourcePhysicsContactMemory &memory, const Services &services,
                            SourcePhysicsContactRuntimeAbi &abi, const Prepared &input, Children children) {
    native_live_support::FpScope environment(*abi.floating_point);
    const SourcePhysicsContactRecordObserver none{};
    Live live{memory, none, services, SourcePhysicsContactImage::TitleUpdate15};
    live.load(abi);
    try { evaluate_authored(live, input, children); }
    catch (...) { abi = live.save(); throw; }
    abi = live.save();
}
} // namespace halo2::native_object_scalar_transfer
