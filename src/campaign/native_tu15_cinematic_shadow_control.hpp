#pragma once
// Boundary adapter for cinematic shadow control table update, 30E10
// (native_tu15_cinematic_shadow_control_systems.hpp).
// ABI: ESI = object_handle, EDI = style, BL = enable, [ESP+4] = intensity; RET 4.
// HALO2_REFERENCE_CINEMATIC_SHADOW_CONTROL=1 restores the translated body.
// HALO2_VERIFY_CINEMATIC_SHADOW_CONTROL=1 records the native run and replays
// the unmodified translated body against it.
#include "campaign/native_tu15_cinematic_shadow_control_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <cstring>
#include <utility>

namespace halo2::native_cinematic_shadow_control_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_cinematic_shadow_control;
using Access = logic::cinematic_shadow_control::Access;
using Outcome = logic::cinematic_shadow_control::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CINEMATIC_SHADOW_CONTROL"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CINEMATIC_SHADOW_CONTROL"); return v; }
enum Branch : unsigned {
    invalid_object,
    not_found_disable,
    not_found_table_full,
    not_found_added,
    found_updated,
    found_removed_last,
    found_removed_swapped,
    branch_count
};
static_assert(unsigned(Outcome::found_removed_swapped) == Branch::found_removed_swapped);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Cinematic shadow control"}; return v; }

inline __m128 lane0(std::uint32_t bits) {
    float value{};
    std::memcpy(&value, &bits, sizeof(value));
    return _mm_set_ss(value);
}

inline constexpr std::uint32_t sites[]{
    0x30e15u, 0x30e25u,
    0x30e3au, 0x30e4bu, 0x30e50u, 0x30e52u, 0x30e55u,
    0x30e61u, 0x30e71u, 0x30e74u,
    0x30e7fu, 0x30e9au, 0x30e9cu, 0x30e9eu, 0x30ea1u, 0x30ea4u, 0x30ea7u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::swap_intensity_store) + 1u);

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) { return sites[unsigned(a)]; }

    bool check_handle(std::uint32_t handle) {
        this->flags.minus(handle, logic::invalid_handle, 4);
        return !this->flags.zf;
    }

    bool begin_scan(std::uint32_t count) {
        auto &gp = this->gp;
        gp[ecx] = this->flags.logic(0u, 4);
        this->flags.logic(count & count, 4);
        if (this->flags.zf || (this->flags.sf != this->flags.of)) {
            return false;
        }
        gp[edx] = logic::table_base_addr;
        return true;
    }

    std::uint32_t advance_scan(std::uint32_t count) {
        auto &gp = this->gp;
        gp[ecx] = this->flags.increment(gp[ecx], 4, false);
        gp[edx] = this->flags.plus(gp[edx], sizeof(logic::ShadowControlEntryLayout), 4);
        this->flags.minus(gp[ecx], count, 4);
        return gp[edx];
    }

    bool test_enable(std::uint8_t enable) {
        this->flags.logic(enable & enable, 1);
        return !this->flags.zf;
    }

    bool check_capacity(std::uint32_t count) {
        this->flags.minus(count, logic::table_capacity, 4);
        return this->flags.cf != 0;
    }

    std::uint32_t arg_intensity_addr() const { return this->gp[esp] + 4u; }

    std::uint32_t prepare_append(std::uint32_t count) {
        auto &gp = this->gp;
        gp[ecx] = count + count * 2u;
        gp[ecx] = logic::table_base_addr + gp[ecx] * 4u;
        gp[eax] = this->flags.increment(count, 4, false);
        return gp[ecx];
    }

    std::uint32_t prepare_update(std::uint32_t idx) {
        auto &gp = this->gp;
        gp[eax] = idx + idx * 2u;
        gp[eax] = logic::table_base_addr + gp[eax] * 4u;
        return gp[eax];
    }

    std::uint32_t prepare_remove(std::uint32_t count, std::uint32_t idx) {
        auto &gp = this->gp;
        gp[eax] = this->flags.increment(count, 4, true);
        this->flags.minus(idx, gp[eax], 4);
        return gp[eax];
    }

    bool needs_swap_tail() const { return this->flags.sf != this->flags.of; }

    std::pair<std::uint32_t, std::uint32_t> prepare_swap(std::uint32_t new_count, std::uint32_t idx) {
        auto &gp = this->gp;
        gp[eax] = new_count + new_count * 2u;
        gp[edx] = logic::table_base_addr + gp[eax] * 4u;
        gp[eax] = idx + idx * 2u;
        gp[ecx] = logic::table_base_addr + gp[eax] * 4u;
        return {gp[edx], gp[ecx]};
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        using enum Access;
        switch (a) {
        case count_load:
        case swap_handle_load:
        case swap_style_load:
            gp[eax] = v;
            break;
        case scan_handle:
            this->flags.minus(v, gp[esi], 4);
            break;
        case add_intensity_arg:
        case upd_intensity_arg:
            this->s.xmm[0] = lane0(v);
            break;
        case swap_intensity_load:
            gp[edx] = v;
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        auto &gp = this->gp;
        Memory<Adapter> memory{*this};
        const auto outcome = logic::cinematic_shadow_control::update(
            memory, *this, gp[esi], gp[edi], static_cast<std::uint8_t>(gp[ebx] & 0xffu));
        this->reached(unsigned(outcome));
        const std::uint32_t exit = (outcome == Outcome::found_updated) ? 0x30e79u
            : (outcome == Outcome::found_removed_swapped) ? 0x30eaau : 0x30e5au;
        this->ret(exit, 4u);
        this->publish(exit);
    }
};

template<class State, class Reference> bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x30e10u, 0x30e5au, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_cinematic_shadow_control_detail
