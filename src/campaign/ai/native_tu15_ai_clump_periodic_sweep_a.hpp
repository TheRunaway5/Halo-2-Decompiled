#pragma once
// Boundary adapter for AI clump periodic sweep A, 20A630
// (native_tu15_ai_prop_sweeps_systems.hpp).
// RET 0. Calls direct child 20A6E0 (RET 4).
// HALO2_REFERENCE_AI_CLUMP_PERIODIC_SWEEP_A=1 restores the translated body.
// HALO2_VERIFY_AI_CLUMP_PERIODIC_SWEEP_A=1 verifies native execution against it.
#include "campaign/ai/native_tu15_ai_prop_sweeps_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <iterator>

namespace halo2::native_ai_clump_periodic_sweep_a_detail {

using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_ai_prop_sweeps;
using Access = logic::Access;

inline bool reference_mode() {
    static const bool value = flag("HALO2_REFERENCE_AI_CLUMP_PERIODIC_SWEEP_A");
    return value;
}
inline bool verify_mode() {
    static const bool value = flag("HALO2_VERIFY_AI_CLUMP_PERIODIC_SWEEP_A");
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
    owner_present_skip,
    owner_null_call,
    branch_count,
};

inline std::atomic<std::uint64_t> &coverage() {
    static std::atomic<std::uint64_t> value{0};
    return value;
}
inline VerifySummary &summary() {
    static VerifySummary value{"AI clump periodic sweep A"};
    return value;
}

inline constexpr std::uint32_t sites[]{
    0x20a630u, 0x20a635u, 0x20a643u, 0x20a64eu, 0x20a652u,
    0x20a660u, 0x20a666u, 0x20a676u, 0x20a67du, 0x20a691u,
    0x20a69bu, 0x20a6a8u, 0x20a6abu, 0x20a6b3u, 0x20a6c3u,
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
            gp[edi] = value;
            break;
        case uninit_index_local:
        case array_count:
        case array_max_count:
            gp[esi] = value;
            break;
        case globals_loop_ptr:
        case datum_size:
            gp[ecx] = value;
            break;
        case globals_loop_active:
            set_low_byte(gp[eax], value);
            break;
        case active_bits_ptr:
        case data_ptr:
            gp[edx] = value;
            break;
        case entry_salt:
            gp[edx] = sextend16(value);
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
        this->push(0x20a63du, gp[ebx]);
        this->push(0x20a63eu, gp[ebp]);
        this->push(0x20a63fu, gp[esi]);
        this->push(0x20a640u, gp[edi]);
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
        this->gp[ebx] = this->flags.logic(0u, 4);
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
        gp[ecx] = this->flags.product(stride, idx);
        gp[ecx] = this->flags.plus(gp[ecx], data, 4);
        return gp[ecx];
    }

    std::uint32_t compose_handle(std::uint32_t, std::uint32_t idx, std::uint32_t record) {
        auto &gp = this->gp;
        gp[edx] = this->flags.shift(gp[edx], 0x10u, 4);
        gp[esi] = idx;
        gp[edx] = this->flags.logic(gp[edx] | idx, 4);
        gp[ebx] = record;
        return gp[edx];
    }

    std::uint32_t mark_exhausted_handle() {
        this->gp[edx] = this->flags.logic(this->gp[edx] | 0xffffffffu, 4);
        return this->gp[edx];
    }

    std::uint32_t mask_handle_low16(std::uint32_t h) { return h; }

    bool record_is_nonnull(std::uint32_t record) {
        this->flags.logic(record, 4);
        if (this->flags.zf) {
            this->reached(Branch::record_null_exit);
            return false;
        }
        this->reached(Branch::record_valid);
        return true;
    }

    bool entry_passes_filter(std::uint32_t owner_h) {
        this->flags.minus(owner_h, logic::invalid_index, 4);
        if (!this->flags.zf) {
            this->reached(Branch::owner_present_skip);
            return false;
        }
        this->reached(Branch::owner_null_call);
        return true;
    }

    void call_update(std::uint32_t handle) {
        this->push(0x20a6c9u, handle);
        this->call(0x20a6cau, 0x20a6cfu, 0x20a6e0u, update_child);
    }

    void finish() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0x20a6d1u);
        gp[esi] = this->pop(0x20a6d2u);
        gp[ebp] = this->pop(0x20a6d3u);
        gp[ebx] = this->pop(0x20a6d4u);
        gp[esp] = this->flags.plus(gp[esp], logic::frame_size, 4);
        this->ret(0x20a6d8u, 0u);
        this->publish(0x20a6d8u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        logic::sweep_active_entries<false, logic::ai_clumps_array_ptr>(memory, *this);
    }
};

template<class State, class Reference, class Child>
bool bridge(State &s, Reference reference, Child update_child) {
    return run_owner(s, 0x20a630u, 0x20a6d8u, reference_mode(), verify_mode(), coverage(), summary(),
        reference, [&](State &v, std::uint32_t *cursor, Trace<State> *trace) {
            return Adapter<State, Child>{v, cursor, trace, update_child};
        });
}

} // namespace halo2::native_ai_clump_periodic_sweep_a_detail
