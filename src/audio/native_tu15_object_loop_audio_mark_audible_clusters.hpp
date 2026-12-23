#pragma once
// Boundary adapter for object loop audio mark-audible-clusters (18F900).
// ABI: custom(), RET 0.
#include "audio/native_tu15_object_loop_audio_mark_audible_clusters_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "halo2/source_object_loop_audio_tu15.hpp"
#include <bit>
#include <cstdint>
#include <xmmintrin.h>

namespace halo2::native_object_loop_audio_mark_audible_clusters_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_object_loop_audio_mark_audible_clusters;
using Outcome = logic::object_loop_audio_mark_audible_clusters::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_OBJECT_LOOP_AUDIO_MARK_AUDIBLE_CLUSTERS");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_OBJECT_LOOP_AUDIO_MARK_AUDIBLE_CLUSTERS");
    return v;
}
enum Branch : unsigned {
    no_active_listeners,
    clusters_outside_limit,
    clusters_marked_audible,
    branch_count,
};
static_assert(unsigned(Outcome::clusters_marked_audible) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Object loop audio mark audible clusters"}; return v; }

template<class State, class Callee>
struct Adapter : Port<State> {
    Callee &callee;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Callee &f)
        : Port<State>(s, c, t, {}), callee(f) {}

    static float as_f32(std::uint32_t bits) { return std::bit_cast<float>(bits); }
    static std::uint32_t sign_ext16(std::uint32_t v) {
        return std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(v))));
    }

    std::uint32_t read_audio_view(std::uint32_t pc, std::uint32_t addr, unsigned width) {
        if constexpr (requires { this->s.native_audio_views; }) {
            if (this->s.native_audio_views) {
                const auto sound_state = this->read(pc, logic::globals::kSoundStatePtr, 4);
                if (const auto value = halo2::source_object_audio_view_operand_tu15(
                        this->s.native_audio_views, sound_state, pc, addr, width)) {
                    return *value;
                }
            }
        }
        return this->read(pc, addr, width);
    }

    Outcome clear_and_mark_clusters() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;

        xmm[3] = _mm_set_ss(as_f32(this->read(0x18f900u, logic::globals::kClusterDistanceLimit, 4)));
        this->push(0x18f908u, gp[ebx]);
        gp[ebx] = this->read(0x18f909u, logic::globals::kBspStatePtr, 4);
        gp[ecx] = this->read(0x18f90fu, gp[ebx] + logic::kClusterCountOff, 4);
        gp[ecx] = flags.plus(gp[ecx], 0x1fu, 4);
        gp[ecx] = flags.right(gp[ecx], 5u, 4, true);
        gp[ecx] = flags.shift(gp[ecx], 2u, 4);
        this->push(0x18f91eu, gp[ebp]);
        gp[edx] = gp[ecx];
        gp[ecx] = flags.right(gp[ecx], 2u, 4, false);
        this->push(0x18f924u, gp[esi]);
        this->push(0x18f925u, gp[edi]);
        gp[eax] = flags.logic(gp[eax] ^ gp[eax], 4);
        gp[edi] = logic::globals::kAudibleClusterBits;

        const std::uint32_t step4 = (this->s.other_flags & 0x400u) ? 0xfffffffcu : 4u;
        while (gp[ecx]) {
            this->store(0x18f92du, gp[edi], 4, gp[eax]);
            gp[edi] += step4;
            --gp[ecx];
        }
        gp[ecx] = gp[edx];
        gp[ecx] = flags.logic(gp[ecx] & 3u, 4);
        const std::uint32_t step1 = (this->s.other_flags & 0x400u) ? 0xffffffffu : 1u;
        while (gp[ecx]) {
            this->store(0x18f934u, gp[edi], 1, gp[eax] & 0xffu);
            gp[edi] += step1;
            --gp[ecx];
        }

        gp[edi] = this->read(0x18f936u, logic::globals::kSoundStatePtr, 4);
        gp[edi] = flags.plus(gp[edi], logic::kListenerBaseOff, 4);
        gp[ebp] = logic::kMaxListeners;

        bool any_checked = false;
        bool any_marked = false;
        for (;;) {
            set_low_byte(gp[eax], read_audio_view(0x18f947u, gp[edi] + 2u, 1));
            flags.logic((gp[eax] & 0xffu) & (gp[eax] & 0xffu), 1);
            if (!flags.zf) {
                flags.minus(read_audio_view(0x18f94eu, gp[edi], 2), 0xffffffffu, 2);
                if (!flags.zf) {
                    gp[eax] = this->read(0x18f954u, gp[ebx] + logic::kClusterCountOff, 4);
                    gp[esi] = flags.logic(gp[esi] ^ gp[esi], 4);
                    flags.logic(gp[eax] & gp[eax], 4);
                    if (!(flags.zf || (flags.sf != flags.of))) {
                        for (;;) {
                            any_checked = true;
                            gp[ecx] = sign_ext16(read_audio_view(0x18f960u, gp[edi], 2));
                            gp[eax] = gp[esi];
                            gp[edx] = gp[ebx];
                            this->call(0x18f967u, 0x18f96cu, logic::kClusterDistanceTarget, callee);
                            flags.scalar_compare(xmm[3], xmm[0], false);
                            if (!flags.cf && !flags.zf) {
                                any_marked = true;
                                gp[ecx] = gp[esi];
                                gp[ecx] = flags.logic(gp[ecx] & 0x1fu, 4);
                                gp[eax] = gp[esi];
                                gp[eax] = flags.right(gp[eax], 5u, 4, true);
                                gp[edx] = 1u;
                                gp[edx] = flags.shift(gp[edx], gp[ecx] & 0xffu, 4);
                                gp[ecx] = this->read(0x18f982u, logic::globals::kAudibleClusterBits + gp[eax] * 4u, 4);
                                gp[eax] = logic::globals::kAudibleClusterBits + gp[eax] * 4u;
                                gp[ecx] = flags.logic(gp[ecx] | gp[edx], 4);
                                this->store(0x18f992u, gp[eax], 4, gp[ecx]);
                            }
                            gp[eax] = this->read(0x18f994u, gp[ebx] + logic::kClusterCountOff, 4);
                            gp[esi] = flags.increment(gp[esi], 4, false);
                            flags.minus(gp[esi], gp[eax], 4);
                            if (flags.sf == flags.of) break;
                        }
                    }
                }
            }
            gp[edi] = flags.plus(gp[edi], logic::kListenerStride, 4);
            gp[ebp] = flags.increment(gp[ebp], 4, true);
            if (flags.zf) break;
        }

        gp[edi] = this->pop(0x18f9a5u);
        gp[esi] = this->pop(0x18f9a6u);
        gp[ebp] = this->pop(0x18f9a7u);
        gp[ebx] = this->pop(0x18f9a8u);
        this->ret(0x18f9a9u, 0u);
        this->publish(0x18f9a9u);
        if (any_marked) return Outcome::clusters_marked_audible;
        if (any_checked) return Outcome::clusters_outside_limit;
        return Outcome::no_active_listeners;
    }

    void run() {
        const auto outcome = logic::object_loop_audio_mark_audible_clusters::run(*this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Callee>
inline bool bridge(State &s, Reference reference, Callee callee) {
    return run_owner(
        s, 0x18f900u, 0x18f9a9u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Callee>{v, c, t, callee}; });
}
} // namespace halo2::native_object_loop_audio_mark_audible_clusters_detail
