#pragma once
// Boundary adapter for campaign camera orientation delta computation (173A60).
// ABI: custom(eax=up_a_ptr, ecx=up_b_ptr, edx=fwd_a_ptr, [esp+4]=fwd_b_ptr, [esp+8]=out_vec_ptr), RET 8.
#include "campaign/native_tu15_campaign_camera_compute_camera_orientation_delta_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <cstdint>
#include <xmmintrin.h>

namespace halo2::native_campaign_camera_compute_camera_orientation_delta_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_campaign_camera_compute_camera_orientation_delta;
using Outcome = logic::campaign_camera_compute_camera_orientation_delta::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_CAMPAIGN_CAMERA_COMPUTE_CAMERA_ORIENTATION_DELTA");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_CAMPAIGN_CAMERA_COMPUTE_CAMERA_ORIENTATION_DELTA");
    return v;
}
enum Branch : unsigned {
    computed_orientation_delta,
    branch_count,
};
static_assert(unsigned(Outcome::computed_orientation_delta) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Campaign camera compute camera orientation delta"}; return v; }

template<class State, class Dispatch>
struct Adapter : Port<State> {
    Dispatch &dispatch_fn;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d)
        : Port<State>(s, c, t, {}), dispatch_fn(d) {}

    static float as_f32(std::uint32_t bits) { return std::bit_cast<float>(bits); }
    static std::uint32_t bits_f32(float v) { return std::bit_cast<std::uint32_t>(v); }

    Outcome compute_camera_orientation_delta() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;

        gp[esp] = flags.minus(gp[esp], 0x68u, 4);
        xmm[0] = _mm_set_ss(as_f32(this->read(0x173a63u, gp[ecx] + 0x4u, 4)));
        xmm[1] = _mm_set_ss(as_f32(this->read(0x173a68u, logic::globals::kFloatOne, 4)));
        this->push(0x173a70u, gp[ebx]);
        this->push(0x173a71u, gp[esi]);
        gp[esi] = this->read(0x173a72u, gp[esp] + 0x74u, 4);

        xmm[0] = _mm_mul_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x173a76u, gp[esi] + 0x8u, 4))));
        xmm[2] = _mm_set_ss(as_f32(this->read(0x173a7bu, gp[esi] + 0x4u, 4)));
        xmm[2] = _mm_mul_ss(xmm[2], _mm_set_ss(as_f32(this->read(0x173a80u, gp[ecx] + 0x8u, 4))));
        xmm[0] = _mm_sub_ss(xmm[0], xmm[2]);
        xmm[2] = _mm_set_ss(as_f32(this->read(0x173a89u, gp[ecx] + 0x0u, 4)));
        xmm[2] = _mm_mul_ss(xmm[2], _mm_set_ss(as_f32(this->read(0x173a8du, gp[esi] + 0x8u, 4))));
        this->store(0x173a92u, gp[esp] + 0x4cu, 4, bits_f32(_mm_cvtss_f32(xmm[0])));

        xmm[0] = _mm_set_ss(as_f32(this->read(0x173a98u, gp[esi] + 0x0u, 4)));
        xmm[0] = _mm_mul_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x173a9cu, gp[ecx] + 0x8u, 4))));
        xmm[0] = _mm_sub_ss(xmm[0], xmm[2]);
        xmm[2] = _mm_set_ss(as_f32(this->read(0x173aa5u, gp[esi] + 0x0u, 4)));
        xmm[2] = _mm_mul_ss(xmm[2], _mm_set_ss(as_f32(this->read(0x173aa9u, gp[ecx] + 0x4u, 4))));
        this->push(0x173aaeu, gp[edi]);
        this->store(0x173aafu, gp[esp] + 0x54u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));

        xmm[0] = _mm_set_ss(as_f32(this->read(0x173ab5u, gp[esi] + 0x4u, 4)));
        xmm[0] = _mm_mul_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x173abau, gp[ecx] + 0x0u, 4))));
        this->store(0x173abeu, gp[esp] + 0x40u, 4, bits_f32(_mm_cvtss_f32(xmm[1])));

        gp[edi] = gp[esi];
        gp[esi] = this->read(0x173ac6u, gp[ecx] + 0x0u, 4);
        gp[ebx] = this->read(0x173ac8u, gp[edi] + 0x0u, 4);
        this->store(0x173acau, gp[esp] + 0xcu, 4, bits_f32(_mm_cvtss_f32(xmm[1])));

        xmm[1] = _mm_set_ss(as_f32(this->read(0x173ad0u, gp[edx] + 0x8u, 4)));
        xmm[1] = _mm_mul_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x173ad5u, gp[eax] + 0x4u, 4))));
        xmm[0] = _mm_sub_ss(xmm[0], xmm[2]);
        xmm[2] = _mm_set_ss(as_f32(this->read(0x173adeu, gp[eax] + 0x8u, 4)));
        xmm[2] = _mm_mul_ss(xmm[2], _mm_set_ss(as_f32(this->read(0x173ae3u, gp[edx] + 0x4u, 4))));
        xmm[1] = _mm_sub_ss(xmm[1], xmm[2]);
        xmm[2] = _mm_set_ss(as_f32(this->read(0x173aecu, gp[edx] + 0x8u, 4)));
        xmm[2] = _mm_mul_ss(xmm[2], _mm_set_ss(as_f32(this->read(0x173af1u, gp[eax] + 0x0u, 4))));
        this->store(0x173af5u, gp[esp] + 0x5cu, 4, gp[esi]);

        gp[esi] = this->read(0x173af9u, gp[ecx] + 0x4u, 4);
        gp[ecx] = this->read(0x173afcu, gp[ecx] + 0x8u, 4);
        this->store(0x173affu, gp[esp] + 0x64u, 4, gp[ecx]);
        this->store(0x173b03u, gp[esp] + 0x1cu, 4, bits_f32(_mm_cvtss_f32(xmm[1])));

        xmm[1] = _mm_set_ss(as_f32(this->read(0x173b09u, gp[eax] + 0x8u, 4)));
        xmm[1] = _mm_mul_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x173b0eu, gp[edx] + 0x0u, 4))));
        gp[ecx] = gp[edx];
        xmm[1] = _mm_sub_ss(xmm[1], xmm[2]);
        xmm[2] = _mm_set_ss(as_f32(this->read(0x173b18u, gp[edx] + 0x0u, 4)));
        xmm[2] = _mm_mul_ss(xmm[2], _mm_set_ss(as_f32(this->read(0x173b1cu, gp[eax] + 0x4u, 4))));
        this->store(0x173b21u, gp[esp] + 0x60u, 4, gp[esi]);

        gp[esi] = this->read(0x173b25u, gp[ecx] + 0x0u, 4);
        this->store(0x173b27u, gp[esp] + 0x20u, 4, bits_f32(_mm_cvtss_f32(xmm[1])));

        xmm[1] = _mm_set_ss(as_f32(this->read(0x173b2du, gp[edx] + 0x4u, 4)));
        gp[edx] = this->read(0x173b32u, gp[eax] + 0x0u, 4);
        xmm[1] = _mm_mul_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x173b34u, gp[eax] + 0x0u, 4))));
        this->store(0x173b38u, gp[esp] + 0x10u, 4, gp[esi]);

        gp[esi] = this->read(0x173b3cu, gp[ecx] + 0x4u, 4);
        gp[ecx] = this->read(0x173b3fu, gp[ecx] + 0x8u, 4);
        this->store(0x173b42u, gp[esp] + 0x18u, 4, gp[ecx]);
        gp[ecx] = this->read(0x173b46u, gp[eax] + 0x4u, 4);
        this->store(0x173b49u, gp[esp] + 0x28u, 4, gp[edx]);
        gp[edx] = this->read(0x173b4du, gp[eax] + 0x8u, 4);
        this->store(0x173b50u, gp[esp] + 0x44u, 4, gp[ebx]);
        gp[ebx] = this->read(0x173b54u, gp[edi] + 0x4u, 4);
        gp[edi] = this->read(0x173b57u, gp[edi] + 0x8u, 4);
        gp[eax] = gp[esp] + 0xcu;
        this->store(0x173b5eu, gp[esp] + 0x58u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
        xmm[0] = _mm_xor_ps(xmm[0], xmm[0]);
        this->store(0x173b67u, gp[esp] + 0x2cu, 4, gp[ecx]);
        this->push(0x173b6bu, gp[eax]);
        gp[eax] = this->read(0x173b6cu, gp[esp] + 0x80u, 4);
        xmm[1] = _mm_sub_ss(xmm[1], xmm[2]);
        gp[ecx] = gp[esp] + 0x44u;
        this->store(0x173b7bu, gp[esp] + 0x4cu, 4, gp[ebx]);
        this->store(0x173b7fu, gp[esp] + 0x50u, 4, gp[edi]);
        this->store(0x173b83u, gp[esp] + 0x6cu, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
        this->store(0x173b89u, gp[esp] + 0x70u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
        this->store(0x173b8fu, gp[esp] + 0x74u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
        this->store(0x173b95u, gp[esp] + 0x18u, 4, gp[esi]);
        this->store(0x173b99u, gp[esp] + 0x28u, 4, bits_f32(_mm_cvtss_f32(xmm[1])));
        this->store(0x173b9fu, gp[esp] + 0x34u, 4, gp[edx]);
        this->store(0x173ba3u, gp[esp] + 0x38u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
        this->store(0x173ba9u, gp[esp] + 0x3cu, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
        this->store(0x173bafu, gp[esp] + 0x40u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));

        this->call(0x173bb5u, 0x173bbau, logic::kScaleRelativeBasisTarget,
                   [&](auto &v) { dispatch_fn(v, logic::kScaleRelativeBasisTarget, 0x173bb5u); });

        gp[edi] = this->pop(0x173bbau);
        gp[esi] = this->pop(0x173bbbu);
        gp[ebx] = this->pop(0x173bbcu);
        gp[esp] = flags.plus(gp[esp], 0x68u, 4);
        this->ret(0x173bc0u, 8u);
        this->publish(0x173bc0u);
        return Outcome::computed_orientation_delta;
    }
    void run() { this->reached(unsigned(compute_camera_orientation_delta())); }
};

template<class State, class Reference, class Dispatch>
bool bridge(State &s, Reference &&reference, Dispatch &&dispatch) {
    return run_owner(
        s, 0x173a60u, 0x173bc0u, reference_mode(), verify_mode(), coverage(), summary(),
        std::forward<Reference>(reference),
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Dispatch>{v, c, t, dispatch}; });
}
} // namespace halo2::native_campaign_camera_compute_camera_orientation_delta_detail
