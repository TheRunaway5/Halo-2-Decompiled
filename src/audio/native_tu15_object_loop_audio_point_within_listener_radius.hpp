#pragma once
// Boundary adapter for object loop audio listener-radius check (190460).
// ABI: custom(point=ESI, radius=XMM3), returns bool in AL, RET 0.
#include "audio/native_tu15_object_loop_audio_point_within_listener_radius_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "halo2/source_object_loop_audio_tu15.hpp"
#include <bit>
#include <cstdint>
#include <xmmintrin.h>

namespace halo2::native_object_loop_audio_point_within_listener_radius_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_object_loop_audio_point_within_listener_radius;
using Outcome = logic::object_loop_audio_point_within_listener_radius::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_OBJECT_LOOP_AUDIO_POINT_WITHIN_LISTENER_RADIUS");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_OBJECT_LOOP_AUDIO_POINT_WITHIN_LISTENER_RADIUS");
    return v;
}
enum Branch : unsigned {
    outside_all_listeners,
    within_listener_radius,
    branch_count,
};
static_assert(unsigned(Outcome::within_listener_radius) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Object loop audio point within listener radius"}; return v; }

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t)
        : Port<State>(s, c, t, {}) {}

    static float as_f32(std::uint32_t bits) { return std::bit_cast<float>(bits); }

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

    Outcome test_listeners() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;
        gp[ecx] = this->read(0x190460u, logic::globals::kSoundStatePtr, 4);
        set_low_byte(gp[eax], flags.logic((gp[eax] & 0xffu) ^ (gp[eax] & 0xffu), 1));
        gp[edx] = flags.logic(gp[edx] ^ gp[edx], 4);
        xmm[3] = _mm_mul_ss(xmm[3], xmm[3]);
        gp[ecx] = flags.plus(gp[ecx], logic::kListenerBaseOff, 4);
        this->push(0x190474u, gp[ebx]);

        for (;;) {
            set_low_byte(gp[ebx], read_audio_view(0x190475u, gp[ecx] + 0xffffffceu, 1));
            flags.logic((gp[ebx] & 0xffu) & (gp[ebx] & 0xffu), 1);
            if (!flags.zf) {
                xmm[0] = _mm_set_ss(as_f32(read_audio_view(0x19047cu, gp[ecx] + 0xfffffff8u, 4)));
                const auto px = as_f32(this->read(0x190481u, gp[esi], 4));
                xmm[0] = _mm_sub_ss(xmm[0], _mm_set_ss(px));
                xmm[1] = _mm_set_ss(as_f32(read_audio_view(0x190485u, gp[ecx] + 0xfffffffcu, 4)));
                const auto py = as_f32(this->read(0x19048au, gp[esi] + 4u, 4));
                xmm[1] = _mm_sub_ss(xmm[1], _mm_set_ss(py));
                xmm[2] = _mm_set_ss(as_f32(read_audio_view(0x19048fu, gp[ecx], 4)));
                const auto pz = as_f32(this->read(0x190493u, gp[esi] + 8u, 4));
                xmm[2] = _mm_sub_ss(xmm[2], _mm_set_ss(pz));
                xmm[4] = xmm[0];
                xmm[4] = _mm_mul_ss(xmm[4], xmm[0]);
                xmm[0] = xmm[1];
                xmm[0] = _mm_mul_ss(xmm[0], xmm[1]);
                xmm[4] = _mm_add_ss(xmm[4], xmm[0]);
                xmm[0] = xmm[2];
                xmm[0] = _mm_mul_ss(xmm[0], xmm[2]);
                xmm[4] = _mm_add_ss(xmm[4], xmm[0]);
                flags.scalar_compare(xmm[3], xmm[4], false);
                if (!flags.cf) {
                    set_low_byte(gp[eax], 1u);
                    gp[ebx] = this->pop(0x1904c7u);
                    this->ret(0x1904c8u, 0u);
                    this->publish(0x1904c8u);
                    return Outcome::within_listener_radius;
                }
            }
            gp[edx] = flags.increment(gp[edx], 4, false);
            gp[ecx] = flags.plus(gp[ecx], logic::kListenerStride, 4);
            flags.minus(gp[edx], logic::kMaxListeners, 4);
            if (flags.sf == flags.of) break;
        }
        gp[ebx] = this->pop(0x1904c3u);
        this->ret(0x1904c4u, 0u);
        this->publish(0x1904c4u);
        return Outcome::outside_all_listeners;
    }

    void run() {
        const auto outcome = logic::object_loop_audio_point_within_listener_radius::run(*this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
inline bool bridge(State &s, Reference reference) {
    return run_owner(
        s, 0x190460u, 0x1904c8u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>{v, c, t}; });
}
} // namespace halo2::native_object_loop_audio_point_within_listener_radius_detail
