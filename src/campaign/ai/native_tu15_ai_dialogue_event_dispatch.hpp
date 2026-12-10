#pragma once
// Boundary adapter for AI dialogue event dispatcher, 213D30
// (native_tu15_ai_dialogue_event_dispatch_systems.hpp).
// Stack args: 6 dwords [esp+4..24]; returns AL (bool); RET 24.
// Shared across source_ai_frame and physics_live_support.
// Direct children: 214EA0 (RET 36), 217370 (RET 0), 215390 (RET 28).
// HALO2_REFERENCE_AI_DIALOGUE_EVENT_DISPATCH=1 restores the translated body.
// HALO2_VERIFY_AI_DIALOGUE_EVENT_DISPATCH=1 verifies native execution against it.
#include "campaign/ai/native_tu15_ai_dialogue_event_dispatch_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <iterator>

namespace halo2::native_ai_dialogue_event_dispatch_detail {

using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_ai_dialogue_event_dispatch;
using Access = logic::Access;

inline bool reference_mode() {
    static const bool value = flag("HALO2_REFERENCE_AI_DIALOGUE_EVENT_DISPATCH");
    return value;
}
inline bool verify_mode() {
    static const bool value = flag("HALO2_VERIFY_AI_DIALOGUE_EVENT_DISPATCH");
    return value;
}

enum Branch : unsigned {
    dialogue_disabled,
    dialogue_muted,
    sdg_null,
    block_count_empty,
    tag_datum_invalid,
    tag_data_null,
    no_candidate_chosen,
    dispatch_returned_false,
    dispatch_returned_true,
    branch_count,
};

inline std::atomic<std::uint64_t> &coverage() {
    static std::atomic<std::uint64_t> value{0};
    return value;
}
inline VerifySummary &summary() {
    static VerifySummary value{"AI dialogue event dispatch"};
    return value;
}

inline constexpr std::uint32_t sites[]{
    0x213d36u, 0x213d3bu, 0x213d42u, 0x213d4cu, 0x213d56u, 0x213d5du, 0x213d67u, 0x213d73u,
    0x213d79u, 0x213d85u, 0x213d94u, 0x213da0u, 0x213da8u, 0x213db6u, 0x213dc4u, 0x213dccu,
    0x213de0u, 0x213df3u, 0x213df9u, 0x213e01u, 0x213e22u, 0x213e2bu,
};
static_assert(std::size(sites) == unsigned(Access::count));

inline std::uint32_t sextend16(std::uint32_t raw) {
    return std::uint32_t(std::int32_t(std::int16_t(raw & 0xffffu)));
}

template<class State, class GatherChild, class SelectChild, class DispatchChild>
struct Adapter : Port<State> {
    GatherChild &gather_child;
    SelectChild &select_child;
    DispatchChild &dispatch_child;

    Adapter(State &state, std::uint32_t *cursor, Trace<State> *trace,
            GatherChild &g_in, SelectChild &s_in, DispatchChild &d_in)
        : Port<State>(state, cursor, trace, {}),
          gather_child(g_in), select_child(s_in), dispatch_child(d_in) {}

    std::uint32_t instruction(Access access, std::uint32_t) const { return sites[unsigned(access)]; }

    void loaded(Access access, std::uint32_t, std::uint32_t value) {
        auto &gp = this->gp;
        using enum Access;
        switch (access) {
        case ai_globals_load:
        case scen_dialogue_ptr_load:
        case dialogue_blocks_ptr_load:
        case dialogue_tag_datum_load:
        case arg3_load:
            gp[eax] = value;
            break;
        case dialogue_enabled_load:
            gp[edx] = (gp[edx] & 0xffffff00u) | (value & 0xffu);
            break;
        case tag_instances_load:
        case arg4_load:
        case arg1_load:
        case arg5_load:
            gp[edx] = value;
            break;
        case tag_data_ptr_load:
            gp[ebp] = value;
            break;
        case arg0_load:
            gp[ebx] = value;
            break;
        case arg2_load:
        case game_time_ptr_load:
        case game_time_tick_load:
            gp[ecx] = value;
            break;
        case local_count_after_gather_load:
            gp[esi] = value;
            break;
        case local_result_return_load:
            gp[eax] = (gp[eax] & 0xffffff00u) | (value & 0xffu);
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t local(std::uint32_t offset) const { return this->gp[esp] + offset; }

    void open_frame() {
        this->gp[esp] = this->flags.minus(this->gp[esp], logic::frame_size, 4);
    }

    void zero_ecx_and_cmp_enabled(std::uint32_t enabled) {
        this->gp[ecx] = this->flags.logic(0u, 4);
        this->flags.minus(enabled & 0xffu, 0u, 1);
    }

    bool dialogue_is_enabled() {
        if (this->flags.zf) {
            this->reached(Branch::dialogue_disabled);
            return false;
        }
        return true;
    }

    bool dialogue_not_muted(std::uint32_t mute) {
        this->flags.minus(mute & 0xffffu, this->gp[ecx] & 0xffffu, 2);
        if (!this->flags.zf && (this->flags.sf == this->flags.of)) {
            this->reached(Branch::dialogue_muted);
            return false;
        }
        return true;
    }

    void compare_sdg_zero(std::uint32_t sdg) {
        this->flags.minus(sdg, this->gp[ecx], 4);
    }

    bool sdg_nonnull() {
        if (this->flags.zf) {
            this->reached(Branch::sdg_null);
            return false;
        }
        return true;
    }

    bool block_count_positive(std::uint32_t cnt) {
        this->flags.minus(cnt, this->gp[ecx], 4);
        if (this->flags.zf || (this->flags.sf != this->flags.of)) {
            this->reached(Branch::block_count_empty);
            return false;
        }
        return true;
    }

    bool tag_datum_valid(std::uint32_t datum) {
        this->flags.minus(datum, logic::invalid_handle, 4);
        if (this->flags.zf) {
            this->reached(Branch::tag_datum_invalid);
            return false;
        }
        return true;
    }

    std::uint32_t scale_tag_datum_and_save_ebp(std::uint32_t datum) {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(datum & 0xffffu, 4);
        gp[eax] = this->flags.shift(gp[eax], 4u, 4);
        this->push(0x213d93u, gp[ebp]);
        return gp[eax];
    }

    bool tag_data_nonnull(std::uint32_t tag_data) {
        this->flags.minus(tag_data, this->gp[ecx], 4);
        if (this->flags.zf) {
            this->reached(Branch::tag_data_null);
            return false;
        }
        return true;
    }

    void save_ebx() {
        this->push(0x213da7u, this->gp[ebx]);
    }

    void save_esi_edi_and_push_count_ptr() {
        auto &gp = this->gp;
        this->push(0x213dafu, gp[esi]);
        this->push(0x213db0u, gp[edi]);
        gp[eax] = gp[esp] + 0x14u;
        this->push(0x213db5u, gp[eax]);
    }

    void push_cap_and_entries_ptr() {
        auto &gp = this->gp;
        this->push(0x213dbdu, logic::max_candidates);
        gp[ecx] = gp[esp] + 0x20u;
        this->push(0x213dc3u, gp[ecx]);
    }

    void push_arg4(std::uint32_t arg4) {
        this->push(0x213dcbu, arg4);
    }

    void call_gather_candidates(std::uint32_t arg0, std::uint32_t arg1, std::uint32_t arg2,
                                std::uint32_t arg3, std::uint32_t tag_data) {
        this->push(0x213dd3u, arg3);
        this->push(0x213dd4u, logic::invalid_handle);
        this->push(0x213dd6u, arg2);
        this->push(0x213dd7u, arg1);
        this->push(0x213dd8u, tag_data);
        this->gp[eax] = arg0;
        this->call(0x213ddbu, 0x213de0u, 0x214ea0u, gather_child);
    }

    std::uint32_t call_select_candidate() {
        this->gp[edi] = this->gp[esp] + 0x18u;
        this->call(0x213de8u, 0x213dedu, 0x217370u, select_child);
        return this->gp[eax];
    }

    bool candidate_chosen(std::uint32_t chosen) {
        this->flags.minus(chosen & 0xffffu, logic::invalid_index16, 2);
        if (this->flags.zf) {
            this->reached(Branch::no_candidate_chosen);
            return false;
        }
        return true;
    }

    void push_count_ptr_for_dispatch() {
        this->gp[edx] = this->gp[esp] + 0x14u;
        this->push(0x213e00u, this->gp[edx]);
    }

    bool call_dispatch_vocalization(std::uint32_t chosen, std::uint32_t arg5, std::uint32_t arg0,
                                    std::uint32_t tick, std::uint32_t tag_data) {
        auto &gp = this->gp;
        this->push(0x213e08u, logic::invalid_handle);
        gp[eax] = sextend16(chosen);
        this->push(0x213e0du, arg5);
        gp[eax] = gp[eax] + gp[eax] * 4u;
        gp[edx] = 0x24u + gp[esp] + gp[eax] * 4u;
        this->push(0x213e15u, gp[edx]);
        this->push(0x213e16u, arg0);
        this->push(0x213e17u, tick);
        this->push(0x213e18u, tag_data);
        this->call(0x213e19u, 0x213e1eu, 0x215390u, dispatch_child);
        this->flags.logic(gp[eax] & 0xffu, 1);
        if (this->flags.zf) {
            this->reached(Branch::dispatch_returned_false);
            return false;
        }
        this->reached(Branch::dispatch_returned_true);
        return true;
    }

    void restore_edi_esi_ebx() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0x213e27u);
        gp[esi] = this->pop(0x213e28u);
        gp[ebx] = this->pop(0x213e29u);
    }

    void restore_ebp() {
        this->gp[ebp] = this->pop(0x213e2au);
    }

    void finish(std::uint32_t) {
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::frame_size, 4);
        this->ret(0x213e35u, 24u);
        this->publish(0x213e35u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        logic::dispatch_dialogue_event(memory, *this);
    }
};

template<class State, class Reference, class GatherChild, class SelectChild, class DispatchChild>
bool bridge(State &s, Reference reference, GatherChild gather_child,
            SelectChild select_child, DispatchChild dispatch_child) {
    return run_owner(s, 0x213d30u, 0x213e35u, reference_mode(), verify_mode(), coverage(), summary(),
        reference, [&](State &v, std::uint32_t *cursor, Trace<State> *trace) {
            return Adapter<State, GatherChild, SelectChild, DispatchChild>{
                v, cursor, trace, gather_child, select_child, dispatch_child};
        });
}

} // namespace halo2::native_ai_dialogue_event_dispatch_detail
