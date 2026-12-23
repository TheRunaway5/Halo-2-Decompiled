#pragma once
// Boundary adapter for object loop audio tick-impulse-slots (18ED80).
// ABI: custom(), RET 0.
#include "audio/native_tu15_object_loop_audio_tick_impulse_slots_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <cstdint>
#include <xmmintrin.h>

namespace halo2::native_object_loop_audio_tick_impulse_slots_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_object_loop_audio_tick_impulse_slots;
using Outcome = logic::object_loop_audio_tick_impulse_slots::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_OBJECT_LOOP_AUDIO_TICK_IMPULSE_SLOTS");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_OBJECT_LOOP_AUDIO_TICK_IMPULSE_SLOTS");
    return v;
}
enum Branch : unsigned {
    all_inactive,
    cleared_missing_object,
    updated_active_kept,
    updated_active_expired,
    branch_count,
};
static_assert(unsigned(Outcome::updated_active_expired) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Object loop audio tick impulse slots"}; return v; }

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    static float as_f32(std::uint32_t bits) { return std::bit_cast<float>(bits); }
    static std::uint32_t as_u32(float v) { return std::bit_cast<std::uint32_t>(v); }
    static std::uint32_t sign_ext8(std::uint32_t v) {
        return std::uint32_t(std::int32_t(std::bit_cast<std::int8_t>(std::uint8_t(v))));
    }

    Outcome tick_all_slots() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;

        gp[esp] = flags.minus(gp[esp], logic::kFrameBytes, 4);
        this->push(0x18ed83u, gp[ebp]);
        this->push(0x18ed84u, gp[esi]);
        this->push(0x18ed85u, gp[edi]);
        gp[edi] = this->read(0x18ed86u, logic::globals::kGameTimePtr, 4);
        gp[ebp] = flags.logic(gp[ebp] ^ gp[ebp], 4);

        bool any_missing = false;
        bool any_kept = false;
        bool any_expired = false;

        for (;;) {
            gp[eax] = this->read(0x18ed90u, logic::globals::kLoopGlobalsPtr, 4);
            gp[esi] = logic::kSlotsBaseOff + gp[eax] + gp[ebp];
            set_low_byte(gp[eax], this->read(0x18ed9cu, gp[esi] + 0xeu, 1));
            flags.logic((gp[eax] & 0xffu) & (gp[eax] & 0xffu), 1);
            if (!flags.zf) {
                gp[eax] = this->read(0x18eda7u, gp[esi] + 8u, 4);
                this->push(0x18edaau, 3u);
                this->call_routed(route, 0x18edacu, 0x18edb1u, logic::kLookupObjectTarget);
                flags.logic(gp[eax] & gp[eax], 4);
                bool clear_slot = false;
                if (flags.zf) {
                    any_missing = true;
                    clear_slot = true;
                } else {
                    gp[ecx] = this->read(0x18edb5u, gp[edi] + 8u, 4);
                    gp[edx] = this->read(0x18edb8u, gp[esi] + 4u, 4);
                    gp[eax] = this->read(0x18edbbu, gp[esi], 4);
                    gp[ecx] = flags.minus(gp[ecx], gp[edx], 4);
                    xmm[0] = _mm_cvtsi32_ss(xmm[0], std::bit_cast<std::int32_t>(gp[ecx]));
                    const auto dt = as_f32(this->read(0x18edc3u, gp[edi] + 4u, 4));
                    xmm[0] = _mm_mul_ss(xmm[0], _mm_set_ss(dt));
                    gp[edi] = gp[esi] + 0xcu;
                    gp[edx] = gp[edi];
                    this->store(0x18edcdu, gp[esp] + 0xcu, 4, as_u32(_mm_cvtss_f32(xmm[0])));
                    this->call_routed(route, 0x18edd3u, 0x18edd8u, logic::kEvalFunctionTarget);
                    gp[edx] = this->read(0x18edd8u, gp[esp] + 0xcu, 4);
                    gp[eax] = sign_ext8(this->read(0x18eddcu, gp[esi] + 0xdu, 1));
                    gp[ecx] = sign_ext8(this->read(0x18ede0u, gp[edi], 1));
                    gp[edi] = this->read(0x18ede3u, gp[esi], 4);
                    this->push(0x18ede5u, gp[edx]);
                    gp[edx] = this->read(0x18ede6u, gp[esi] + 8u, 4);
                    this->push(0x18ede9u, gp[eax]);
                    this->push(0x18edeau, gp[ecx]);
                    this->push(0x18edebu, gp[edx]);
                    this->store(0x18edecu, gp[esp] + 0x20u, 4, as_u32(_mm_cvtss_f32(xmm[0])));
                    this->call_routed(route, 0x18edf2u, 0x18edf7u, logic::kApplyImpulseTarget);
                    gp[edi] = this->read(0x18edf7u, logic::globals::kGameTimePtr, 4);
                    xmm[0] = _mm_set_ss(as_f32(this->read(0x18edfdu, gp[edi] + 4u, 4)));
                    const auto scale = as_f32(this->read(0x18ee02u, logic::globals::kDurationScale, 4));
                    xmm[0] = _mm_mul_ss(xmm[0], _mm_set_ss(scale));
                    const auto lim = as_f32(this->read(0x18ee0au, gp[esp] + 0x10u, 4));
                    xmm[0] = _mm_add_ss(xmm[0], _mm_set_ss(lim));
                    xmm[1] = _mm_set_ss(as_f32(this->read(0x18ee10u, gp[esp] + 0xcu, 4)));
                    flags.scalar_compare(xmm[1], xmm[0], false);
                    if (flags.cf || flags.zf) {
                        any_kept = true;
                    } else {
                        any_expired = true;
                        clear_slot = true;
                    }
                }
                if (clear_slot) {
                    this->store(0x18ee1bu, gp[esi], 4, 0xffffffffu);
                    this->store(0x18ee21u, gp[esi] + 0xeu, 1, 0u);
                    this->store(0x18ee25u, gp[esi] + 8u, 4, 0xffffffffu);
                }
            }
            gp[ebp] = flags.plus(gp[ebp], logic::kSlotStride, 4);
            flags.minus(gp[ebp], logic::kSlotTableBytes, 4);
            if (flags.sf == flags.of) break;
        }

        gp[edi] = this->pop(0x18ee3bu);
        gp[esi] = this->pop(0x18ee3cu);
        gp[ebp] = this->pop(0x18ee3du);
        gp[esp] = flags.plus(gp[esp], logic::kFrameBytes, 4);
        this->ret(0x18ee41u, 0u);
        this->publish(0x18ee41u);
        if (any_expired) return Outcome::updated_active_expired;
        if (any_kept) return Outcome::updated_active_kept;
        if (any_missing) return Outcome::cleared_missing_object;
        return Outcome::all_inactive;
    }

    void run() {
        const auto outcome = logic::object_loop_audio_tick_impulse_slots::run(*this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
inline bool bridge(State &s, Reference reference, Route route) {
    return run_owner(
        s, 0x18ed80u, 0x18ee41u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>{v, c, t, route}; });
}
} // namespace halo2::native_object_loop_audio_tick_impulse_slots_detail
