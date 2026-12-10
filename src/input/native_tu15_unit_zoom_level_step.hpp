#pragma once
// Boundary adapter for unit zoom level advance step, CAE40
// (native_tu15_unit_zoom_level_step_systems.hpp).
// ABI: EAX = unit_handle, ECX = current_zoom -> EAX = next_zoom or -1 (or tail
// JMP 0x1060E0 with EAX = weapon_handle), RET 0.
// HALO2_REFERENCE_UNIT_ZOOM_LEVEL_STEP=1 restores the translated body.
// HALO2_VERIFY_UNIT_ZOOM_LEVEL_STEP=1 records the native run and replays
// the unmodified translated body against it.
#include "input/native_tu15_unit_zoom_level_step_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <utility>

namespace halo2::native_unit_zoom_level_step_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_unit_zoom_level_step;
using Access = logic::unit_zoom_level_step::Access;
using Outcome = logic::unit_zoom_level_step::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_UNIT_ZOOM_LEVEL_STEP"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_UNIT_ZOOM_LEVEL_STEP"); return v; }
enum Branch : unsigned {
    weapon_zoom_tail_forwarded,
    weapon_zoom_suppressed,
    no_binocular_zoom,
    binocular_zoom_maxed,
    binocular_zoom_incremented,
    branch_count,
};
static_assert(unsigned(Outcome::binocular_zoom_incremented) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Unit zoom level step"}; return v; }

inline constexpr std::uint32_t sites[]{
    0xcae47u, 0xcae4du, 0xcae53u, 0xcae57u, 0xcae6bu,
    0xcae7au, 0xcae88u, 0xcae8cu, 0xcae8eu, 0xcae9du,
    0xcaea1u, 0xcaeaau, 0xcaec1u, 0xcaec7u, 0xcaecdu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::binocular_levels_read) + 1u);

template<class State, class TailChild, bool PublishInstructions = false>
struct Adapter : Port<State, PublishInstructions> {
    TailChild &tail_child;
    bool did_tail{false};
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, TailChild &tc)
        : Port<State, PublishInstructions>(s, c, t, {}), tail_child(tc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    std::uint32_t prologue_and_mask_unit(std::uint32_t mask) {
        this->push(0xcae40u, this->gp[esi]);
        this->at(0xcae41u);
        this->gp[eax] = this->flags.logic(this->gp[eax] & mask, 4);
        this->push(0xcae46u, this->gp[edi]);
        return this->gp[eax];
    }
    std::pair<bool, std::uint32_t> check_weapon_slot(std::uint8_t slot8) {
        const std::uint16_t s16 = std::uint16_t(std::int16_t(std::bit_cast<std::int8_t>(slot8)));
        this->gp[edx] = (this->gp[edx] & ~0xffffu) | s16;
        this->at(0xcae5fu);
        this->gp[esi] = this->flags.logic(this->gp[esi] | 0xffffffffu, 4);
        this->at(0xcae62u);
        this->flags.minus(this->gp[edx] & 0xffffu, 0xffffu, 2);
        this->at(0xcae66u);
        if (this->flags.zf) return {false, 0u};
        this->at(0xcae68u);
        this->gp[edx] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(this->gp[edx] & 0xffffu))));
        return {true, this->gp[edx]};
    }
    void set_weapon_handle(std::uint32_t wh) { this->gp[esi] = wh; }
    bool init_result_and_is_weapon_invalid(std::uint32_t inv) {
        this->at(0xcae72u);
        this->gp[eax] = this->flags.logic(this->gp[eax] | 0xffffffffu, 4);
        this->at(0xcae75u);
        this->flags.minus(this->gp[esi], inv, 4);
        this->at(0xcae78u);
        return this->flags.zf;
    }
    std::uint32_t compute_weapon_index(std::uint32_t mask) {
        this->at(0xcae7du);
        this->gp[edx] = this->gp[esi];
        this->at(0xcae7fu);
        this->gp[edx] = this->flags.logic(this->gp[edx] & mask, 4);
        const std::uint32_t idx = this->gp[edx];
        this->at(0xcae85u);
        this->gp[edx] = idx * 3u;
        return idx;
    }
    std::uint32_t compute_tag_off(std::uint32_t wtag, std::uint32_t mask, std::uint32_t shift) {
        this->at(0xcae94u);
        this->gp[edx] = this->flags.logic(wtag & mask, 4);
        this->at(0xcae9au);
        this->gp[edx] = this->flags.shift(this->gp[edx], shift, 4);
        return this->gp[edx];
    }
    void mask_weapon_flag(std::uint8_t wf, std::uint8_t mask) {
        this->gp[edx] = (this->gp[edx] & ~0xffu) | wf;
        this->at(0xcaea7u);
        const std::uint8_t m = std::uint8_t(this->flags.logic((this->gp[edx] & 0xffu) & mask, 1) & 0xffu);
        this->gp[edx] = (this->gp[edx] & ~0xffu) | m;
    }
    bool weapon_has_zoom(std::uint16_t zlev) {
        this->flags.minus(zlev, 0u, 2);
        this->at(0xcaeb2u);
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }
    void tail_enter_weapon_zoom(std::uint32_t target) {
        this->gp[edi] = this->pop(0xcaeb4u);
        this->at(0xcaeb5u);
        this->gp[eax] = this->gp[esi];
        this->gp[esi] = this->pop(0xcaeb7u);
        did_tail = true;
        this->reached(Branch::weapon_zoom_tail_forwarded);
        this->at(0xcaeb8u);
        this->enter(target, tail_child);
    }
    bool is_weapon_suppress_set() {
        const std::uint8_t dl = std::uint8_t(this->gp[edx] & 0xffu);
        this->at(0xcaebdu);
        this->flags.logic(dl & dl, 1);
        this->at(0xcaebfu);
        return !this->flags.zf;
    }
    bool has_binocular_levels(std::uint32_t bino) {
        this->gp[edx] = bino;
        this->at(0xcaed3u);
        this->flags.logic(bino & bino, 4);
        this->at(0xcaed5u);
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }
    bool try_increment_binocular(std::uint32_t bino) {
        this->at(0xcaed7u);
        this->gp[esi] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(this->gp[ecx] & 0xffffu))));
        this->at(0xcaedau);
        this->gp[esi] = this->flags.increment(this->gp[esi], 4, false);
        this->at(0xcaedbu);
        this->flags.minus(this->gp[esi], bino, 4);
        this->at(0xcaeddu);
        if (this->flags.sf == this->flags.of) return false;
        this->at(0xcaedfu);
        this->gp[eax] = this->gp[ecx] + 1u;
        return true;
    }
    void finish() {
        this->gp[edi] = this->pop(0xcaee2u);
        this->gp[esi] = this->pop(0xcaee3u);
        this->ret(0xcaee4u, 0u);
        this->publish(0xcaee4u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        switch (a) {
        case object_table_read: this->gp[edi] = v; break;
        case object_data_unit_read:
            this->gp[edx] = v;
            this->at(0xcae50u);
            this->gp[eax] *= 3u;
            break;
        case unit_ptr_read: this->gp[eax] = v; break;
        case object_data_weapon_read: this->gp[edi] = v; break;
        case weapon_ptr_read: this->gp[edx] = v; break;
        case weapon_tag_datum_read: this->gp[edx] = v; break;
        case tag_instances_read: this->gp[edi] = v; break;
        case weapon_def_read: this->gp[edi] = v; break;
        case game_globals_read:
        case player_control_read:
        case binocular_levels_read: this->gp[edx] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::unit_zoom_level_step::run(memory, *this);
        if (!did_tail) this->reached(unsigned(outcome));
    }
};

template<class State, class TailChild>
void run_native(State &s, TailChild tail_child) {
    Adapter<State, TailChild, true> owner(s, nullptr, nullptr, tail_child);
    owner.run();
}

template<class State, class Reference, class TailChild>
bool bridge(State &s, Reference reference, TailChild tail_child) {
    return run_owner(s, 0xcae40u, 0xcaee4u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, TailChild>(v, c, t, tail_child); });
}
} // namespace halo2::native_unit_zoom_level_step_detail
