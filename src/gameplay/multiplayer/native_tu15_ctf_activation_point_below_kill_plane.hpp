#pragma once
// Boundary adapter for CTF scenario kill-plane Z check, 165610
// (native_tu15_ctf_activation_point_below_kill_plane_systems.hpp).
// ABI: edx=object_datum -> al=bool (upper bytes of eax preserve ah from lahf), RET 0.
// HALO2_REFERENCE_CTF_ACTIVATION_POINT_BELOW_KILL_PLANE=1 restores translated body.
// HALO2_VERIFY_CTF_ACTIVATION_POINT_BELOW_KILL_PLANE=1 verifies against reference.
#include "gameplay/multiplayer/native_tu15_ctf_activation_point_below_kill_plane_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <immintrin.h>

namespace halo2::native_ctf_activation_point_below_kill_plane_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ctf_activation_point_below_kill_plane;
using Access = logic::ctf_activation_point_below_kill_plane::Access;
using Outcome = logic::ctf_activation_point_below_kill_plane::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CTF_ACTIVATION_POINT_BELOW_KILL_PLANE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CTF_ACTIVATION_POINT_BELOW_KILL_PLANE"); return v; }
enum Branch : unsigned { no_kill_plane, plane_disabled_or_null, above_or_equal, below_kill_plane, branch_count };
static_assert(unsigned(Outcome::below_kill_plane) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"CTF activation point below kill plane"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x165610u, 0x165615u, 0x165626u, 0x16562cu, 0x165631u, 0x16564du, 0x165652u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::point_z_r) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp() const { return this->gp[Register::esp]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::scenario_r) this->gp[eax] = v;
        else if (a == Access::plane_count_r) this->gp[ecx] = v;
        else if (a == Access::plane_ptr_r) this->gp[esi] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    bool alloc_frame_and_test_count(std::uint32_t count) {
        this->gp[Register::esp] = this->flags.minus(this->gp[Register::esp], 0xcu, 4);
        this->push(0x16561eu, this->gp[ebx]);
        const std::uint8_t zero_bl = std::uint8_t(this->flags.logic(0u, 1));
        this->gp[ebx] = (this->gp[ebx] & 0xffffff00u) | zero_bl;
        this->flags.logic(count & count, 4);
        return !(this->flags.zf || (this->flags.sf != this->flags.of));
    }
    void push_esi() { this->push(0x165625u, this->gp[esi]); }
    bool is_plane_nonzero(std::uint32_t plane_bits, std::uint32_t zero_bits) {
        this->s.xmm[0] = _mm_set_ss(std::bit_cast<float>(plane_bits));
        this->flags.scalar_compare(this->s.xmm[0], _mm_set_ss(std::bit_cast<float>(zero_bits)), true);
        const std::uint8_t ah = std::uint8_t(this->flags.bits() | 2u);
        this->gp[eax] = (this->gp[eax] & 0xffff00ffu) | (std::uint32_t(ah) << 8u);
        this->flags.logic(ah & 0x44u, 1);
        return this->flags.pf;
    }
    bool test_object_nonnull(std::uint32_t obj) {
        this->flags.logic(obj & obj, 4);
        return !this->flags.zf;
    }
    void call_query_position(std::uint32_t obj) {
        this->gp[ecx] = this->gp[Register::esp] + 8u;
        this->gp[eax] = obj;
        this->call_routed(route, 0x165648u, 0x16564du, logic::kQueryObjectPositionTarget);
    }
    bool is_below_plane(std::uint32_t plane_bits, std::uint32_t point_z_bits) {
        this->s.xmm[0] = _mm_set_ss(std::bit_cast<float>(plane_bits));
        this->flags.scalar_compare(this->s.xmm[0], _mm_set_ss(std::bit_cast<float>(point_z_bits)), false);
        return !(this->flags.cf || this->flags.zf);
    }
    void finish_true_pop_esi() {
        this->gp[esi] = this->pop(0x165659u);
        this->gp[eax] = (this->gp[eax] & 0xffffff00u) | 1u;
        this->gp[ebx] = this->pop(0x16565cu);
        this->gp[Register::esp] = this->flags.plus(this->gp[Register::esp], 0xcu, 4);
        this->ret(0x165660u, 0u);
        this->publish(0x165660u);
    }
    void finish_false_pop_esi() {
        this->gp[esi] = this->pop(0x165661u);
        this->gp[eax] = (this->gp[eax] & 0xffffff00u) | (this->gp[ebx] & 0xffu);
        this->gp[ebx] = this->pop(0x165664u);
        this->gp[Register::esp] = this->flags.plus(this->gp[Register::esp], 0xcu, 4);
        this->ret(0x165668u, 0u);
        this->publish(0x165668u);
    }
    void finish_no_esi() {
        this->gp[eax] = (this->gp[eax] & 0xffffff00u) | (this->gp[ebx] & 0xffu);
        this->gp[ebx] = this->pop(0x16566bu);
        this->gp[Register::esp] = this->flags.plus(this->gp[Register::esp], 0xcu, 4);
        this->ret(0x16566fu, 0u);
        this->publish(0x16566fu);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ctf_activation_point_below_kill_plane::run(memory, *this, this->gp[edx]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x165610u, 0x16566fu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_ctf_activation_point_below_kill_plane_detail
