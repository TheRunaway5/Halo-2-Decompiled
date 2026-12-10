#pragma once
// Boundary adapter for unit speech matching lipsync clearer, D3300
// (native_tu15_unit_speech_clear_matching_lipsync_systems.hpp).
// ABI: EAX = unit_handle, [ESP+4] = sound_handle -> RET 4.
// HALO2_REFERENCE_UNIT_SPEECH_CLEAR_MATCHING_LIPSYNC=1 restores the translated body.
// HALO2_VERIFY_UNIT_SPEECH_CLEAR_MATCHING_LIPSYNC=1 records the native run and replays
// the unmodified translated body against it.
#include "campaign/ai/native_tu15_unit_speech_clear_matching_lipsync_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>

namespace halo2::native_unit_speech_clear_matching_lipsync_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_unit_speech_clear_matching_lipsync;
using Access = logic::unit_speech_clear_matching_lipsync::Access;
using Outcome = logic::unit_speech_clear_matching_lipsync::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_UNIT_SPEECH_CLEAR_MATCHING_LIPSYNC"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_UNIT_SPEECH_CLEAR_MATCHING_LIPSYNC"); return v; }
enum Branch : unsigned {
    mismatch_unchanged,
    matched_and_cleared,
    branch_count,
};
static_assert(unsigned(Outcome::matched_and_cleared) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Unit speech clear matching lipsync"}; return v; }

inline constexpr std::uint32_t sites[]{
    0xd3300u, // object_table_read
    0xd3306u, // object_data_read
    0xd3311u, // object_ptr_read
    0xd3315u, // anim_offset_read
    0xd331cu, // lipsync_handle_read
    0xd3324u, // arg_sound_handle_read
    0xd332au, // lipsync_handle_clear
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::lipsync_handle_clear) + 1u);

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t d) const { return this->gp[esp] + d; }

    std::uint32_t compute_object_entry_offset(std::uint32_t mask) {
        std::uint32_t idx = this->flags.logic(this->gp[eax] & mask, 4);
        this->gp[eax] = idx + idx * 2u;
        return this->gp[eax] * 4u;
    }

    std::uint32_t sign_extend_i16(std::uint32_t v) const {
        return std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(v))));
    }

    std::uint32_t compute_lipsync_base(std::uint32_t base) {
        this->gp[eax] = base;
        return base;
    }

    bool handles_match(std::uint32_t current, std::uint32_t target) {
        this->flags.minus(current, target, 4);
        return this->flags.zf;
    }

    void finish() {
        this->ret(0xd3331u, logic::ret_pop_bytes);
        this->publish(0xd3331u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == object_table_read) this->gp[ecx] = value;
        else if (a == object_data_read || a == lipsync_handle_read) this->gp[edx] = value;
        else if (a == object_ptr_read) this->gp[eax] = value;
        else if (a == anim_offset_read) this->gp[ecx] = sign_extend_i16(value);
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::unit_speech_clear_matching_lipsync::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0xd3300u, 0xd3331u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_unit_speech_clear_matching_lipsync_detail
