#pragma once
// Boundary adapter for object loop audio frame update (18EE50).
// ABI: stdcall(float dt), RET 4.
#include "audio/native_tu15_object_loop_audio_update_frame_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_frame_root_flag.hpp"
#include "physics/runtime/native_tu15_frame_root_words.hpp"
#include <bit>
#include <cstdint>

namespace halo2::native_object_loop_audio_update_frame_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_object_loop_audio_update_frame;
using Outcome = logic::object_loop_audio_update_frame::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_OBJECT_LOOP_AUDIO_UPDATE_FRAME");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_OBJECT_LOOP_AUDIO_UPDATE_FRAME");
    return v;
}
enum Branch : unsigned {
    no_loops_env_default,
    env_reset_triggered,
    non_object_loop_updated,
    type4_expired_flagged,
    missing_object_freed_plain,
    missing_object_freed_unlinked,
    object_loop_audible_updated,
    object_loop_inaudible_muted,
    branch_count,
};
static_assert(unsigned(Outcome::object_loop_inaudible_muted) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Object loop audio update frame"}; return v; }

template<class State, class Invoke>
struct Adapter : Port<State> {
    Invoke &invoke;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Invoke &inv)
        : Port<State>(s, c, t, {}), invoke(inv) {}

    static std::uint32_t sign_ext16(std::uint32_t v) {
        return std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(v))));
    }

    Outcome update_frame() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        Outcome outcome = Outcome::no_loops_env_default;

        gp[eax] = this->read(0x18ee50u, logic::globals::kSoundStatePtr, 4);
        set_low_byte(gp[ecx], this->read(0x18ee55u, gp[eax] + 0x78u, 1));
        gp[esp] = flags.minus(gp[esp], 0x18u, 4);
        flags.logic((gp[ecx] & 0xffu) & (gp[ecx] & 0xffu), 1);
        if (!flags.zf) {
            set_low_byte(gp[ecx], this->read(0x18ee5fu, gp[eax] + 0x79u, 1));
            flags.logic((gp[ecx] & 0xffu) & (gp[ecx] & 0xffu), 1);
            if (!flags.zf) {
                set_low_byte(gp[ecx], this->read(0x18ee66u, gp[eax] + 0x7au, 1));
                flags.logic((gp[ecx] & 0xffu) & (gp[ecx] & 0xffu), 1);
                if (!flags.zf) {
                    outcome = Outcome::env_reset_triggered;
                    this->push(0x18ee6du, 0u);
                    this->call(0x18ee6fu, 0x18ee74u, logic::kResetEnvTarget,
                               [&](auto &v) { invoke(v, logic::kResetEnvTarget, 0x18ee6fu); });
                }
            }
        }

        this->push(0x18ee74u, gp[ebx]);
        this->push(0x18ee75u, gp[ebp]);
        this->push(0x18ee76u, gp[esi]);
        this->push(0x18ee77u, gp[edi]);
        this->call(0x18ee78u, 0x18ee7du, logic::kMarkClustersTarget,
                   [&](auto &v) { invoke(v, logic::kMarkClustersTarget, 0x18ee78u); });
        gp[esi] = this->read(0x18ee7du, gp[esp] + 0x2cu, 4);
        this->push(0x18ee81u, gp[esi]);
        this->call(0x18ee82u, 0x18ee87u, logic::kUpdateListenersTarget,
                   [&](auto &v) { invoke(v, logic::kUpdateListenersTarget, 0x18ee82u); });
        this->push(0x18ee87u, gp[esi]);
        this->call(0x18ee88u, 0x18ee8du, logic::kUpdateEffectsTarget,
                   [&](auto &v) { invoke(v, logic::kUpdateEffectsTarget, 0x18ee88u); });
        this->call(0x18ee8du, 0x18ee92u, logic::kTickImpulsesTarget,
                   [&](auto &v) { invoke(v, logic::kTickImpulsesTarget, 0x18ee8du); });

        gp[eax] = this->read(0x18ee92u, logic::globals::kEnvOverridePtr, 4);
        gp[ecx] = flags.logic(gp[ecx] | 0xffffffffu, 4);
        flags.logic(gp[eax] & gp[eax], 4);
        bool override_active = false;
        if (!flags.zf) {
            set_low_byte(gp[edx], this->read(0x18ee9eu, gp[eax] + 5u, 1));
            flags.logic((gp[edx] & 0xffu) & (gp[edx] & 0xffu), 1);
            if (!flags.zf) {
                gp[ecx] = flags.logic(gp[ecx] ^ gp[ecx], 4);
                override_active = true;
            }
        }
        if (!override_active) {
            gp[eax] = this->read(0x18eea9u, logic::globals::kTimeStatePtr, 4);
            gp[edx] = this->read(0x18eeaeu, gp[eax] + 0x24u, 4);
            gp[eax] = this->read(0x18eeb1u, logic::globals::kGameTimePtr, 4);
            flags.minus(gp[edx], this->read(0x18eeb6u, gp[eax] + 8u, 4), 4);
            if (flags.sf == flags.of) {
                gp[ecx] = 1u;
            }
        }
        this->call(0x18eec0u, 0x18eec5u, logic::kSetEnvTarget,
                   [&](auto &v) { invoke(v, logic::kSetEnvTarget, 0x18eec0u); });

        gp[ebx] = this->read(0x18eec5u, logic::globals::kLoopingSoundsArrayPtr, 4);
        gp[ebp] = gp[ebx];
        this->store(0x18eecdu, gp[esp] + 0x1cu, 4, gp[ebp]);
        this->store(0x18eed1u, gp[esp] + 0x24u, 4, 0xffffffffu);

        for (;;) {
            gp[eax] = this->read(0x18eee0u, gp[esp] + 0x24u, 4);
            gp[eax] = flags.increment(gp[eax], 4, false);
            if (flags.sf) break;
            gp[esi] = this->read(0x18eee7u, gp[ebp] + logic::kMaxIndexOff, 4);
            flags.minus(gp[eax], gp[esi], 4);
            if (flags.sf == flags.of) break;
            gp[edx] = this->read(0x18eeeeu, gp[ebp] + logic::kBitmapPtrOff, 4);

            bool found_bit = false;
            for (;;) {
                gp[ecx] = flags.logic(gp[eax] & 0x1fu, 4);
                gp[edi] = 1u;
                gp[edi] = flags.shift(gp[edi], gp[ecx] & 0xffu, 4);
                gp[ecx] = flags.right(gp[eax], 5u, 4, true);
                flags.logic(this->read(0x18ef02u, gp[edx] + gp[ecx] * 4u, 4) & gp[edi], 4);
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

            gp[esi] = this->read(0x18ef29u, gp[ebp] + logic::kDatumSizeOff, 4);
            gp[edi] = this->read(0x18ef2cu, gp[ebp] + logic::kDataPtrOff, 4);
            gp[esi] = flags.product(gp[esi], gp[eax]);
            gp[esi] = flags.plus(gp[esi], gp[edi], 4);
            gp[edi] = sign_ext16(this->read(0x18ef34u, gp[esi], 2));
            gp[edi] = flags.shift(gp[edi], 0x10u, 4);
            gp[edi] = flags.logic(gp[edi] | gp[eax], 4);
            this->store(0x18ef3cu, gp[esp] + 0x24u, 4, gp[eax]);

            bool type4_flagged = false;
            flags.minus(this->read(0x18ef40u, gp[esi] + 3u, 1), 4u, 1);
            if (flags.zf) {
                gp[eax] = this->read(0x18ef46u, gp[esi] + 0x10u, 4);
                flags.minus(gp[eax], 0xffffffffu, 4);
                if (!flags.zf) {
                    gp[edx] = this->read(0x18ef4eu, logic::globals::kGameTimePtr, 4);
                    flags.minus(gp[eax], this->read(0x18ef54u, gp[edx] + 8u, 4), 4);
                    if (flags.zf || (flags.sf != flags.of)) {
                        type4_flagged = true;
                        gp[ecx] = this->read(0x18ef59u, gp[ebx] + logic::kDataPtrOff, 4);
                        gp[eax] = flags.logic(gp[edi] & 0xffffu, 4);
                        gp[eax] = gp[eax] + gp[eax] * 2u;
                        const auto fl = flags.logic(this->read(0x18ef66u, gp[ecx] + gp[eax] * 8u + 4u, 1) | 2u, 1);
                        this->store(0x18ef66u, gp[ecx] + gp[eax] * 8u + 4u, 1, fl);
                        gp[eax] = gp[ecx] + gp[eax] * 8u + 4u;
                    }
                }
            }

            flags.minus(this->read(0x18ef6fu, gp[esi] + 3u, 1), 1u, 1);
            if (!flags.zf) {
                outcome = type4_flagged ? Outcome::type4_expired_flagged : Outcome::non_object_loop_updated;
                this->push(0x18ef75u, gp[edi]);
                this->call(0x18ef76u, 0x18ef7bu, logic::kUpdateLoopTarget,
                           [&](auto &v) { invoke(v, logic::kUpdateLoopTarget, 0x18ef76u); });
                gp[ebx] = this->read(0x18ef7bu, logic::globals::kLoopingSoundsArrayPtr, 4);
                continue;
            }

            bool check_object = true;
            flags.logic(this->read(0x18ef86u, gp[esi] + 4u, 1) & 1u, 1);
            if (!flags.zf) {
                gp[eax] = this->read(0x18ef8cu, gp[esi] + 0x10u, 4);
                this->push(0x18ef8fu, 0xffffffffu);
                this->call(0x18ef91u, 0x18ef96u, logic::kLookupObjectTarget,
                           [&](auto &v) { invoke(v, logic::kLookupObjectTarget, 0x18ef91u); });
                flags.logic(gp[eax] & gp[eax], 4);
                if (flags.zf) {
                    check_object = false;
                    outcome = Outcome::missing_object_freed_plain;
                    gp[edx] = this->read(0x18ef9au, gp[esi] + 0xcu, 4);
                    this->push(0x18ef9du, gp[edx]);
                    this->call(0x18ef9eu, 0x18efa3u, logic::kFindTaggedLoopTarget,
                               [&](auto &v) { invoke(v, logic::kFindTaggedLoopTarget, 0x18ef9eu); });
                    flags.minus(gp[eax], gp[edi], 4);
                    if (flags.zf) {
                        gp[esi] = this->read(0x18efa7u, gp[esi] + 0xcu, 4);
                        this->push(0x18efaau, gp[esi]);
                        this->call(0x18efabu, 0x18efb0u, logic::kFindTaggedLoopTarget,
                                   [&](auto &v) { invoke(v, logic::kFindTaggedLoopTarget, 0x18efabu); });
                        flags.minus(gp[eax], 0xffffffffu, 4);
                        if (!flags.zf) {
                            gp[ecx] = this->read(0x18efb5u, gp[ebx] + logic::kDataPtrOff, 4);
                            gp[eax] = flags.logic(gp[eax] & 0xffffu, 4);
                            gp[eax] = gp[eax] + gp[eax] * 2u;
                            gp[eax] = gp[ecx] + gp[eax] * 8u;
                            flags.minus(this->read(0x18efc3u, gp[eax] + 0xcu, 4), gp[esi], 4);
                            if (flags.zf) {
                                outcome = Outcome::missing_object_freed_unlinked;
                                const auto cleared = flags.logic(this->read(0x18efc8u, gp[eax] + 4u, 1) & 0xdfu, 1);
                                this->store(0x18efc8u, gp[eax] + 4u, 1, cleared);
                            }
                        }
                    }
                    gp[eax] = gp[edi];
                    gp[edx] = gp[ebx];
                    this->call(0x18efd0u, 0x18efd5u, logic::kFreeDatumTarget,
                               [&](auto &v) { invoke(v, logic::kFreeDatumTarget, 0x18efd0u); });
                }
            }

            if (check_object) {
                gp[ebp] = this->read(0x18efdau, gp[esi] + 0x10u, 4);
                gp[eax] = gp[ebp];
                if (!native_frame_root_flag::transfer_port(*this, 0x18efdfu, 0x18efe4u, gp[eax]))
                    this->call(0x18efdfu, 0x18efe4u, logic::kObjectExistsTarget,
                               [&](auto &v) { invoke(v, logic::kObjectExistsTarget, 0x18efdfu); });
                flags.logic((gp[eax] & 0xffu) & (gp[eax] & 0xffu), 1);
                if (!flags.zf) {
                    gp[eax] = gp[esp] + 0x10u;
                    gp[ecx] = gp[ebp];
                    if (!native_frame_root_words::transfer_port(*this, 0x18eff2u, 0x18eff7u, gp[ecx], gp[eax]))
                        this->call(0x18eff2u, 0x18eff7u, logic::kObjectClusterTarget,
                                   [&](auto &v) { invoke(v, logic::kObjectClusterTarget, 0x18eff2u); });
                    gp[eax] = this->read(0x18eff7u, gp[esp] + 0x14u, 4);
                    flags.minus(gp[eax] & 0xffffu, 0xffffu, 2);
                    bool audible = false;
                    if (!flags.zf) {
                        gp[eax] = sign_ext16(gp[eax]);
                        gp[ecx] = flags.logic(gp[eax] & 0x1fu, 4);
                        gp[edx] = 1u;
                        gp[edx] = flags.shift(gp[edx], gp[ecx] & 0xffu, 4);
                        gp[eax] = flags.right(gp[eax], 5u, 4, true);
                        flags.logic(this->read(0x18f013u, logic::globals::kAudibleClusterBits + gp[eax] * 4u, 4) & gp[edx], 4);
                        if (!flags.zf) {
                            audible = true;
                            outcome = Outcome::object_loop_audible_updated;
                            this->push(0x18f01cu, gp[edi]);
                            this->call(0x18f01du, 0x18f022u, logic::kUpdateLoopTarget,
                                       [&](auto &v) { invoke(v, logic::kUpdateLoopTarget, 0x18f01du); });
                            gp[ebx] = this->read(0x18f022u, logic::globals::kLoopingSoundsArrayPtr, 4);
                        }
                    }
                    if (!audible) {
                        outcome = Outcome::object_loop_inaudible_muted;
                        const auto cleared = flags.logic(this->read(0x18f02du, gp[esi] + 5u, 1) & 0xfeu, 1);
                        this->store(0x18f02du, gp[esi] + 5u, 1, cleared);
                    }
                }
                gp[ebp] = this->read(0x18eedbu, gp[esp] + 0x1cu, 4);
            }
        }

        gp[eax] = this->read(0x18ef0cu, logic::globals::kSoundStatePtr, 4);
        this->store(0x18ef11u, gp[eax] + 0x7eu, 1, 1u);
        this->call(0x18ef15u, 0x18ef1au, logic::kGcEffectsTarget,
                   [&](auto &v) { invoke(v, logic::kGcEffectsTarget, 0x18ef15u); });
        gp[edi] = this->pop(0x18ef1au);
        gp[esi] = this->pop(0x18ef1bu);
        gp[ebp] = this->pop(0x18ef1cu);
        gp[ebx] = this->pop(0x18ef1du);
        gp[esp] = flags.plus(gp[esp], 0x18u, 4);
        this->ret(0x18ef21u, 4u);
        this->publish(0x18ef21u);
        return outcome;
    }

    void run() {
        const auto outcome = logic::object_loop_audio_update_frame::run(*this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Invoke>
inline bool bridge(State &s, Reference reference, Invoke invoke) {
    return run_owner(
        s, 0x18ee50u, 0x18ef21u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Invoke>{v, c, t, invoke}; });
}
} // namespace halo2::native_object_loop_audio_update_frame_detail
