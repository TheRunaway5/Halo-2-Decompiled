#pragma once

#include "physics/runtime/native_tu15_frame_object_position.hpp"
#include "physics/runtime/native_tu15_frame_unit_override.hpp"
#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <bit>
#include <cstdlib>

namespace halo2::native_e82a0_effect_attachment {
using physics_world_runtime_detail::WorldState;
using native_tu15_leaves::ordered_mul_ss;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ebp;
using native_world_leaves_detail::ebx;
using native_world_leaves_detail::ecx;
using native_world_leaves_detail::edi;
using native_world_leaves_detail::edx;
using native_world_leaves_detail::esi;
using native_world_leaves_detail::esp;
using native_world_leaves_detail::ordered_add_ss;

struct Resume { std::uint32_t site; };

template<unsigned Count>
std::uint32_t index_shift(physics_contact_runtime_detail::Flags &flags, std::uint32_t value) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    // The SHIFT is observable at the following loads, including its physical AF and OF.
    std::uint32_t status;
    unsigned char overflow;
    asm volatile("shll %3,%0\n\tlahf\n\tseto %2"
                 : "+r"(value), "=&a"(status), "=qm"(overflow) : "I"(Count) : "cc");
    flags.load(((status >> 8u) & 0xd5u) | (unsigned(overflow) << 11u));
    return value;
#else
    return flags.shift(value, Count, 4);
#endif
}

class Frame {
    WorldState &state;
    decltype(WorldState::gp) &gp = state.gp;
    const WorldState::InstructionCursor *cursor = state.live_instruction_cursor();
    std::uint32_t *position = cursor ? cursor->position : nullptr;
    bool provider_returned = false;

    void at(std::uint32_t site) {
        if (provider_returned && !quiet())
            throw Resume{site};
        provider_returned = false;
        if (position)
            *position = site;
    }

    std::uint32_t local(std::uint32_t offset) const { return gp[esp] + offset; }

    std::uint32_t read(std::uint32_t site, std::uint32_t address) {
        at(site);
        const auto bits = physics_step_detail::r(state.memory, address, 4);
        provider_returned = true;
        return bits;
    }

    __m128 scalar(std::uint32_t site, std::uint32_t address) {
        return _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<std::int32_t>(read(site, address))));
    }

    void write(std::uint32_t site, std::uint32_t address, std::uint32_t bits, unsigned width = 4) {
        at(site);
        physics_step_detail::w(state.memory, state.observe, site, address, width, bits);
        provider_returned = true;
    }

public:
    explicit Frame(WorldState &s) : state(s) {}

    bool quiet() const {
        if (state.active_mmx || (_mm_getcsr() & 0x1f80u) != 0x1f80u)
            return false;
        if (!state.services.instruction)
            return !cursor && !state.observe;
        return cursor && state.live_instruction_cursor() == cursor && position == cursor->position &&
            WorldState::has_literal_service_sites(*cursor) && (!state.observe || cursor->observation_only_stores) &&
            !(cursor->first_trace && *cursor->first_trace) && !(cursor->second_trace && *cursor->second_trace);
    }

    std::uint32_t descriptor() {
        gp[edx] = read(0xe82c1u, 0x4ecbd0u);
        at(0xe82c7u);
        gp[eax] = gp[edi];
        at(0xe82c9u);
        gp[eax] = state.flags.logic(gp[eax] & 0xffffu, 4);
        at(0xe82ceu);
        gp[ebx] = gp[eax] * 3u;
        gp[eax] = read(0xe82d1u, gp[edx] + 0x44u);
        gp[edx] = read(0xe82d4u, 0x4f0414u);
        at(0xe82dau);
        gp[ebx] = index_shift<2>(state.flags, gp[ebx]);
        gp[ebp] = read(0xe82ddu, gp[eax] + gp[ebx] + 8u);
        gp[ecx] = read(0xe82e1u, gp[ebp]);
        at(0xe82e4u);
        gp[ecx] = state.flags.logic(gp[ecx] & 0xffffu, 4);
        at(0xe82eau);
        gp[ecx] = index_shift<4>(state.flags, gp[ecx]);
        gp[eax] = read(0xe82edu, gp[ecx] + gp[edx] + 8u);
        write(0xe82f1u, local(0x40u), gp[eax]);
        at(0xe82f5u);
        gp[esi] = local(0x28u);
        at(0xe82f9u);
        gp[eax] = gp[edi];
        return 0xe82fbu;
    }

    std::uint32_t attachment() {
        auto &xmm = state.xmm;
        at(0xe8307u);
        state.flags.logic(gp[eax] & 0xffu, 1);
        at(0xe8309u);
        xmm[0] = _mm_setzero_ps();
        at(0xe830cu);
        if (state.flags.zf)
            xmm[0] = scalar(0xe830eu, gp[ebp] + 0x2c4u);
        gp[eax] = read(0xe8316u, local(0x40u));
        xmm[2] = scalar(0xe831au, gp[eax] + 0x21cu);
        xmm[1] = scalar(0xe8322u, 0x46a0d0u);
        gp[ecx] = read(0xe832au, local(0x28u));
        gp[edx] = read(0xe832eu, local(0x2cu));
        at(0xe8332u);
        xmm[1] = _mm_sub_ss(xmm[1], xmm[0]);
        xmm[1] = ordered_mul_ss(xmm[1], scalar(0xe8336u, gp[eax] + 0x218u));
        at(0xe833eu);
        xmm[2] = ordered_mul_ss(xmm[2], xmm[0]);
        at(0xe8342u);
        xmm[1] = ordered_add_ss(xmm[1], xmm[2]);
        xmm[1] = ordered_mul_ss(xmm[1], scalar(0xe8346u, gp[ebp] + 0xa0u));
        xmm[1] = ordered_add_ss(xmm[1], scalar(0xe834eu, local(0x30u)));
        write(0xe8354u, local(0x30u), std::uint32_t(_mm_cvtsi128_si32(_mm_castps_si128(xmm[1]))));

        // The object record may alias the frame, so keep reads and writes interleaved.
        gp[eax] = read(0xe835au, local(0x30u));
        at(0xe835eu);
        gp[ebp] = state.flags.plus(gp[ebp], 0x168u, 4);
        write(0xe8364u, local(0x10u), gp[ecx]);
        gp[ecx] = read(0xe8368u, gp[ebp]);
        write(0xe836bu, local(0x14u), gp[edx]);
        gp[edx] = read(0xe836fu, gp[ebp] + 4u);
        write(0xe8372u, local(0x18u), gp[eax]);
        gp[eax] = read(0xe8376u, gp[ebp] + 8u);
        write(0xe8379u, local(0x44u), gp[ecx]);
        write(0xe837du, local(0x48u), gp[edx]);
        at(0xe8381u);
        gp[edx] = local(0x34u);
        at(0xe8385u);
        gp[ecx] = local(0x44u);
        write(0xe8389u, local(0xa0u), 0xffffu, 2);
        write(0xe8393u, local(0x4cu), gp[eax]);
        return 0xe8397u;
    }
};

template<std::uint32_t (Frame::*Phase)()>
std::uint32_t run(WorldState &state, bool reference) {
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15)
        return 0;
    Frame frame(state);
    if (!frame.quiet())
        return 0;
    try {
        return (frame.*Phase)();
    } catch (Resume next) {
        return next.site;
    }
}

inline std::uint32_t descriptor(WorldState &state) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_COMBAT_ACTION_E82A0_DESCRIPTOR");
        return value && *value;
    }();
    return run<&Frame::descriptor>(state, reference);
}

inline std::uint32_t attachment(WorldState &state) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_COMBAT_ACTION_E82A0_ATTACHMENT");
        return value && *value;
    }();
    return run<&Frame::attachment>(state, reference);
}

template<class Dispatch>
bool invoke_calls(WorldState &state, Dispatch dispatch) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_COMBAT_ACTION_E82A0_ATTACHMENT_CALLS");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15 || state.active_mmx)
        return false;
    if (!native_frame_object_position::transfer_live(state, 0xe82fbu, 0xe8300u, state.gp[eax], state.gp[esi])) {
        state.instruction_literal(0xe82fbu);
        native_two_bone_solve::push_word(state, 0xe82fbu, 0xe8300u);
        dispatch(0xbbe00u, 0xe82fbu, false);
    }
    state.instruction_literal(0xe8300u);
    state.gp[eax] = state.gp[edi];
    if (!native_frame_unit_override::transfer_live(state, 0xe8302u, 0xe8307u, state.gp[eax])) {
        state.instruction_literal(0xe8302u);
        native_two_bone_solve::push_word(state, 0xe8302u, 0xe8307u);
        dispatch(0xe3310u, 0xe8302u, false);
    }
    return true;
}
} // namespace halo2::native_e82a0_effect_attachment
