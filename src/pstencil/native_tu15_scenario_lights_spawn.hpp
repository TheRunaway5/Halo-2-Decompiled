#pragma once
// Boundary adapter for scenario placement lights initializer, C29F0
// (native_tu15_scenario_lights_spawn_systems.hpp).
// ABI: EAX = load_mode (RET 0); calls direct run_c2550.
// HALO2_REFERENCE_SCENARIO_LIGHTS_SPAWN=1 restores the translated body.
// HALO2_VERIFY_SCENARIO_LIGHTS_SPAWN=1 records the native run and replays the
// unmodified translated body against it.
#include "pstencil/native_tu15_scenario_lights_spawn_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_scenario_lights_spawn_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_scenario_lights_spawn;
using Access = logic::scenario_lights_spawn::Access;
using Outcome = logic::scenario_lights_spawn::Outcome;
using Kept = logic::scenario_lights_spawn::Kept;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SCENARIO_LIGHTS_SPAWN"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SCENARIO_LIGHTS_SPAWN"); return v; }
enum Branch : unsigned {
    empty_placements,
    processed_placements,
    mode_a,
    mode_b,
    mode_other,
    skip_palette_none,
    skip_palette_neg,
    skip_palette_oob,
    skip_tag_none,
    spawned_light,
    branch_count
};
static_assert(unsigned(Outcome::processed_placements) == Branch::processed_placements);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Scenario lights spawn"}; return v; }

inline constexpr std::uint32_t sites[]{
    0xc29f4u, 0xc29ffu, 0xc2a05u, 0xc2a09u, 0xc2a21u, 0xc2a27u,
    0xc2a36u, 0xc2a3eu, 0xc2a4bu, 0xc2a54u, 0xc2a5fu, 0xc2a65u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::placement_count_reload) + 1u);

template<class State, class SpawnChild> struct Adapter : Port<State> {
    SpawnChild &spawn_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, SpawnChild &sc)
        : Port<State>(s, c, t, {}), spawn_child(sc) {}

    std::uint32_t instruction(Access a, std::uint32_t) { return sites[unsigned(a)]; }

    void mark_mode_a() { this->reached(Branch::mode_a); }
    void mark_mode_b() { this->reached(Branch::mode_b); }
    void mark_mode_other() { this->reached(Branch::mode_other); }
    void mark_skip_palette_none() { this->reached(Branch::skip_palette_none); }
    void mark_skip_palette_neg() { this->reached(Branch::skip_palette_neg); }
    void mark_skip_palette_oob() { this->reached(Branch::skip_palette_oob); }
    void mark_skip_tag_none() { this->reached(Branch::skip_tag_none); }
    void mark_spawned_light() { this->reached(Branch::spawned_light); }

    void push_local_ecx() { this->push(0xc29f0u, this->gp[ecx]); }
    std::uint32_t esp_offset(std::uint32_t off) const { return this->gp[esp] + off; }

    bool cmp_mode_a(std::uint32_t m) {
        this->flags.minus(m, logic::flag_mode_a, 4);
        return this->flags.zf != 0;
    }

    bool cmp_mode_b(std::uint32_t m) {
        this->flags.minus(m, logic::flag_mode_b, 4);
        return this->flags.zf != 0;
    }

    bool save_loop_regs_and_check_positive(std::uint32_t count_addr, std::uint32_t count) {
        auto &gp = this->gp;
        this->push(0xc2a0fu, gp[ebx]);
        gp[ebx] = count_addr;
        this->push(0xc2a16u, gp[esi]);
        gp[esi] = this->flags.logic(0u, 4);
        this->flags.logic(count & count, 4);
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }

    void push_ebp_edi_zero() {
        auto &gp = this->gp;
        this->push(0xc2a1du, gp[ebp]);
        this->push(0xc2a1eu, gp[edi]);
        gp[edi] = this->flags.logic(0u, 4);
    }

    std::uint32_t add_placement_ptr(std::uint32_t base, std::uint32_t off) {
        this->gp[ecx] = this->flags.plus(base, off, 4);
        return this->gp[ecx];
    }

    bool is_invalid_datum(std::uint32_t d) {
        this->flags.minus(d, logic::invalid_datum, 4);
        return this->flags.zf != 0;
    }

    bool is_negative(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return this->flags.sf != this->flags.of;
    }

    bool is_ge_signed(std::uint32_t a, std::uint32_t b) {
        this->flags.minus(a, b, 4);
        return this->flags.sf == this->flags.of;
    }

    std::uint32_t compute_palette_entry(std::uint32_t pal_data, std::uint32_t pal_idx) {
        auto &gp = this->gp;
        gp[eax] = pal_idx + pal_idx * 4u;
        gp[eax] = pal_data + gp[eax] * 8u;
        return gp[eax];
    }

    void push_light_ptr(std::uint32_t ptr) { this->push(0xc2a53u, ptr); }

    void call_light_spawn(std::uint32_t flag_word, Kept &kept) {
        this->push(0xc2a58u, flag_word);
        this->push(0xc2a59u, kept.index);
        this->call(0xc2a5au, 0xc2a5fu, logic::light_spawn_target, spawn_child);
        kept = {this->gp[ebx], this->gp[ebp], this->gp[esi], this->gp[edi]};
    }

    bool advance_and_more(std::uint32_t cur_count, Kept &kept) {
        auto &gp = this->gp;
        gp[esi] = this->flags.increment(kept.index, 4, false);
        gp[edi] = this->flags.plus(kept.byte_offset, logic::light_placement_stride, 4);
        this->flags.minus(gp[esi], cur_count, 4);
        kept.index = gp[esi];
        kept.byte_offset = gp[edi];
        return this->flags.sf != this->flags.of;
    }

    void close_processed() {
        this->gp[edi] = this->pop(0xc2a6fu);
        this->gp[ebp] = this->pop(0xc2a70u);
        close_empty();
    }

    void close_empty() {
        auto &gp = this->gp;
        gp[esi] = this->pop(0xc2a71u);
        gp[ebx] = this->pop(0xc2a72u);
        gp[ecx] = this->pop(0xc2a73u);
        this->ret(0xc2a74u, 0u);
        this->publish(0xc2a74u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        using enum Access;
        switch (a) {
        case scenario_ptr_init:
        case scenario_ptr_reload:
            gp[edx] = v;
            break;
        case placement_count_init:
        case palette_tag_datum:
        case placement_count_reload:
            gp[eax] = v;
            break;
        case placement_data_ptr:
        case local_flag_reload:
            gp[ecx] = v;
            break;
        case placement_palette_idx:
            gp[eax] = logic::widen16(v);
            break;
        case palette_data_ptr:
            gp[ebp] = v;
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::scenario_lights_spawn::run(memory, *this, this->gp[eax]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class SpawnChild>
bool bridge(State &s, Reference reference, SpawnChild spawn_child) {
    return run_owner(s, 0xc29f0u, 0xc2a74u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, SpawnChild>(v, c, t, spawn_child); });
}
} // namespace halo2::native_scenario_lights_spawn_detail
