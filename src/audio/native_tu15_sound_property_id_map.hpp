#pragma once
// Boundary adapter for sound property string-id mapper, 1974B0
// (native_tu15_sound_property_id_map_systems.hpp).
// ABI: ECX = string_id -> EAX = property_enum or -1 (RET 0).
// HALO2_REFERENCE_SOUND_PROPERTY_ID_MAP=1 restores the translated body.
// HALO2_VERIFY_SOUND_PROPERTY_ID_MAP=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_property_id_map_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_property_id_map_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_property_id_map;
using Access = logic::sound_property_id_map::Access;
using Outcome = logic::sound_property_id_map::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_PROPERTY_ID_MAP"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_PROPERTY_ID_MAP"); return v; }
enum Branch : unsigned {
    mapped_0d,
    mapped_0e,
    mapped_1b,
    mapped_1c,
    mapped_1d,
    mapped_1e,
    unmapped_low,
    unmapped_high,
    branch_count,
};
static_assert(unsigned(Outcome::unmapped_high) == Branch::unmapped_high);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound property ID map"}; return v; }

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access, std::uint32_t) const { return 0x1974b0u; }

    void init_invalid() {
        this->gp[eax] = this->flags.logic(this->gp[eax] | logic::invalid_property, 4);
    }

    int compare_pivot(std::uint32_t id) {
        this->flags.minus(id, logic::string_id_1c, 4);
        if (!this->flags.zf && (this->flags.sf == this->flags.of)) return 1;
        if (this->flags.zf) return 0;
        return -1;
    }

    bool sub_id_1d(std::uint32_t id) {
        this->gp[ecx] = this->flags.minus(id, logic::string_id_1d, 4);
        return this->flags.zf;
    }

    bool dec_check_1e() {
        this->gp[ecx] = this->flags.increment(this->gp[ecx], 4, true);
        return this->flags.zf;
    }

    bool cmp_id(std::uint32_t id, std::uint32_t expected) {
        this->flags.minus(id, expected, 4);
        return this->flags.zf;
    }

    void finish_value(std::uint32_t value, std::uint32_t ret_pc) {
        this->gp[eax] = value;
        this->ret(ret_pc, 0u);
        this->publish(ret_pc);
    }

    void finish_default() {
        this->ret(0x197503u, 0u);
        this->publish(0x197503u);
    }

    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_property_id_map::run(memory, *this, this->gp[ecx]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x1974b0u, 0x197503u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_sound_property_id_map_detail
