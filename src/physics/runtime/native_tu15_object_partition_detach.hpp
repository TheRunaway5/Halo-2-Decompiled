#pragma once
// Boundary adapter for object partition detach and cleanup sweep, C3750
// (native_tu15_object_partition_detach_systems.hpp).
// Stack args: [esp+4] owner_handle, [esp+8] unlink_flag (u8), [esp+12] cleanup_flag (u8); RET 12.
// Calls direct child 1D30F0 (RET 8) and required child C4D30 (RET 4).
// HALO2_REFERENCE_OBJECT_PARTITION_DETACH=1 restores the translated body.
// HALO2_VERIFY_OBJECT_PARTITION_DETACH=1 verifies native execution against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_crt_stack_store.hpp"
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

template<class State, class Unlink, class Cleanup, bool Observed=false, bool Literal=true>
struct Adapter : Port<State,Observed,Literal> {
    using Base = Port<State,Observed,Literal>;
    Unlink &unlink_child;
    Cleanup &cleanup_child;

    Adapter(State &state, std::uint32_t *cursor, Trace<State> *trace, Unlink &unlink_in, Cleanup &cleanup_in)
        : Base(state, cursor, trace, {}), unlink_child(unlink_in), cleanup_child(cleanup_in) {}

    void observe(std::uint32_t pc) {
        if constexpr (Observed) this->at(pc);
    }
    void push(std::uint32_t pc, std::uint32_t value) {
        if constexpr (Observed) {
            this->at(pc);
            native_crt_stack::push(this->s, pc, value);
        } else Base::push(pc, value);
    }
    template<class Child>
    void call(std::uint32_t pc, std::uint32_t next, std::uint32_t target, Child &child) {
        push(pc, next);
        this->enter(target, child);
    }
    void iteration_start() { observe(0xc376bu); }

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
        observe(0xc3750u);
        gp[esp] = this->flags.minus(gp[esp], logic::frame_size, 4);
        this->push(0xc3753u, gp[ebx]);
    }

    void save_regs_and_zero_count() {
        auto &gp = this->gp;
        this->push(0xc375au, gp[ebp]);
        this->push(0xc375bu, gp[esi]);
        this->push(0xc375cu, gp[edi]);
        observe(0xc375du);
        gp[edi] = this->flags.logic(0u, 4);
    }

    std::uint32_t advance_index(std::uint32_t prev) {
        observe(0xc3774u);
        this->gp[eax] = this->flags.increment(prev, 4, false);
        return this->gp[eax];
    }

    bool index_nonnegative(std::uint32_t) {
        observe(0xc3775u);
        if (this->flags.sf) {
            this->reached(Branch::index_negative);
            return false;
        }
        this->reached(Branch::index_nonnegative);
        return true;
    }

    bool index_below_limit(std::uint32_t idx, std::uint32_t limit) {
        observe(0xc377au);
        this->flags.minus(idx, limit, 4);
        observe(0xc377cu);
        if (this->flags.sf == this->flags.of) {
            this->reached(Branch::past_limit);
            return false;
        }
        this->reached(Branch::within_limit);
        return true;
    }

    std::uint32_t prepare_bit_mask(std::uint32_t idx) {
        auto &gp = this->gp;
        observe(0xc3781u);
        gp[ecx] = idx;
        observe(0xc3783u);
        gp[ecx] = this->flags.logic(gp[ecx] & 0x1fu, 4);
        observe(0xc3786u);
        gp[ebp] = 1u;
        observe(0xc378bu);
        gp[ebp] = this->flags.shift(gp[ebp], gp[ecx] & 0xffu, 4);
        return gp[ebp];
    }

    std::uint32_t prepare_word_index(std::uint32_t idx) {
        auto &gp = this->gp;
        observe(0xc378du);
        gp[ecx] = idx;
        observe(0xc378fu);
        gp[ecx] = this->flags.right(gp[ecx], 5u, 4, true);
        return gp[ecx];
    }

    bool bit_is_set(std::uint32_t word, std::uint32_t mask) {
        this->flags.logic(word & mask, 4);
        observe(0xc3795u);
        if (!this->flags.zf) {
            this->reached(Branch::bit_set);
            return true;
        }
        return false;
    }

    std::uint32_t increment_scan_index(std::uint32_t idx) {
        observe(0xc3797u);
        this->gp[eax] = this->flags.increment(idx, 4, false);
        return this->gp[eax];
    }

    bool scan_continues(std::uint32_t idx, std::uint32_t limit) {
        observe(0xc3798u);
        this->flags.minus(idx, limit, 4);
        observe(0xc379au);
        if (this->flags.sf != this->flags.of) {
            this->reached(Branch::bit_clear_continue);
            return true;
        }
        this->reached(Branch::bits_exhausted);
        return false;
    }

    bool found_index_is_invalid(std::uint32_t idx) {
        observe(0xc37a8u);
        this->flags.minus(idx, logic::invalid_index, 4);
        observe(0xc37abu);
        if (this->flags.zf) {
            this->reached(Branch::found_invalid);
            return true;
        }
        this->reached(Branch::found_valid);
        return false;
    }

    std::uint32_t scale_datum_offset(std::uint32_t stride, std::uint32_t idx) {
        observe(0xc37b3u);
        this->gp[ecx] = this->flags.product(stride, idx);
        return this->gp[ecx];
    }

    std::uint32_t compute_entry_ptr(std::uint32_t offset, std::uint32_t data) {
        observe(0xc37bau);
        this->gp[ecx] = this->flags.plus(offset, data, 4);
        return this->gp[ecx];
    }

    std::uint32_t compose_datum_handle(std::uint32_t, std::uint32_t idx) {
        auto &gp = this->gp;
        observe(0xc37bfu);
        gp[ebp] = this->flags.shift(gp[ebp], 0x10u, 4);
        observe(0xc37c2u);
        gp[ebp] = this->flags.logic(gp[ebp] | idx, 4);
        return gp[ebp];
    }

    bool owner_matches(std::uint32_t owner, std::uint32_t target) {
        this->flags.minus(owner, target, 4);
        observe(0xc37cbu);
        if (!this->flags.zf) {
            this->reached(Branch::owner_mismatch);
            return false;
        }
        this->reached(Branch::owner_match);
        return true;
    }

    bool should_unlink(std::uint32_t flag_byte) {
        observe(0xc37d1u);
        this->flags.logic(flag_byte & 0xffu, 1);
        observe(0xc37d3u);
        if (this->flags.zf) {
            this->reached(Branch::unlink_disabled);
            return false;
        }
        this->reached(Branch::unlink_enabled);
        return true;
    }

    std::uint32_t compute_fixed_offset(std::uint32_t handle) {
        auto &gp = this->gp;
        observe(0xc37d8u);
        gp[esi] = handle;
        observe(0xc37dau);
        gp[esi] = this->flags.logic(gp[esi] & 0xffffu, 4);
        observe(0xc37e0u);
        gp[esi] = this->flags.product(gp[esi], logic::fixed_record_stride);
        return gp[esi];
    }

    std::uint32_t compute_fixed_entry(std::uint32_t offset, std::uint32_t data_base) {
        observe(0xc37eau);
        this->gp[esi] = this->flags.plus(offset, data_base, 4);
        return this->gp[esi];
    }

    bool is_linked(std::uint32_t flags_byte) {
        observe(0xc37ecu);
        this->flags.logic((flags_byte & 0xffu) & logic::flag_linked_mask, 1);
        observe(0xc37eeu);
        if (this->flags.zf) {
            this->reached(Branch::not_linked);
            return false;
        }
        this->reached(Branch::linked_unlink);
        return true;
    }

    void call_unlink(std::uint32_t ref_ptr, std::uint32_t handle) {
        auto &gp = this->gp;
        observe(0xc37f0u);
        gp[eax] = ref_ptr;
        this->push(0xc37f3u, gp[eax]);
        this->push(0xc37f4u, handle);
        observe(0xc37f5u);
        gp[edi] = logic::cluster_partition_ptr;
        this->call(0xc37fau, 0xc37ffu, 0x1d30f0u, unlink_child);
    }

    std::uint32_t clear_partition_flag(std::uint32_t cur) {
        const auto value=(cur & 0xffu) & logic::flag_clear_mask;
        if constexpr (Observed) return value;
        else return this->flags.logic(value, 1);
    }

    bool should_cleanup(std::uint32_t flag_byte) {
        observe(0xc380bu);
        this->flags.logic(flag_byte & 0xffu, 1);
        observe(0xc380du);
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
        observe(0xc3815u);
        this->gp[edi] = this->flags.increment(this->gp[edi], 4, false);
        observe(0xc3816u);
    }

    void finish() {
        auto &gp = this->gp;
        observe(0xc379cu);
        gp[eax] = gp[edi];
        gp[edi] = this->pop(0xc379eu);
        gp[esi] = this->pop(0xc379fu);
        gp[ebp] = this->pop(0xc37a0u);
        gp[ebx] = this->pop(0xc37a1u);
        observe(0xc37a2u);
        gp[esp] = this->flags.plus(gp[esp], logic::frame_size, 4);
        this->ret(0xc37a5u, 12u);
        if constexpr (!Observed) this->publish(0xc37a5u);
    }

    struct ObservedMemory : Memory<Adapter> {
        void store8(Access,std::uint32_t address,std::uint32_t value) {
            // C37FF retires its flags together with the storage byte.
            auto &frame=this->b;
            const auto commit=[&] {frame.flags.logic(value,1u);};
            if (frame.s.observe) {
                const SourcePhysicsContactRecordObserver completed=[&](const auto &record) {
                    commit();
                    frame.s.observe(record);
                };
                physics_step_detail::w(frame.s.memory,completed,0xc37ffu,address,1u,value);
            } else {
                physics_step_detail::w(frame.s.memory,frame.s.observe,0xc37ffu,address,1u,value);
                commit();
            }
        }
    };
    void run() {
        std::conditional_t<Observed,ObservedMemory,Memory<Adapter>> memory{*this};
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

template<bool Literal,class State,class Unlink,class Cleanup>
void run_observed(State &state,Unlink unlink,Cleanup cleanup) {
    Adapter<State,Unlink,Cleanup,true,Literal> frame(state,nullptr,nullptr,unlink,cleanup);
    frame.run();
}

} // namespace halo2::native_object_partition_detach_detail
