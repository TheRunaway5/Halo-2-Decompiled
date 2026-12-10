#pragma once
// Boundary adapter for cinematic projectile clearer, FD190
// (native_tu15_cinematic_clear_projectiles_systems.hpp).
// ABI: void -> void (RET 0).
// HALO2_REFERENCE_CINEMATIC_CLEAR_PROJECTILES=1 restores the translated body.
// HALO2_VERIFY_CINEMATIC_CLEAR_PROJECTILES=1 records the native run and replays
// the unmodified translated body against it.
#include "campaign/native_tu15_cinematic_clear_projectiles_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_cinematic_clear_projectiles_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_cinematic_clear_projectiles;
using Access = logic::cinematic_clear_projectiles::Access;
using Outcome = logic::cinematic_clear_projectiles::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CINEMATIC_CLEAR_PROJECTILES"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CINEMATIC_CLEAR_PROJECTILES"); return v; }
enum Branch : unsigned { skipped_mode_four, empty_projectiles, deleted_projectiles, branch_count };
static_assert(unsigned(Outcome::deleted_projectiles) == Branch::deleted_projectiles);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Cinematic clear projectiles"}; return v; }

template<class State, class Route> struct Adapter : Port<State> {
    Route route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[esp] + off; }

    std::uint32_t instruction(Access a, std::uint32_t) const {
        switch (a) {
        case Access::game_options_ptr_read: return 0xfd190u;
        case Access::mode_byte_read: return 0xfd195u;
        case Access::iter_sentinel_write: return 0xfd1a5u;
        case Access::iter_mask_write: return 0xfd1adu;
        case Access::iter_flag_write: return 0xfd1b5u;
        case Access::iter_index_write: return 0xfd1bau;
        case Access::iter_datum_write: return 0xfd1c1u;
        case Access::init_obj_ptr_write: return 0xfd1d0u;
        case Access::iter_datum_read: return 0xfd1d5u;
        case Access::next_obj_ptr_write: return 0xfd1ebu;
        }
        return 0xfd190u;
    }

    bool alloc_and_is_skip_mode(std::uint32_t alloc_bytes, std::uint32_t mode, std::uint32_t skip_val) {
        this->gp[esp] = this->flags.minus(this->gp[esp], alloc_bytes, 4);
        this->flags.minus(mode & 0xffu, skip_val & 0xffu, 1);
        return this->flags.zf;
    }

    void push_iter_ptr() {
        this->gp[ecx] = this->gp[esp] + 4u;
        this->push(0xfd1a4u, this->gp[ecx]);
    }

    std::uint32_t call_iter_initial(std::uint32_t target) {
        this->call_routed(route, 0xfd1c9u, 0xfd1ceu, target);
        return this->gp[eax];
    }

    bool test_obj_nonnull(std::uint32_t obj) {
        this->flags.logic(obj & obj, 4);
        return !this->flags.zf;
    }

    void call_delete(std::uint32_t datum, std::uint32_t target) {
        this->push(0xfd1d9u, datum);
        this->call_routed(route, 0xfd1dau, 0xfd1dfu, target);
    }

    std::uint32_t call_iter_next(std::uint32_t target) {
        this->gp[eax] = this->gp[esp] + 4u;
        this->push(0xfd1e3u, this->gp[eax]);
        this->call_routed(route, 0xfd1e4u, 0xfd1e9u, target);
        return this->gp[eax];
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        switch (a) {
        case Access::game_options_ptr_read: this->gp[eax] = value; break;
        case Access::mode_byte_read:
            this->gp[ecx] = (this->gp[ecx] & 0xffffff00u) | (value & 0xffu);
            break;
        case Access::iter_datum_read: this->gp[edx] = value; break;
        default: break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void finish(std::uint32_t alloc_bytes) {
        this->gp[esp] = this->flags.plus(this->gp[esp], alloc_bytes, 4);
        this->ret(0xfd1f3u, 0u);
        this->publish(0xfd1f3u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::cinematic_clear_projectiles::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0xfd190u, 0xfd1f3u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route>(v, c, t, route);
        });
}
} // namespace halo2::native_cinematic_clear_projectiles_detail
