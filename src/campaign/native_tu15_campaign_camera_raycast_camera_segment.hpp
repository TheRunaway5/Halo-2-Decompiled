#pragma once
// Boundary adapter for campaign camera collision segment raycast (174B60).
// ABI: custom(eax=start_ptr, esi=end_ptr, dl=exclude_flag, [esp+4]=out_t_ptr) -> al=hit, RET 4.
#include "campaign/native_tu15_campaign_camera_raycast_camera_segment_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <cstdint>
#include <xmmintrin.h>

namespace halo2::native_campaign_camera_raycast_camera_segment_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_campaign_camera_raycast_camera_segment;
using Outcome = logic::campaign_camera_raycast_camera_segment::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_CAMPAIGN_CAMERA_RAYCAST_CAMERA_SEGMENT");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_CAMPAIGN_CAMERA_RAYCAST_CAMERA_SEGMENT");
    return v;
}
enum Branch : unsigned {
    missed_default_mask,
    missed_filtered_mask,
    hit_default_mask,
    hit_filtered_mask,
    branch_count,
};
static_assert(unsigned(Outcome::hit_filtered_mask) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Campaign camera raycast camera segment"}; return v; }

template<class State, class Dispatch>
struct Adapter : Port<State> {
    Dispatch &dispatch_fn;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d)
        : Port<State>(s, c, t, {}), dispatch_fn(d) {}

    static float as_f32(std::uint32_t bits) { return std::bit_cast<float>(bits); }
    static std::uint32_t bits_f32(float v) { return std::bit_cast<std::uint32_t>(v); }

    Outcome raycast_camera_segment() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;

        gp[esp] = flags.minus(gp[esp], 0x68u, 4);
        this->push(0x174b63u, gp[ebx]);
        set_low_byte(gp[ebx], flags.logic((gp[ebx] & 0xffu) ^ (gp[ebx] & 0xffu), 1));
        flags.logic((gp[edx] & 0xffu) & (gp[edx] & 0xffu), 1);
        this->store(0x174b68u, gp[esp] + 0x34u, 2, logic::layout::kInvalidBspIndex);
        gp[ecx] = logic::layout::kDefaultCollisionFlags;
        const bool filtered = !flags.zf;
        if (filtered) {
            gp[ecx] = logic::layout::kFilteredCollisionFlags;
        }

        xmm[0] = _mm_set_ss(as_f32(this->read(0x174b7bu, gp[esi] + 0x0u, 4)));
        xmm[0] = _mm_sub_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x174b7fu, gp[eax] + 0x0u, 4))));
        gp[edx] = gp[esp] + 0x10u;
        this->push(0x174b87u, gp[edx]);
        this->push(0x174b88u, logic::layout::kIgnoreObjectNone);
        this->store(0x174b8au, gp[esp] + 0xcu, 4, bits_f32(_mm_cvtss_f32(xmm[0])));

        xmm[0] = _mm_set_ss(as_f32(this->read(0x174b90u, gp[esi] + 0x4u, 4)));
        xmm[0] = _mm_sub_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x174b95u, gp[eax] + 0x4u, 4))));
        this->push(0x174b9au, logic::layout::kIgnoreObjectNone);
        gp[edx] = gp[esp] + 0x10u;
        this->push(0x174ba0u, gp[edx]);
        this->store(0x174ba1u, gp[esp] + 0x18u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));

        xmm[0] = _mm_set_ss(as_f32(this->read(0x174ba7u, gp[esi] + 0x8u, 4)));
        xmm[0] = _mm_sub_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x174bacu, gp[eax] + 0x8u, 4))));
        this->push(0x174bb1u, gp[eax]);
        this->push(0x174bb2u, gp[ecx]);
        this->store(0x174bb3u, gp[esp] + 0x24u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));

        this->call(0x174bb9u, 0x174bbeu, logic::kCollisionTestVectorTarget,
                   [&](auto &v) { dispatch_fn(v, logic::kCollisionTestVectorTarget, 0x174bb9u); });
        flags.logic((gp[eax] & 0xffu) & (gp[eax] & 0xffu), 1);
        if (flags.zf) {
            set_low_byte(gp[eax], gp[ebx] & 0xffu);
            gp[ebx] = this->pop(0x174bdbu);
            gp[esp] = flags.plus(gp[esp], 0x68u, 4);
            this->ret(0x174bdfu, 4u);
            this->publish(0x174bdfu);
            return filtered ? Outcome::missed_filtered_mask : Outcome::missed_default_mask;
        }

        gp[eax] = this->read(0x174bc2u, gp[esp] + 0x70u, 4);
        xmm[0] = _mm_set_ss(as_f32(this->read(0x174bc6u, gp[esp] + 0x14u, 4)));
        this->store(0x174bccu, gp[eax], 4, bits_f32(_mm_cvtss_f32(xmm[0])));
        set_low_byte(gp[eax], 1u);
        gp[ebx] = this->pop(0x174bd2u);
        gp[esp] = flags.plus(gp[esp], 0x68u, 4);
        this->ret(0x174bd6u, 4u);
        this->publish(0x174bd6u);
        return filtered ? Outcome::hit_filtered_mask : Outcome::hit_default_mask;
    }
    void run() { this->reached(unsigned(raycast_camera_segment())); }
};

template<class State, class Reference, class Dispatch>
bool bridge(State &s, Reference &&reference, Dispatch &&dispatch) {
    return run_owner(
        s, 0x174b60u, 0x174bdfu, reference_mode(), verify_mode(), coverage(), summary(),
        std::forward<Reference>(reference),
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Dispatch>{v, c, t, dispatch}; });
}
} // namespace halo2::native_campaign_camera_raycast_camera_segment_detail
