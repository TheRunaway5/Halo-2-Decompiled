#pragma once
// Boundary adapter for object loop audio sound-effect garbage collector (223DA0).
// ABI: custom(), RET 0.
#include "audio/native_tu15_object_loop_audio_gc_sound_effects_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <cstdint>

namespace halo2::native_object_loop_audio_gc_sound_effects_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_object_loop_audio_gc_sound_effects;
using Outcome = logic::object_loop_audio_gc_sound_effects::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_OBJECT_LOOP_AUDIO_GC_SOUND_EFFECTS");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_OBJECT_LOOP_AUDIO_GC_SOUND_EFFECTS");
    return v;
}
enum Branch : unsigned {
    no_active_effects,
    active_effect_kept,
    active_effect_stopped,
    freed_without_parent,
    freed_with_parent_retained,
    freed_with_parent_released,
    branch_count,
};
static_assert(unsigned(Outcome::freed_with_parent_released) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Object loop audio GC sound effects"}; return v; }

template<class State, class Dispatch>
struct Adapter : Port<State> {
    Dispatch &dispatch_fn;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d)
        : Port<State>(s, c, t, {}), dispatch_fn(d) {}

    static std::uint32_t sign_ext16(std::uint32_t v) {
        return std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(v))));
    }

    Outcome collect_sound_effects() {
        auto &gp = this->gp;
        auto &flags = this->flags;

        gp[esp] = flags.minus(gp[esp], 0x10u, 4);
        this->push(0x223da3u, gp[ebx]);
        this->push(0x223da4u, gp[ebp]);
        this->push(0x223da5u, gp[esi]);
        this->push(0x223da6u, gp[edi]);
        gp[edi] = this->read(0x223da7u, logic::globals::kSoundEffectsArrayPtr, 4);
        this->store(0x223dadu, gp[esp] + 0x14u, 4, gp[edi]);
        gp[ebx] = flags.logic(gp[ebx] | 0xffffffffu, 4);

        Outcome outcome = Outcome::no_active_effects;
        for (;;) {
            gp[eax] = gp[ebx] + 1u;
            flags.logic(gp[eax] & gp[eax], 4);
            if (flags.sf != flags.of) break;
            gp[esi] = this->read(0x223dbbu, gp[edi] + logic::kMaxIndexOff, 4);
            flags.minus(gp[eax], gp[esi], 4);
            if (flags.sf == flags.of) break;
            gp[edx] = this->read(0x223dc2u, gp[edi] + logic::kBitmapPtrOff, 4);

            bool found_bit = false;
            for (;;) {
                gp[ecx] = flags.logic(gp[eax] & 0x1fu, 4);
                gp[ebx] = 1u;
                gp[ebx] = flags.shift(gp[ebx], gp[ecx] & 0xffu, 4);
                gp[ecx] = flags.right(gp[eax], 5u, 4, true);
                flags.logic(this->read(0x223dd6u, gp[edx] + gp[ecx] * 4u, 4) & gp[ebx], 4);
                if (!flags.zf) {
                    found_bit = true;
                    break;
                }
                gp[eax] = flags.increment(gp[eax], 4, false);
                flags.minus(gp[eax], gp[esi], 4);
                if (flags.sf == flags.of) break;
            }
            if (!found_bit) break;

            flags.minus(gp[eax], 0xffffffffu, 4);
            if (flags.zf) break;

            gp[ecx] = this->read(0x223dedu, gp[edi] + logic::kDatumSizeOff, 4);
            gp[edx] = this->read(0x223df0u, gp[edi] + logic::kDataPtrOff, 4);
            gp[ecx] = flags.product(gp[ecx], gp[eax]);
            gp[esi] = sign_ext16(this->read(0x223df6u, gp[ecx] + gp[edx], 2));
            gp[ecx] = flags.plus(gp[ecx], gp[edx], 4);
            gp[esi] = flags.shift(gp[esi], 0x10u, 4);
            gp[esi] = flags.logic(gp[esi] | gp[eax], 4);
            gp[ebx] = gp[eax];
            flags.logic(this->read(0x223e03u, gp[ecx] + 4u, 1) & 1u, 1);
            if (!flags.zf) {
                gp[eax] = flags.logic(gp[esi] & 0xffffu, 4);
                gp[edx] = gp[eax] + gp[eax] * 4u;
                gp[eax] = this->read(0x223e13u, logic::globals::kSoundEffectsArrayPtr, 4);
                gp[ecx] = this->read(0x223e18u, gp[eax] + logic::kDataPtrOff, 4);
                gp[edi] = this->read(0x223e1bu, gp[ecx] + gp[edx] * 4u + 8u, 4);
                flags.minus(gp[edi], 0xffffffffu, 4);
                gp[ebp] = gp[ecx] + gp[edx] * 4u;
                if (flags.zf) {
                    outcome = Outcome::freed_without_parent;
                } else {
                    gp[edx] = this->read(0x223e27u, logic::globals::kParentEffectsArrayPtr, 4);
                    gp[eax] = this->read(0x223e2du, gp[edx] + logic::kDataPtrOff, 4);
                    gp[ecx] = flags.logic(gp[edi] & 0xffffu, 4);
                    gp[ecx] = flags.product(gp[ecx], logic::kParentStride);
                    gp[ecx] = flags.plus(gp[ecx], gp[eax], 4);
                    set_low_byte(gp[eax], this->read(0x223e3du, gp[ecx] + 2u, 1));
                    set_low_byte(gp[edx], gp[eax] & 0xffu);
                    set_low_byte(gp[edx], flags.increment(gp[edx] & 0xffu, 1, true));
                    set_low_byte(gp[edx], flags.logic((gp[edx] & 0xffu) ^ (gp[eax] & 0xffu), 1));
                    set_low_byte(gp[edx], flags.logic((gp[edx] & 0xffu) & 0x7fu, 1));
                    set_low_byte(gp[edx], flags.logic((gp[edx] & 0xffu) ^ (gp[eax] & 0xffu), 1));
                    flags.logic((gp[edx] & 0xffu) & 0x7fu, 1);
                    this->store(0x223e4eu, gp[ecx] + 2u, 1, gp[edx] & 0xffu);
                    if (flags.zf) {
                        outcome = Outcome::freed_with_parent_released;
                        gp[edx] = this->read(0x223e53u, logic::globals::kParentEffectsArrayPtr, 4);
                        gp[eax] = gp[edi];
                        this->call(0x223e5bu, 0x223e60u, logic::kFreeDatumTarget,
                                   [&](auto &v) { dispatch_fn(v, logic::kFreeDatumTarget, 0x223e5bu); });
                    } else {
                        outcome = Outcome::freed_with_parent_retained;
                    }
                    this->store(0x223e60u, gp[ebp] + 8u, 4, 0xffffffffu);
                }
                gp[edx] = this->read(0x223e67u, logic::globals::kSoundEffectsArrayPtr, 4);
                gp[eax] = gp[esi];
                this->call(0x223e6fu, 0x223e74u, logic::kFreeDatumTarget,
                           [&](auto &v) { dispatch_fn(v, logic::kFreeDatumTarget, 0x223e6fu); });
                gp[edi] = this->read(0x223e74u, gp[esp] + 0x14u, 4);
            } else {
                gp[ecx] = gp[esi];
                this->call(0x223e7fu, 0x223e84u, logic::kShouldStopTarget,
                           [&](auto &v) { dispatch_fn(v, logic::kShouldStopTarget, 0x223e7fu); });
                flags.logic((gp[eax] & 0xffu) & (gp[eax] & 0xffu), 1);
                if (!flags.zf) {
                    outcome = Outcome::active_effect_stopped;
                    this->push(0x223e8cu, 1u);
                    this->push(0x223e8eu, gp[esi]);
                    this->call(0x223e8fu, 0x223e94u, logic::kStopEffectTarget,
                               [&](auto &v) { dispatch_fn(v, logic::kStopEffectTarget, 0x223e8fu); });
                } else {
                    outcome = Outcome::active_effect_kept;
                }
            }
        }

        gp[edi] = this->pop(0x223de0u);
        gp[esi] = this->pop(0x223de1u);
        gp[ebp] = this->pop(0x223de2u);
        gp[ebx] = this->pop(0x223de3u);
        gp[esp] = flags.plus(gp[esp], 0x10u, 4);
        this->ret(0x223de7u, 0u);
        this->publish(0x223de7u);
        return outcome;
    }

    void run() {
        const auto outcome = logic::object_loop_audio_gc_sound_effects::run(*this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Dispatch>
inline bool bridge(State &s, Reference reference, Dispatch dispatch_fn) {
    return run_owner(
        s, 0x223da0u, 0x223de7u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Dispatch>{v, c, t, dispatch_fn}; });
}
} // namespace halo2::native_object_loop_audio_gc_sound_effects_detail
