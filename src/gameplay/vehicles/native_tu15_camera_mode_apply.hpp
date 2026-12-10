#pragma once
// Boundary adapter for camera mode apply helper, 158900
// (native_tu15_camera_mode_apply_systems.hpp).
// ABI: EAX = player_index, EDX = handler, [ESP+4] = apply_fov (byte) -> void (RET 4).
// HALO2_REFERENCE_CAMERA_MODE_APPLY=1 restores the translated body.
// HALO2_VERIFY_CAMERA_MODE_APPLY=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "gameplay/vehicles/native_tu15_camera_mode_apply_systems.hpp"

namespace halo2::native_camera_mode_apply_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_camera_mode_apply;
using Access = logic::camera_mode_apply::Access;
using Outcome = logic::camera_mode_apply::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CAMERA_MODE_APPLY"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CAMERA_MODE_APPLY"); return v; }
enum Branch : unsigned {
    no_fov_update,
    camera_disabled,
    dead_fov_written,
    track_fov_written,
    default_fov_written,
    fov_equals_zero_skipped,
    branch_count
};
static_assert(unsigned(Outcome::fov_equals_zero_skipped) == Branch::fov_equals_zero_skipped);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Camera mode apply"}; return v; }

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[esp] + off; }

    std::uint32_t instruction(Access a, std::uint32_t) const {
        switch (a) {
        case Access::unit_one_read: return 0x158900u;
        case Access::apply_flag_read: return 0x15890bu;
        case Access::handler_write: return 0x15891au;
        case Access::blend_weight_write: return 0x15891du;
        case Access::blend_active_write: return 0x158925u;
        case Access::camera_enabled_read: return 0x15892eu;
        case Access::camera_globals_ptr_read: return 0x15893du;
        case Access::camera_params_ptr_read: return 0x158942u;
        case Access::dead_fov_read: return 0x15894au;
        case Access::track_fov_read: return 0x158959u;
        case Access::default_fov_read: return 0x158960u;
        case Access::zero_float_read: return 0x158965u;
        case Access::active_fov_write: return 0x158972u;
        }
        return 0x158900u;
    }

    std::uint32_t compute_slot(std::uint32_t player_index) {
        this->gp[ecx] = player_index + player_index * 4u;
        return (this->gp[ecx] << 6u) + logic::director_slots_base;
    }

    bool finalize_slot_and_test_flag(std::uint32_t apply_flag) {
        this->gp[ecx] = this->flags.shift(this->gp[ecx], 6u, 4);
        this->gp[ecx] = this->flags.plus(this->gp[ecx], logic::director_slots_base, 4);
        this->flags.logic(apply_flag & 0xffu, 1);
        return !this->flags.zf;
    }

    bool test_enabled(std::uint32_t enabled) {
        this->flags.logic(enabled & enabled, 4);
        return !this->flags.zf;
    }

    bool cmp_dead_handler(std::uint32_t handler) {
        this->flags.minus(handler, logic::dead_camera_handler, 4);
        return this->flags.zf;
    }

    bool cmp_track_handler(std::uint32_t handler) {
        this->flags.minus(handler, logic::track_camera_handler, 4);
        return this->flags.zf;
    }

    bool compare_fov_neq_zero(std::uint32_t, std::uint32_t zero_bits) {
        this->flags.scalar_compare(this->s.xmm[0], _mm_set_ss(physics_step_detail::f(zero_bits)), true);
        const std::uint32_t ah = (this->flags.bits() | 2u) & 0xffu;
        this->gp[eax] = (this->gp[eax] & 0xffff00ffu) | (ah << 8u);
        this->flags.logic(ah & 0x44u, 1);
        return this->flags.pf;
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        switch (a) {
        case Access::unit_one_read:
        case Access::dead_fov_read:
        case Access::track_fov_read:
        case Access::default_fov_read:
            this->s.xmm[0] = _mm_set_ss(physics_step_detail::f(value));
            break;
        case Access::apply_flag_read:
            this->gp[eax] = (this->gp[eax] & 0xffffff00u) | (value & 0xffu);
            break;
        case Access::camera_enabled_read:
        case Access::camera_globals_ptr_read:
        case Access::camera_params_ptr_read:
            this->gp[eax] = value;
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void finish(std::uint32_t cleanup_bytes) {
        this->ret(0x158977u, cleanup_bytes);
        this->publish(0x158977u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::camera_mode_apply::run(memory, *this, this->gp[eax], this->gp[edx]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x158900u, 0x158977u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_camera_mode_apply_detail
