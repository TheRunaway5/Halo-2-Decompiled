#pragma once
// Boundary adapter for looping sound chain mark propagation, 218070
// (native_tu15_looping_sound_mark_chain_systems.hpp).
// ABI: EAX = start_datum -> void (RET 0).
// HALO2_REFERENCE_LOOPING_SOUND_MARK_CHAIN=1 restores the translated body.
// HALO2_VERIFY_LOOPING_SOUND_MARK_CHAIN=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/objects/native_tu15_looping_sound_mark_chain_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>

namespace halo2::native_looping_sound_mark_chain_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_looping_sound_mark_chain;
using Access = logic::looping_sound_mark_chain::Access;
using Outcome = logic::looping_sound_mark_chain::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_LOOPING_SOUND_MARK_CHAIN"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_LOOPING_SOUND_MARK_CHAIN"); return v; }
enum Branch : unsigned {
    single_entry,
    parent_invalid,
    parent_oob,
    parent_zero_salt,
    parent_salt_mismatch,
    parent_not_marked,
    propagated_mark,
    branch_count,
};
static_assert(unsigned(Outcome::propagated_mark) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Looping sound mark chain"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x218079u, // table_ptr_read
    0x21807fu, // initial_table_data_read
    0x218084u, // initial_next_read
    0x21808au, // initial_mark_write
    0x218092u, // loop_table_data_read
    0x21809du, // node_parent_read
    0x2180a8u, // table_count_read
    0x2180b7u, // table_elem_size_read
    0x2180bdu, // parent_salt_read
    0x2180d2u, // parent_mark_read
    0x2180d9u, // node_mark_write
    0x2180ddu, // node_next_read
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::node_next_read) + 1u);

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t start_datum() const { return this->gp[eax]; }
    void note(Outcome o) { this->reached(unsigned(o)); }

    std::uint32_t compute_entry_offset(std::uint32_t datum) {
        std::uint32_t v = this->flags.logic(datum & logic::handle_index_mask, 4);
        v = this->flags.product(v, logic::entry_stride);
        this->gp[eax] = v;
        return v;
    }

    void push_ebp() { this->push(0x218078u, this->gp[ebp]); }

    std::uint32_t add_initial_base(std::uint32_t off, std::uint32_t base) {
        const std::uint32_t ptr = this->flags.plus(off, base, 4);
        this->gp[eax] = ptr;
        this->gp[ecx] = ptr;
        return ptr;
    }

    bool is_invalid_datum(std::uint32_t datum) {
        this->flags.minus(datum, logic::invalid_datum, 4);
        return this->flags.zf;
    }

    void push_esi_edi() {
        this->push(0x218090u, this->gp[esi]);
        this->push(0x218091u, this->gp[edi]);
    }

    std::uint32_t add_node_base(std::uint32_t off, std::uint32_t base) {
        const std::uint32_t ptr = this->flags.plus(off, base, 4);
        this->gp[eax] = ptr;
        return ptr;
    }

    std::uint32_t extract_parent_index(std::uint32_t parent_datum) {
        this->gp[edx] = this->flags.logic(parent_datum & logic::handle_index_mask, 4);
        return this->gp[edx];
    }

    bool is_parent_in_range(std::uint32_t idx, std::uint32_t count) {
        this->flags.minus(idx, count, 4);
        return this->flags.sf != this->flags.of;
    }

    std::uint32_t scale_parent_offset(std::uint32_t elem_size, std::uint32_t idx) {
        const std::uint32_t off = this->flags.product(elem_size, idx);
        this->gp[ecx] = off;
        return off;
    }

    std::uint32_t add_parent_base(std::uint32_t off, std::uint32_t base) {
        const std::uint32_t ptr = this->flags.plus(off, base, 4);
        this->gp[ecx] = ptr;
        return ptr;
    }

    bool is_zero_salt(std::uint16_t salt) {
        this->flags.logic(salt & salt, 2);
        return this->flags.zf;
    }

    bool salt_matches(std::uint16_t salt, std::uint32_t parent_datum) {
        this->gp[edx] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(salt)));
        this->gp[esi] = this->flags.right(parent_datum, 0x10u, 4, true);
        this->flags.minus(this->gp[edx], this->gp[esi], 4);
        return this->flags.zf;
    }

    bool is_marked(std::uint8_t flag_val) {
        this->flags.logic(flag_val & flag_val, 1);
        return !this->flags.zf;
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == table_ptr_read) this->gp[ebp] = value;
        else if (a == initial_next_read || a == node_next_read) this->gp[eax] = value;
        else if (a == loop_table_data_read) this->gp[edi] = value;
        else if (a == node_parent_read) this->gp[esi] = value;
        else if (a == table_count_read || a == table_elem_size_read) this->gp[ecx] = value;
        else if (a == parent_salt_read)
            this->gp[edx] = (this->gp[edx] & 0xffff0000u) | (value & 0xffffu);
        else if (a == parent_mark_read)
            this->gp[edx] = (this->gp[edx] & 0xffffff00u) | (value & 0xffu);
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void finish(bool pop_loop_regs) {
        if (pop_loop_regs) {
            this->gp[edi] = this->pop(0x2180e5u);
            this->gp[esi] = this->pop(0x2180e6u);
        }
        this->gp[ebp] = this->pop(0x2180e7u);
        this->ret(0x2180e8u, 0u);
        this->publish(0x2180e8u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        logic::looping_sound_mark_chain::run(memory, *this);
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x218070u, 0x2180e8u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_looping_sound_mark_chain_detail
