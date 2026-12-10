#pragma once
// Boundary adapter for vehicle active-control deactivation check, F20C0
// (native_tu15_vehicle_active_controls_check_systems.hpp).
// ABI: EAX = vehicle_datum -> EAX = 0 or 1 (RET 0).
// HALO2_REFERENCE_VEHICLE_ACTIVE_CONTROLS_CHECK=1 restores the translated body.
// HALO2_VERIFY_VEHICLE_ACTIVE_CONTROLS_CHECK=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/native_tu15_vehicle_active_controls_check_systems.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_vehicle_active_controls_check_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_vehicle_active_controls_check;
using Access = logic::vehicle_active_controls_check::Access;
using Outcome = logic::vehicle_active_controls_check::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_VEHICLE_ACTIVE_CONTROLS_CHECK"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_VEHICLE_ACTIVE_CONTROLS_CHECK"); return v; }
enum Branch : unsigned {
    active_bit0_float,
    active_bit0_aux,
    active_bit1,
    active_bit2,
    active_bit3,
    active_bit5,
    inactive,
    branch_count,
};
static_assert(unsigned(Outcome::inactive) == Branch::inactive);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Vehicle active controls check"}; return v; }

inline constexpr std::uint32_t sites[]{
    0xf20c0u, 0xf20c6u, 0xf20d4u, 0xf20d8u, 0xf20dau, 0xf20e8u, 0xf20ecu,
    0xf20f5u, 0xf2106u, 0xf210fu, 0xf211du, 0xf2137u, 0xf2151u, 0xf216au,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::control_358_read) + 1u);

inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    std::uint32_t zero_xmm0_and_obj_triple(std::uint32_t vehicle_datum) {
        this->s.xmm[0] = _mm_xor_ps(this->s.xmm[0], this->s.xmm[0]);
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(vehicle_datum & 0xffffu, 4);
        gp[eax] = gp[eax] + gp[eax] * 2u;
        return gp[eax];
    }

    std::uint32_t compute_tag_off(std::uint32_t obj_tag) {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(obj_tag & 0xffffu, 4);
        gp[eax] = this->flags.shift(gp[eax], 4u, 4);
        return gp[eax];
    }

    bool test_bit0(std::uint32_t fl0) {
        this->flags.logic((fl0 & 0xffu) & 1u, 1);
        return !this->flags.zf;
    }

    bool scalar_nonzero_ucomiss(std::uint32_t fbits) {
        this->s.xmm[1] = scalar(fbits);
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[0], true);
        const std::uint32_t ah = (this->flags.bits() | 2u) & 0xffu;
        this->gp[eax] = (this->gp[eax] & 0xffff00ffu) | (ah << 8u);
        this->flags.logic(ah & 0x44u, 1);
        return this->flags.pf;
    }

    bool aux_byte_active(std::uint32_t aux) {
        this->flags.minus(aux & 0xffu, logic::inactive_aux_byte, 1);
        return !this->flags.zf;
    }

    bool test_shifted_bit_eax(std::uint32_t fl, unsigned shift) {
        auto &gp = this->gp;
        gp[eax] = fl;
        gp[eax] = this->flags.right(gp[eax], shift, 4, false);
        this->flags.logic((gp[eax] & 0xffu) & 1u, 1);
        return !this->flags.zf;
    }

    bool test_bit5_edx(std::uint32_t fl) {
        auto &gp = this->gp;
        gp[edx] = this->flags.right(fl, 5u, 4, false);
        this->flags.logic((gp[edx] & 0xffu) & 1u, 1);
        return !this->flags.zf;
    }

    void finish_true() {
        this->gp[eax] = 1u;
        this->ret(0xf2180u, 0u);
        this->publish(0xf2180u);
    }

    void finish_false() {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->ret(0xf2183u, 0u);
        this->publish(0xf2183u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        using enum Access;
        switch (a) {
        case objects_array_ptr:
        case object_ptr_read:
            gp[ecx] = v;
            break;
        case objects_data_ptr:
        case tag_instances_ptr:
        case veh_def_ptr_read:
        case flags_dword_read:
            gp[edx] = v;
            break;
        case obj_tag_datum_read:
            gp[eax] = v;
            break;
        case control_354_read:
        case control_35c_read:
        case control_25c_read:
        case control_260_read:
        case control_358_read:
            this->s.xmm[1] = scalar(v);
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::vehicle_active_controls_check::run(memory, *this, this->gp[eax]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0xf20c0u, 0xf2183u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_vehicle_active_controls_check_detail
