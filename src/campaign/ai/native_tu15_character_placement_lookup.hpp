#pragma once
// Boundary adapter for character placement settings block lookup, 1ECC80
// (native_tu15_character_placement_lookup_systems.hpp).
// ABI: ECX = character_datum; returns placement settings ptr or 0 in EAX.
// HALO2_REFERENCE_CHARACTER_PLACEMENT_LOOKUP=1 restores the translated body.
// HALO2_VERIFY_CHARACTER_PLACEMENT_LOOKUP=1 records the native run and replays
// the unmodified translated body against it.
#include "campaign/ai/native_tu15_character_placement_lookup_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_character_placement_lookup_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_character_placement_lookup;
using Access = logic::character_placement_lookup::Access;
using Outcome = logic::character_placement_lookup::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CHARACTER_PLACEMENT_LOOKUP"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CHARACTER_PLACEMENT_LOOKUP"); return v; }
enum Branch : unsigned { invalid_entry, found_direct, found_parent, exhausted_none, branch_count };
static_assert(unsigned(Outcome::exhausted_none) == Branch::exhausted_none);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Character placement lookup"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x1ecc87u, 0x1ecc99u, 0x1ecc9du, 0x1ecca4u, 0x1eccaeu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::settings_ptr) + 1u);

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) { return sites[unsigned(a)]; }

    void zero_eax() { this->gp[eax] = this->flags.logic(0u, 4); }

    bool is_invalid_datum(std::uint32_t d) {
        this->flags.minus(d, logic::invalid_datum, 4);
        return this->flags.zf != 0;
    }

    void push_esi() { this->push(0x1ecc8du, this->gp[esi]); }

    std::uint32_t tag_offset(std::uint32_t datum) {
        auto &gp = this->gp;
        gp[ecx] = this->flags.logic(datum & 0xffffu, 4);
        gp[ecx] = this->flags.shift(gp[ecx], 4u, 4);
        return gp[ecx];
    }

    bool is_positive(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }

    void pop_esi_found() { this->gp[esi] = this->pop(0x1eccb1u); }
    void pop_esi_exhausted() { this->gp[esi] = this->pop(0x1eccacu); }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        using enum Access;
        switch (a) {
        case tag_instances_ptr:
            gp[edx] = v;
            break;
        case character_def_ptr:
        case parent_datum:
            gp[ecx] = v;
            break;
        case settings_count:
            gp[esi] = v;
            break;
        case settings_ptr:
            gp[eax] = v;
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::character_placement_lookup::find(memory, *this, this->gp[ecx]);
        this->reached(unsigned(outcome));
        const std::uint32_t exit = (outcome == Outcome::exhausted_none) ? 0x1eccadu : 0x1eccb2u;
        this->ret(exit, 0u);
        this->publish(exit);
    }
};

template<class State, class Reference> bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x1ecc80u, 0x1eccb2u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_character_placement_lookup_detail
