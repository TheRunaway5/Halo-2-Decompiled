#pragma once
// Boundary adapter for vector orthogonalization, 31B30
// (native_tu15_orthogonalize_vector3d_systems.hpp).
// ABI: EAX = in/out vector3d (up), ECX = forward vector3d; tail-calls 30BD0.
// HALO2_REFERENCE_ORTHOGONALIZE_VECTOR3D=1 restores the translated body.
// HALO2_VERIFY_ORTHOGONALIZE_VECTOR3D=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "rendering/effects/native_tu15_orthogonalize_vector3d_systems.hpp"
#include <bit>
#include <cmath>
#include <cstring>

namespace halo2::native_orthogonalize_vector3d_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
using native_tu15_leaves::ordered_mul_ss;
namespace logic = halo2::native_orthogonalize_vector3d;
using Access = logic::orthogonalize_vector3d::Access;
using Outcome = logic::orthogonalize_vector3d::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_ORTHOGONALIZE_VECTOR3D"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_ORTHOGONALIZE_VECTOR3D"); return v; }
enum Branch : unsigned { normalized_right, unnormalized_right, branch_count };
static_assert(unsigned(Outcome::unnormalized_right) == Branch::unnormalized_right);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Orthogonalize vector3d"}; return v; }

inline __m128 lane0(std::uint32_t bits) {
    float value{};
    std::memcpy(&value, &bits, sizeof(value));
    return _mm_set_ss(value);
}
inline std::uint32_t low_bits(__m128 reg) {
    const float value = _mm_cvtss_f32(reg);
    std::uint32_t bits{};
    std::memcpy(&bits, &value, sizeof(bits));
    return bits;
}
inline long double ext_f32(std::uint32_t bits) {
    float value{};
    std::memcpy(&value, &bits, sizeof(value));
    return static_cast<long double>(value);
}
inline long double x87_mul(long double a, long double b) { volatile long double r = a * b; return r; }
inline long double x87_add(long double a, long double b) { volatile long double r = a + b; return r; }
inline long double x87_sub(long double a, long double b) { volatile long double r = a - b; return r; }
inline long double x87_fsqrt(long double x) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    long double out;
    asm volatile("fldt %1\n\tfsqrt\n\tfstpt %0" : "=m"(out) : "m"(x) : "st");
    return out;
#else
    return std::sqrt(x);
#endif
}
inline std::uint32_t x87_single_spill(long double x, std::uint16_t &status) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    float result;
    std::uint16_t actual;
    asm volatile("fldt %2\n\tfstps %0\n\tfnstsw %1" : "=m"(result), "=m"(actual) : "m"(x) : "st");
    status = static_cast<std::uint16_t>((status & ~0x200u) | (actual & 0x200u));
    return std::bit_cast<std::uint32_t>(result);
#else
    const float result = static_cast<float>(x);
    return std::bit_cast<std::uint32_t>(result);
#endif
}

inline constexpr std::uint32_t sites[]{
    0x31b33u, 0x31b36u, 0x31b39u, 0x31b3cu, 0x31b41u,
    0x31b45u, 0x31b47u, 0x31b4au, 0x31b4cu, 0x31b51u, 0x31b55u,
    0x31b5bu, 0x31b5eu, 0x31b60u, 0x31b63u, 0x31b67u, 0x31b6bu,
    0x31b71u, 0x31b75u, 0x31b79u, 0x31b7fu, 0x31b83u, 0x31b8bu, 0x31b90u,
    0x31b9cu, 0x31ba4u, 0x31bacu, 0x31bbcu,
    0x31bc2u, 0x31bc6u, 0x31bcfu, 0x31bd8u, 0x31be1u, 0x31bedu,
    0x31bfau, 0x31bfeu, 0x31c03u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::out_up_z_store) + 1u);

template<class State, class Dispatch> struct Adapter : Port<State> {
    Dispatch &dispatch;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d)
        : Port<State>(s, c, t, {}), dispatch(d) {}

    std::uint32_t instruction(Access a, std::uint32_t) { return sites[unsigned(a)]; }

    std::uint32_t enter_frame() {
        this->gp[esp] = this->flags.minus(this->gp[esp], logic::stack_frame_bytes, 4);
        return this->gp[esp];
    }

    std::uint32_t spill_pop() {
        const std::uint32_t bits = x87_single_spill(this->s.fp.st(0), this->s.fp.status);
        return bits;
    }
    std::uint32_t spill_keep() {
        return x87_single_spill(this->s.fp.st(0), this->s.fp.status);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &fp = this->s.fp;
        auto &x = this->s.xmm;
        using enum Access;
        switch (a) {
        case rx_up_y:
        case rx_fwd_y:
        case ry_fwd_x:
        case ry_up_x:
        case rz_fwd_y:
        case rz_up_y:
        case len_ry_load:
        case len_rx_load:
            fp.push(ext_f32(v));
            fp.status &= ~0x200u;
            break;
        case rx_fwd_z:
        case ry_up_z:
        case rz_up_x:
        case len_rz_mul:
            fp.st(0) = x87_mul(fp.st(0), ext_f32(v));
            break;
        case rx_up_z:
        case ry_fwd_z:
        case rz_fwd_x:
            fp.st(0) = x87_mul(fp.st(0), ext_f32(v));
            fp.st(1) = x87_sub(fp.st(1), fp.st(0));
            fp.pop();
            break;
        case ry_reload_sse:
            x[1] = lane0(v);
            break;
        case rz_reload_sse:
            x[3] = lane0(v);
            break;
        case len_ry_mul:
            fp.st(0) = x87_mul(fp.st(0), ext_f32(v));
            fp.st(1) = x87_add(fp.st(1), fp.st(0));
            fp.pop();
            break;
        case len_rx_mul:
            fp.st(0) = x87_mul(fp.st(0), ext_f32(v));
            fp.st(1) = x87_add(fp.st(1), fp.st(0));
            fp.pop();
            fp.st(0) = x87_fsqrt(fp.st(0));
            break;
        case epsilon_read:
            fp.push(ext_f32(v));
            fp.status &= ~0x200u;
            this->s.flags = this->flags;
            this->s.compare_and_pop(fp.st(1));
            this->flags = this->s.flags;
            fp.status &= ~0x200u;
            fp.pop();
            break;
        case one_read:
            x[2] = lane0(v);
            break;
        case len_read_inv:
            x[2] = _mm_div_ss(x[2], lane0(v));
            x[0] = x[2];
            break;
        case rx_scale_read:
            x[0] = ordered_mul_ss(x[0], lane0(v));
            x[1] = ordered_mul_ss(x[1], x[2]);
            x[3] = ordered_mul_ss(x[3], x[2]);
            break;
        case rx_unscaled_read:
            x[0] = lane0(v);
            break;
        case out_fwd_x_a:
            x[2] = lane0(v);
            break;
        case out_fwd_y_a:
            x[4] = lane0(v);
            x[4] = ordered_mul_ss(x[4], x[0]);
            break;
        case out_fwd_z_a:
            x[0] = ordered_mul_ss(x[0], lane0(v));
            x[2] = ordered_mul_ss(x[2], x[1]);
            break;
        case out_fwd_z_b:
            x[1] = ordered_mul_ss(x[1], lane0(v));
            x[2] = _mm_sub_ss(x[2], x[4]);
            break;
        case out_fwd_x_b:
            x[4] = lane0(v);
            x[4] = ordered_mul_ss(x[4], x[3]);
            x[0] = _mm_sub_ss(x[0], x[4]);
            break;
        case out_fwd_y_b:
            x[4] = lane0(v);
            x[4] = ordered_mul_ss(x[4], x[3]);
            x[4] = _mm_sub_ss(x[4], x[1]);
            break;
        default:
            break;
        }
    }

    void stored(Access a, std::uint32_t, std::uint32_t) {
        auto &fp = this->s.fp;
        if (a == Access::rx_spill || a == Access::ry_spill) {
            fp.pop();
        } else if (a == Access::len_spill) {
            fp.st(0) = std::fabs(fp.st(0));
            fp.status &= ~0x200u;
        }
    }

    bool should_normalize() const { return this->flags.cf || this->flags.zf; }
    std::uint32_t out_x() const { return low_bits(this->s.xmm[4]); }
    std::uint32_t out_y() const { return low_bits(this->s.xmm[0]); }
    std::uint32_t out_z() const { return low_bits(this->s.xmm[2]); }

    void run() {
        auto &gp = this->gp;
        Memory<Adapter> memory{*this};
        const auto outcome = logic::orthogonalize_vector3d::apply(memory, *this, gp[eax], gp[ecx]);
        this->reached(unsigned(outcome));
        gp[esp] = this->flags.plus(gp[esp], logic::stack_frame_bytes, 4);
        this->at(0x31c0bu);
        this->enter(logic::normalize3d_target, [&](State &v) { dispatch(v, logic::normalize3d_target, 0x31c0bu, true); });
    }
};

template<class State, class Reference, class Dispatch>
bool bridge(State &s, Reference reference, Dispatch dispatch) {
    return run_owner(s, 0x31b30u, 0x31c0bu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Dispatch>(v, c, t, dispatch); });
}
} // namespace halo2::native_orthogonalize_vector3d_detail
