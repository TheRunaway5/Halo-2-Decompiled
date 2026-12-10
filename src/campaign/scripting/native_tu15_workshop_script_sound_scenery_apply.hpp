#pragma once
// Boundary adapter for workshop script sound preload trigger, 128A20
// (native_tu15_workshop_script_sound_scenery_apply_systems.hpp).
// ABI: edx=sound_tag_handle -> void, child 21F260, RET 0.
// HALO2_REFERENCE_WORKSHOP_SCRIPT_SOUND_SCENERY_APPLY=1 restores translated body.
// HALO2_VERIFY_WORKSHOP_SCRIPT_SOUND_SCENERY_APPLY=1 verifies against reference.
#include "campaign/scripting/native_tu15_workshop_script_sound_scenery_apply_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>

namespace halo2::native_workshop_script_sound_scenery_apply_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_workshop_script_sound_scenery_apply;
using Access = logic::workshop_script_sound_scenery_apply::Access;
using Outcome = logic::workshop_script_sound_scenery_apply::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_WORKSHOP_SCRIPT_SOUND_SCENERY_APPLY"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_WORKSHOP_SCRIPT_SOUND_SCENERY_APPLY"); return v; }
enum Branch : unsigned { invalid_or_empty_sound, zero_permutations, dispatched_preload, branch_count };
static_assert(unsigned(Outcome::dispatched_preload) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Workshop script sound scenery apply"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x128a25u, 0x128a35u, 0x128a39u, 0x128a40u, 0x128a44u,
    0x128a4bu, 0x128a51u, 0x128a5cu, 0x128a60u, 0x128a63u, 0x128a69u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::perm_chunk_idx_r) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r) : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t entry_handle() const { return this->gp[edx]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::tag_table_r:
        case Access::gestalt_r:
        case Access::chunks_base_r: this->gp[ecx] = v; break;
        case Access::tag_data_r: this->gp[eax] = v; break;
        case Access::pr_count_r: this->gp[ecx] = (this->gp[ecx] & ~0xffu) | (v & 0xffu); break;
        case Access::pr_index_r:
        case Access::pr_first_perm_r:
        case Access::perm_chunk_idx_r:
            this->gp[eax] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(v))));
            break;
        case Access::pr_base_r:
        case Access::perm_base_r: this->gp[esi] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    bool check_valid(std::uint32_t h) { this->flags.minus(h, 0xffffffffu, 4); return !this->flags.zf; }
    std::uint32_t compute_tag_off(std::uint32_t h) {
        this->gp[eax] = this->flags.logic(h & 0xffffu, 4);
        this->gp[eax] = this->flags.shift(this->gp[eax], 4u, 4);
        return this->gp[eax];
    }
    bool check_nonzero8(std::uint8_t b) { this->flags.logic(b & b, 1); return !this->flags.zf; }
    void save_esi() { this->push(0x128a4au, this->gp[esi]); }
    std::uint32_t compute_pr_off(std::uint16_t) {
        this->gp[eax] = this->gp[eax] + this->gp[eax] * 2u;
        return this->gp[eax] * 4u;
    }
    std::uint32_t set_pr_ptr(std::uint32_t p) { this->gp[eax] = p; return p; }
    bool check_nonzero16(std::uint16_t cnt) { this->flags.minus(cnt, 0u, 2); return !this->flags.zf; }
    std::uint32_t shift_perm(std::uint16_t) {
        this->gp[eax] = this->flags.shift(this->gp[eax], 4u, 4);
        return this->gp[eax];
    }
    void call_preload(std::uint32_t chunks_base, std::uint16_t, std::uint32_t tag_handle) {
        this->gp[eax] = this->gp[eax] + this->gp[eax] * 2u;
        this->push(0x128a71u, 2u);
        this->gp[eax] = chunks_base + this->gp[eax] * 4u;
        this->push(0x128a76u, this->gp[eax]);
        this->push(0x128a77u, tag_handle);
        this->call_routed(route, 0x128a78u, 0x128a7du, logic::kPreloadTarget);
    }
    void restore_esi_and_epilog() {
        this->gp[esi] = this->pop(0x128a7du);
        epilog();
    }
    void epilog() {
        this->ret(0x128a7eu, 0u);
        this->publish(0x128a7eu);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::workshop_script_sound_scenery_apply::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x128a20u, 0x128a7eu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_workshop_script_sound_scenery_apply_detail
