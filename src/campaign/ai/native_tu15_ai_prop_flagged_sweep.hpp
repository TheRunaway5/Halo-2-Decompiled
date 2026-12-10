#pragma once
// Boundary adapter for AI prop flagged sweep, 20A0B0
// (native_tu15_ai_prop_sweeps_systems.hpp).
// RET 0. Calls direct child 20B620 (RET 4).
// HALO2_REFERENCE_AI_PROP_FLAGGED_SWEEP=1 restores the translated body.
// HALO2_VERIFY_AI_PROP_FLAGGED_SWEEP=1 verifies native execution against it.
#include "campaign/ai/native_tu15_ai_prop_sweeps_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <iterator>

namespace halo2::native_ai_prop_flagged_sweep_detail {

using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_ai_prop_sweeps;
using Access = logic::Access;

inline bool reference_mode() {
    static const bool value = flag("HALO2_REFERENCE_AI_PROP_FLAGGED_SWEEP");
    return value;
}
inline bool verify_mode() {
    static const bool value = flag("HALO2_VERIFY_AI_PROP_FLAGGED_SWEEP");
    return value;
}

enum Branch : unsigned {
    ai_inactive_init,
    ai_active_init,
    ai_inactive_loop,
    ai_active_loop,
    index_negative,
    index_nonnegative,
    past_limit,
    within_limit,
    bit_set,
    bit_clear_continue,
    bits_exhausted,
    found_invalid,
    found_valid,
    record_null_exit,
    record_valid,
    flag_clear_skip,
    flag_set_call,
    branch_count,
};

inline std::atomic<std::uint64_t> &coverage() {
    static std::atomic<std::uint64_t> value{0};
    return value;
}
inline VerifySummary &summary() {
    static VerifySummary value{"AI prop flagged sweep"};
    return value;
}

inline constexpr std::uint32_t sites[]{
    0x20a0b0u, 0x20a0b5u, 0x20a0c3u, 0x20a0ceu, 0x20a0d2u,
    0x20a0e0u, 0x20a0e6u, 0x20a0f6u, 0x20a0fdu, 0x20a111u,
    0x20a11bu, 0x20a13eu, 0x20a141u, 0x20a149u, 0x20a12bu,
};
static_assert(std::size(sites) == unsigned(Access::count));

inline void set_low_byte(std::uint32_t &reg, std::uint32_t value) {
    reg = (reg & 0xffffff00u) | (value & 0xffu);
}
inline std::uint32_t sextend16(std::uint32_t raw) {
    return std::uint32_t(std::int32_t(std::int16_t(raw & 0xffffu)));
}

template<class State, class Child>
struct Adapter : Port<State> {
    Child &update_child;

    Adapter(State &state, std::uint32_t *cursor, Trace<State> *trace, Child &child_in)
        : Port<State>(state, cursor, trace, {}), update_child(child_in) {}

    std::uint32_t instruction(Access access, std::uint32_t) const { return sites[unsigned(access)]; }

    void loaded(Access access, std::uint32_t, std::uint32_t value) {
        auto &gp = this->gp;
        using enum Access;
        switch (access) {
        case globals_init_ptr:
            gp[eax] = value;
            break;
        case globals_init_active:
            set_low_byte(gp[ecx], value);
            break;
        case array_ptr_global:
        case uninit_array_local:
            gp[ebx] = value;
            break;
        case uninit_index_local:
        case active_bits_ptr:
        case array_max_count:
            gp[esi] = value;
            break;
        case globals_loop_ptr:
        case data_ptr:
            gp[ecx] = value;
            break;
        case globals_loop_active:
            set_low_byte(gp[eax], value);
            break;
        case array_count:
            gp[edi] = value;
            break;
        case datum_size:
            gp[edx] = value;
            break;
        case entry_salt:
            gp[ecx] = sextend16(value);
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t local(std::uint32_t offset) const { return this->gp[esp] + offset; }

    void open_frame_and_test(std::uint32_t active_byte) {
        auto &gp = this->gp;
        gp[esp] = this->flags.minus(gp[esp], logic::frame_size, 4);
        this->flags.logic(active_byte & 0xffu, 1);
        this->push(0x20a0bdu, gp[ebx]);
        this->push(0x20a0beu, gp[ebp]);
        this->push(0x20a0bfu, gp[esi]);
        this->push(0x20a0c0u, gp[edi]);
    }

    bool is_active_init() {
        if (this->flags.zf) {
            this->reached(Branch::ai_inactive_init);
            return false;
        }
        this->reached(Branch::ai_active_init);
        return true;
    }

    std::uint32_t init_index_neg_one() {
        this->gp[esi] = this->flags.logic(this->gp[esi] | 0xffffffffu, 4);
        return this->gp[esi];
    }

    void clear_record_and_test_active(std::uint32_t active_byte) {
        this->gp[edx] = this->flags.logic(0u, 4);
        this->flags.logic(active_byte & 0xffu, 1);
    }

    bool is_active_loop() {
        if (this->flags.zf) {
            this->reached(Branch::ai_inactive_loop);
            return false;
        }
        this->reached(Branch::ai_active_loop);
        return true;
    }

    std::uint32_t advance_index(std::uint32_t prev) {
        this->gp[eax] = prev + 1u;
        return this->gp[eax];
    }

    bool index_nonnegative(std::uint32_t idx) {
        this->flags.logic(idx, 4);
        if (this->flags.sf != this->flags.of) {
            this->reached(Branch::index_negative);
            return false;
        }
        this->reached(Branch::index_nonnegative);
        return true;
    }

    bool index_below_limit(std::uint32_t idx, std::uint32_t limit) {
        this->flags.minus(idx, limit, 4);
        if (this->flags.sf == this->flags.of) {
            this->reached(Branch::past_limit);
            return false;
        }
        this->reached(Branch::within_limit);
        return true;
    }

    std::uint32_t prepare_bit_mask(std::uint32_t idx) {
        auto &gp = this->gp;
        gp[ecx] = idx;
        gp[ecx] = this->flags.logic(gp[ecx] & 0x1fu, 4);
        gp[ebp] = 1u;
        gp[ebp] = this->flags.shift(gp[ebp], gp[ecx] & 0xffu, 4);
        return gp[ebp];
    }

    std::uint32_t prepare_word_index(std::uint32_t idx) {
        auto &gp = this->gp;
        gp[ecx] = idx;
        gp[ecx] = this->flags.right(gp[ecx], 5u, 4, true);
        return gp[ecx];
    }

    bool bit_is_set(std::uint32_t word, std::uint32_t mask) {
        this->flags.logic(word & mask, 4);
        if (!this->flags.zf) {
            this->reached(Branch::bit_set);
            return true;
        }
        return false;
    }

    std::uint32_t increment_scan_index(std::uint32_t idx) {
        this->gp[eax] = this->flags.increment(idx, 4, false);
        return this->gp[eax];
    }

    bool scan_continues(std::uint32_t idx, std::uint32_t limit) {
        this->flags.minus(idx, limit, 4);
        if (this->flags.sf != this->flags.of) {
            this->reached(Branch::bit_clear_continue);
            return true;
        }
        this->reached(Branch::bits_exhausted);
        return false;
    }

    bool found_index_is_invalid(std::uint32_t idx) {
        this->flags.minus(idx, logic::invalid_index, 4);
        if (this->flags.zf) {
            this->reached(Branch::found_invalid);
            return true;
        }
        this->reached(Branch::found_valid);
        return false;
    }

    std::uint32_t compute_entry_ptr(std::uint32_t stride, std::uint32_t idx, std::uint32_t data) {
        auto &gp = this->gp;
        gp[edx] = this->flags.product(stride, idx);
        gp[edx] = this->flags.plus(gp[edx], data, 4);
        return gp[edx];
    }

    std::uint32_t compose_handle(std::uint32_t, std::uint32_t idx, std::uint32_t) {
        auto &gp = this->gp;
        gp[ecx] = this->flags.shift(gp[ecx], 0x10u, 4);
        gp[esi] = idx;
        gp[ecx] = this->flags.logic(gp[ecx] | idx, 4);
        return gp[ecx];
    }

    std::uint32_t mark_exhausted_handle() {
        this->gp[ecx] = this->flags.logic(this->gp[ecx] | 0xffffffffu, 4);
        return this->gp[ecx];
    }

    std::uint32_t mask_handle_low16(std::uint32_t handle) {
        this->gp[ecx] = this->flags.logic(handle & 0xffffu, 4);
        return this->gp[ecx];
    }

    bool record_is_nonnull(std::uint32_t record) {
        this->flags.logic(record, 4);
        if (this->flags.zf) {
            this->reached(Branch::record_null_exit);
            return false;
        }
        this->reached(Branch::record_valid);
        return true;
    }

    bool entry_passes_filter(std::uint32_t flags3) {
        this->flags.logic((flags3 & 0xffu) & logic::prop_flagged_bit, 1);
        if (this->flags.zf) {
            this->reached(Branch::flag_clear_skip);
            return false;
        }
        this->reached(Branch::flag_set_call);
        return true;
    }

    void call_update(std::uint32_t handle) {
        this->push(0x20a131u, handle);
        this->call(0x20a132u, 0x20a137u, 0x20b620u, update_child);
    }

    void finish() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0x20a155u);
        gp[esi] = this->pop(0x20a156u);
        gp[ebp] = this->pop(0x20a157u);
        gp[ebx] = this->pop(0x20a158u);
        gp[esp] = this->flags.plus(gp[esp], logic::frame_size, 4);
        this->ret(0x20a15cu, 0u);
        this->publish(0x20a15cu);
    }

    void run() {
        Memory<Adapter> memory{*this};
        logic::sweep_active_entries<true, logic::ai_props_array_ptr>(memory, *this);
    }
};

template<class State, class Reference, class Child>
bool bridge(State &s, Reference reference, Child update_child) {
    return run_owner(s, 0x20a0b0u, 0x20a15cu, reference_mode(), verify_mode(), coverage(), summary(),
        reference, [&](State &v, std::uint32_t *cursor, Trace<State> *trace) {
            return Adapter<State, Child>{v, cursor, trace, update_child};
        });
}

} // namespace halo2::native_ai_prop_flagged_sweep_detail
