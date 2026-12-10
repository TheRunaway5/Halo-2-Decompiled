#pragma once
// Boundary adapter for object partition detach and cleanup sweep, C3750
// (native_tu15_object_partition_detach_systems.hpp).
// Stack args: [esp+4] owner_handle, [esp+8] unlink_flag (u8), [esp+12] cleanup_flag (u8); RET 12.
// Calls direct child 1D30F0 (RET 8) and required child C4D30 (RET 4).
// HALO2_REFERENCE_OBJECT_PARTITION_DETACH=1 restores the translated body.
// HALO2_VERIFY_OBJECT_PARTITION_DETACH=1 verifies native execution against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_object_partition_detach_systems.hpp"
#include <iterator>

namespace halo2::native_object_partition_detach_detail {

using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_object_partition_detach;
using Access = logic::Access;

inline bool reference_mode() {
    static const bool value = flag("HALO2_REFERENCE_OBJECT_PARTITION_DETACH");
    return value;
}
inline bool verify_mode() {
    static const bool value = flag("HALO2_VERIFY_OBJECT_PARTITION_DETACH");
    return value;
}

enum Branch : unsigned {
    index_negative,
    index_nonnegative,
    past_limit,
    within_limit,
    bit_set,
    bit_clear_continue,
    bits_exhausted,
    found_invalid,
    found_valid,
    owner_mismatch,
    owner_match,
    unlink_disabled,
    unlink_enabled,
    not_linked,
    linked_unlink,
    cleanup_disabled,
    cleanup_enabled,
    branch_count,
};

inline std::atomic<std::uint64_t> &coverage() {
    static std::atomic<std::uint64_t> value{0};
    return value;
}
inline VerifySummary &summary() {
    static VerifySummary value{"Object partition detach"};
    return value;
}

inline constexpr std::uint32_t sites[]{
    0xc3754u, 0xc375fu, 0xc3767u, 0xc3770u, 0xc3777u,
    0xc377eu, 0xc3792u, 0xc37adu, 0xc37b0u, 0xc37b6u,
    0xc37bcu, 0xc37c4u, 0xc37c8u, 0xc37cdu, 0xc37d5u,
    0xc37e6u, 0xc37ffu, 0xc37ffu, 0xc3803u, 0xc3807u,
};
static_assert(std::size(sites) == unsigned(Access::count));

inline void set_low_byte(std::uint32_t &reg, std::uint32_t value) {
    reg = (reg & 0xffffff00u) | (value & 0xffu);
}
inline std::uint32_t sextend16(std::uint32_t raw) {
    return std::uint32_t(std::int32_t(std::int16_t(raw & 0xffffu)));
}

template<class State, class Unlink, class Cleanup>
struct Adapter : Port<State> {
    Unlink &unlink_child;
    Cleanup &cleanup_child;

    Adapter(State &state, std::uint32_t *cursor, Trace<State> *trace, Unlink &unlink_in, Cleanup &cleanup_in)
        : Port<State>(state, cursor, trace, {}), unlink_child(unlink_in), cleanup_child(cleanup_in) {}

    std::uint32_t instruction(Access access, std::uint32_t) const { return sites[unsigned(access)]; }

    void loaded(Access access, std::uint32_t, std::uint32_t value) {
        auto &gp = this->gp;
        using enum Access;
        switch (access) {
        case array_ptr:
            gp[ebx] = value;
            break;
        case iter_index_load:
            gp[eax] = value;
            break;
        case array_count:
            gp[esi] = value;
            break;
        case active_bits_ptr:
        case target_owner_arg:
            gp[edx] = value;
            break;
        case datum_size:
        case unlink_data_ptr:
            gp[ecx] = value;
            break;
        case data_ptr:
            gp[ebp] = value;
            break;
        case entry_salt:
            gp[ebp] = sextend16(value);
            break;
        case unlink_flag_arg:
        case unlink_flags_check:
        case cleanup_flag_arg:
            set_low_byte(gp[eax], value);
            break;
        case saved_count_reload:
            gp[edi] = value;
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t local(std::uint32_t offset) const { return this->gp[esp] + offset; }
    std::uint32_t matched_count() const { return this->gp[edi]; }

    void open_frame() {
        auto &gp = this->gp;
        gp[esp] = this->flags.minus(gp[esp], logic::frame_size, 4);
        this->push(0xc3753u, gp[ebx]);
    }

    void save_regs_and_zero_count() {
        auto &gp = this->gp;
        this->push(0xc375au, gp[ebp]);
        this->push(0xc375bu, gp[esi]);
        this->push(0xc375cu, gp[edi]);
        gp[edi] = this->flags.logic(0u, 4);
    }

    std::uint32_t advance_index(std::uint32_t prev) {
        this->gp[eax] = this->flags.increment(prev, 4, false);
        return this->gp[eax];
    }

    bool index_nonnegative(std::uint32_t) {
        if (this->flags.sf) {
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

    std::uint32_t scale_datum_offset(std::uint32_t stride, std::uint32_t idx) {
        this->gp[ecx] = this->flags.product(stride, idx);
        return this->gp[ecx];
    }

    std::uint32_t compute_entry_ptr(std::uint32_t offset, std::uint32_t data) {
        this->gp[ecx] = this->flags.plus(offset, data, 4);
        return this->gp[ecx];
    }

    std::uint32_t compose_datum_handle(std::uint32_t, std::uint32_t idx) {
        auto &gp = this->gp;
        gp[ebp] = this->flags.shift(gp[ebp], 0x10u, 4);
        gp[ebp] = this->flags.logic(gp[ebp] | idx, 4);
        return gp[ebp];
    }

    bool owner_matches(std::uint32_t owner, std::uint32_t target) {
        this->flags.minus(owner, target, 4);
        if (!this->flags.zf) {
            this->reached(Branch::owner_mismatch);
            return false;
        }
        this->reached(Branch::owner_match);
        return true;
    }

    bool should_unlink(std::uint32_t flag_byte) {
        this->flags.logic(flag_byte & 0xffu, 1);
        if (this->flags.zf) {
            this->reached(Branch::unlink_disabled);
            return false;
        }
        this->reached(Branch::unlink_enabled);
        return true;
    }

    std::uint32_t compute_fixed_offset(std::uint32_t handle) {
        auto &gp = this->gp;
        gp[esi] = handle;
        gp[esi] = this->flags.logic(gp[esi] & 0xffffu, 4);
        gp[esi] = this->flags.product(gp[esi], logic::fixed_record_stride);
        return gp[esi];
    }

    std::uint32_t compute_fixed_entry(std::uint32_t offset, std::uint32_t data_base) {
        this->gp[esi] = this->flags.plus(offset, data_base, 4);
        return this->gp[esi];
    }

    bool is_linked(std::uint32_t flags_byte) {
        this->flags.logic((flags_byte & 0xffu) & logic::flag_linked_mask, 1);
        if (this->flags.zf) {
            this->reached(Branch::not_linked);
            return false;
        }
        this->reached(Branch::linked_unlink);
        return true;
    }

    void call_unlink(std::uint32_t ref_ptr, std::uint32_t handle) {
        auto &gp = this->gp;
        gp[eax] = ref_ptr;
        this->push(0xc37f3u, gp[eax]);
        this->push(0xc37f4u, handle);
        gp[edi] = logic::cluster_partition_ptr;
        this->call(0xc37fau, 0xc37ffu, 0x1d30f0u, unlink_child);
    }

    std::uint32_t clear_partition_flag(std::uint32_t cur) {
        return this->flags.logic((cur & 0xffu) & logic::flag_clear_mask, 1);
    }

    bool should_cleanup(std::uint32_t flag_byte) {
        this->flags.logic(flag_byte & 0xffu, 1);
        if (this->flags.zf) {
            this->reached(Branch::cleanup_disabled);
            return false;
        }
        this->reached(Branch::cleanup_enabled);
        return true;
    }

    void call_cleanup(std::uint32_t handle) {
        this->push(0xc380fu, handle);
        this->call(0xc3810u, 0xc3815u, 0xc4d30u, cleanup_child);
    }

    void increment_matched_count() {
        this->gp[edi] = this->flags.increment(this->gp[edi], 4, false);
    }

    void finish() {
        auto &gp = this->gp;
        gp[eax] = gp[edi];
        gp[edi] = this->pop(0xc379eu);
        gp[esi] = this->pop(0xc379fu);
        gp[ebp] = this->pop(0xc37a0u);
        gp[ebx] = this->pop(0xc37a1u);
        gp[esp] = this->flags.plus(gp[esp], logic::frame_size, 4);
        this->ret(0xc37a5u, 12u);
        this->publish(0xc37a5u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        logic::detach_matching_objects(memory, *this);
    }
};

template<class State, class Reference, class Unlink, class Cleanup>
bool bridge(State &s, Reference reference, Unlink unlink_child, Cleanup cleanup_child) {
    return run_owner(s, 0xc3750u, 0xc3816u, reference_mode(), verify_mode(), coverage(), summary(),
        reference, [&](State &v, std::uint32_t *cursor, Trace<State> *trace) {
            return Adapter<State, Unlink, Cleanup>{v, cursor, trace, unlink_child, cleanup_child};
        });
}

} // namespace halo2::native_object_partition_detach_detail
