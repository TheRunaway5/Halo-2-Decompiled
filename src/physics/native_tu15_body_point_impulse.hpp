#pragma once
// Boundary adapter for Havok body point impulse, 324F80
// (native_tu15_body_point_impulse_systems.hpp).
// ABI: ECX = motion_ptr, [ESP+4] = impulse_vec4_ptr, [ESP+8] = point_vec4_ptr (RET 8).
// HALO2_REFERENCE_BODY_POINT_IMPULSE=1 restores the translated body.
// HALO2_VERIFY_BODY_POINT_IMPULSE=1 records the native run and replays the
// unmodified translated body against it.
#include "physics/native_tu15_body_point_impulse_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>

namespace halo2::native_body_point_impulse_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_body_point_impulse;
using Access = logic::body_point_impulse::Access;
using Outcome = logic::body_point_impulse::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_BODY_POINT_IMPULSE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_BODY_POINT_IMPULSE"); return v; }
enum Branch : unsigned { applied, branch_count };
static_assert(unsigned(Outcome::applied) == Branch::applied);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Body point impulse"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x324f89u, 0x324f8cu, 0x324f8fu, 0x324f93u, 0x324f99u,
    0x324f9cu, 0x324fa6u, 0x324fb0u, 0x324fb4u, 0x324fb8u,
    0x324fbeu, 0x324fc1u, 0x324fedu, 0x324ff7u, 0x32503au,
    0x325044u, 0x325058u, 0x32507du, 0x325087u, 0x325094u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::angular_vel_write) + 1u);

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) { return sites[unsigned(a)]; }

    void open_frame() {
        auto &gp = this->gp;
        this->push(0x324f80u, gp[ebp]);
        gp[ebp] = gp[esp];
        gp[esp] = this->flags.logic(gp[esp] & logic::stack_align_mask, 4);
        gp[esp] = this->flags.minus(gp[esp], logic::stack_frame_bytes, 4);
    }

    std::uint32_t impulse_arg_addr() const { return this->gp[ebp] + 0x8u; }
    std::uint32_t point_arg_addr() const { return this->gp[ebp] + 0xcu; }
    std::uint32_t inv_mass_spill_addr() const { return this->gp[esp] + 0xcu; }

    __m128 xmm(unsigned index) const { return this->s.xmm[index]; }
    void set_xmm(unsigned index, __m128 v) { this->s.xmm[index] = v; }

    void close_frame() {
        this->gp[esp] = this->gp[ebp];
        this->gp[ebp] = this->pop(0x32509au);
        this->ret(0x32509bu, 8u);
        this->publish(0x32509bu);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        switch (a) {
        case inv_mass_load:
        case impulse_ptr_arg:
            this->gp[eax] = v;
            break;
        case point_ptr_arg:
            this->gp[edx] = v;
            break;
        case inv_mass_reload:
            this->s.xmm[0] = _mm_set_ss(std::bit_cast<float>(v));
            break;
        default:
            break;
        }
    }

    void loaded_vector(Access a, std::uint32_t, __m128 v) {
        using enum Access;
        switch (a) {
        case linear_vel_read:
        case contact_point_load:
        case inv_inertia_load:
        case rot_col0_second:
            this->s.xmm[0] = v;
            break;
        case impulse_linear_load:
        case center_of_mass_load:
        case impulse_angular_load:
        case angular_vel_read:
            this->s.xmm[1] = v;
            break;
        case rot_col0_first:
        case rot_col2_second:
            this->s.xmm[2] = v;
            break;
        case rot_col2_first:
        case rot_col1_second:
            this->s.xmm[3] = v;
            break;
        case rot_col1_first:
            this->s.xmm[5] = v;
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::body_point_impulse::apply(memory, *this, this->gp[ecx]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference> bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x324f80u, 0x32509bu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_body_point_impulse_detail
