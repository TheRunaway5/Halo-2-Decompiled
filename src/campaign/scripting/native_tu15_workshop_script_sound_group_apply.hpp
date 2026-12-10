#pragma once
// Boundary adapter for workshop script sound group preloader, 18D1D0
// (native_tu15_workshop_script_sound_group_apply_systems.hpp).
// ABI: eax=group_tag_handle -> void, direct child 128A20, RET 0.
// HALO2_REFERENCE_WORKSHOP_SCRIPT_SOUND_GROUP_APPLY=1 restores translated body.
// HALO2_VERIFY_WORKSHOP_SCRIPT_SOUND_GROUP_APPLY=1 verifies against reference.
#include "campaign/scripting/native_tu15_workshop_script_sound_group_apply_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>

namespace halo2::native_workshop_script_sound_group_apply_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_workshop_script_sound_group_apply;
using Access = logic::workshop_script_sound_group_apply::Access;
using Outcome = logic::workshop_script_sound_group_apply::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_WORKSHOP_SCRIPT_SOUND_GROUP_APPLY"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_WORKSHOP_SCRIPT_SOUND_GROUP_APPLY"); return v; }
enum Branch : unsigned { invalid_handle, empty_group, preloaded_entries, branch_count };
static_assert(unsigned(Outcome::preloaded_entries) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Workshop script sound group apply"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x18d1d5u, 0x18d1e4u, 0x18d1e8u, 0x18d1f4u, 0x18d1fau, 0x18d203u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::count_loop_r) + 1u);

template<class State, class Child>
struct Adapter : Port<State> {
    Child &child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Child &ch) : Port<State>(s, c, t, {}), child(ch) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t entry_handle() const { return this->gp[eax]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::tag_table_r:
        case Access::count_loop_r: this->gp[ecx] = v; break;
        case Access::tag_data_r: this->gp[esi] = v; break;
        case Access::count_init_r: this->gp[eax] = v; break;
        case Access::entries_base_r:
        case Access::entry_sound_r: this->gp[edx] = v; break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    bool check_valid(std::uint32_t h) { this->flags.minus(h, 0xffffffffu, 4); return !this->flags.zf; }
    std::uint32_t compute_tag_off(std::uint32_t h) {
        this->gp[eax] = this->flags.logic(h & 0xffffu, 4);
        this->gp[eax] = this->flags.shift(this->gp[eax], 4u, 4);
        this->push(0x18d1e3u, this->gp[esi]);
        return this->gp[eax];
    }
    bool begin_loop_positive(std::uint32_t cnt) {
        this->push(0x18d1ebu, this->gp[edi]);
        this->gp[edi] = this->flags.logic(this->gp[edi] ^ this->gp[edi], 4);
        this->flags.logic(cnt & cnt, 4);
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }
    std::uint32_t zero_idx() {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        return 0u;
    }
    std::uint32_t mul_stride(std::uint32_t idx) {
        this->gp[eax] = this->flags.product(idx, 0x58u);
        return this->gp[eax];
    }
    void call_sound_apply(std::uint32_t) {
        this->call(0x18d1feu, 0x18d203u, 0x128a20u, child);
    }
    bool step_loop(std::uint32_t &idx, std::uint32_t cnt) {
        this->gp[edi] = this->flags.increment(this->gp[edi], 4, false);
        this->gp[eax] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(this->gp[edi]))));
        idx = this->gp[eax];
        this->flags.minus(idx, cnt, 4);
        return this->flags.sf != this->flags.of;
    }
    void epilog_pop() {
        this->gp[edi] = this->pop(0x18d20eu);
        this->gp[esi] = this->pop(0x18d20fu);
        epilog_skip();
    }
    void epilog_skip() {
        this->ret(0x18d210u, 0u);
        this->publish(0x18d210u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::workshop_script_sound_group_apply::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Child>
bool bridge(State &s, Reference reference, Child child) {
    return run_owner(s, 0x18d1d0u, 0x18d210u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Child>(v, c, t, child); });
}
} // namespace halo2::native_workshop_script_sound_group_apply_detail
