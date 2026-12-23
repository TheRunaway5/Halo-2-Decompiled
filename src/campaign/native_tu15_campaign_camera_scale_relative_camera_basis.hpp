#pragma once
// Boundary adapter for campaign camera relative basis vector scaling (144FF0).
// ABI: custom(eax=vec3_ptr, ecx=lhs_matrix_ptr, [esp+4]=rhs_matrix_ptr) -> eax=vec3_ptr, RET 4.
#include "campaign/native_tu15_campaign_camera_scale_relative_camera_basis_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <cstdint>
#include <xmmintrin.h>

namespace halo2::native_campaign_camera_scale_relative_camera_basis_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_campaign_camera_scale_relative_camera_basis;
using Outcome = logic::campaign_camera_scale_relative_camera_basis::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_CAMPAIGN_CAMERA_SCALE_RELATIVE_CAMERA_BASIS");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_CAMPAIGN_CAMERA_SCALE_RELATIVE_CAMERA_BASIS");
    return v;
}
enum Branch : unsigned {
    scaled_vector,
    branch_count,
};
static_assert(unsigned(Outcome::scaled_vector) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Campaign camera scale relative camera basis"}; return v; }

template<class State, class Dispatch>
struct Adapter : Port<State> {
    Dispatch &dispatch_fn;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d)
        : Port<State>(s, c, t, {}), dispatch_fn(d) {}

    static float as_f32(std::uint32_t bits) { return std::bit_cast<float>(bits); }
    static std::uint32_t bits_f32(float v) { return std::bit_cast<std::uint32_t>(v); }

    Outcome scale_relative_camera_basis() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;

        gp[esp] = flags.minus(gp[esp], 0x7cu, 4);
        this->push(0x144ff3u, gp[ebx]);
        this->push(0x144ff4u, gp[esi]);
        gp[esi] = gp[eax];
        this->push(0x144ff7u, gp[edi]);

        gp[eax] = gp[esp] + 0x20u;
        this->call(0x144ffcu, 0x145001u, logic::kInvertMatrixTarget,
                   [&](auto &v) { dispatch_fn(v, logic::kInvertMatrixTarget, 0x144ffcu); });

        gp[ecx] = this->read(0x145001u, gp[esp] + 0x8cu, 4);
        gp[eax] = gp[esp] + 0x54u;
        this->push(0x14500cu, gp[eax]);
        gp[edx] = gp[esp] + 0x24u;
        this->call(0x145011u, 0x145016u, logic::kMultiplyMatrixTarget,
                   [&](auto &v) { dispatch_fn(v, logic::kMultiplyMatrixTarget, 0x145011u); });

        gp[ebx] = gp[esp] + 0x10u;
        gp[ecx] = gp[esp] + 0x58u;
        this->call(0x14501eu, 0x145023u, logic::kMatrixToAxisAngleTarget,
                   [&](auto &v) { dispatch_fn(v, logic::kMatrixToAxisAngleTarget, 0x14501eu); });

        gp[edi] = gp[esp] + 0xcu;
        gp[eax] = gp[ebx];
        this->call(0x145029u, 0x14502eu, logic::kExtractAxisAngleScaleTarget,
                   [&](auto &v) { dispatch_fn(v, logic::kExtractAxisAngleScaleTarget, 0x145029u); });

        xmm[1] = _mm_set_ss(as_f32(this->read(0x14502eu, gp[esi] + 0x0u, 4)));
        xmm[0] = _mm_set_ss(as_f32(this->read(0x145032u, gp[esp] + 0xcu, 4)));
        xmm[1] = _mm_mul_ss(xmm[1], xmm[0]);
        this->store(0x14503cu, gp[esi] + 0x0u, 4, bits_f32(_mm_cvtss_f32(xmm[1])));

        xmm[1] = _mm_set_ss(as_f32(this->read(0x145040u, gp[esi] + 0x4u, 4)));
        xmm[1] = _mm_mul_ss(xmm[1], xmm[0]);
        this->store(0x145049u, gp[esi] + 0x4u, 4, bits_f32(_mm_cvtss_f32(xmm[1])));

        xmm[1] = _mm_set_ss(as_f32(this->read(0x14504eu, gp[esi] + 0x8u, 4)));
        gp[edi] = this->pop(0x145053u);
        xmm[1] = _mm_mul_ss(xmm[1], xmm[0]);
        this->store(0x145058u, gp[esi] + 0x8u, 4, bits_f32(_mm_cvtss_f32(xmm[1])));

        gp[eax] = gp[esi];
        gp[esi] = this->pop(0x14505fu);
        gp[ebx] = this->pop(0x145060u);
        gp[esp] = flags.plus(gp[esp], 0x7cu, 4);
        this->ret(0x145064u, 4u);
        this->publish(0x145064u);
        return Outcome::scaled_vector;
    }
    void run() { this->reached(unsigned(scale_relative_camera_basis())); }
};

template<class State, class Reference, class Dispatch>
bool bridge(State &s, Reference &&reference, Dispatch &&dispatch) {
    return run_owner(
        s, 0x144ff0u, 0x145064u, reference_mode(), verify_mode(), coverage(), summary(),
        std::forward<Reference>(reference),
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Dispatch>{v, c, t, dispatch}; });
}
} // namespace halo2::native_campaign_camera_scale_relative_camera_basis_detail
