#pragma once
// Boundary adapter for model permutation index lookup, 170080
// (native_tu15_model_find_permutation_index_systems.hpp).
// ABI: EDX = model_tag_datum, ECX = region_index, EDI = perm_string_id -> EAX = index or -1 (RET 0).
// HALO2_REFERENCE_MODEL_FIND_PERMUTATION_INDEX=1 restores the translated body.
// HALO2_VERIFY_MODEL_FIND_PERMUTATION_INDEX=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/objects/native_tu15_model_find_permutation_index_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_model_find_permutation_index_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_model_find_permutation_index;
using Access = logic::model_find_permutation_index::Access;
using Outcome = logic::model_find_permutation_index::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_MODEL_FIND_PERMUTATION_INDEX"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_MODEL_FIND_PERMUTATION_INDEX"); return v; }
enum Branch : unsigned {
    invalid_model_tag,
    invalid_region_index,
    zero_perm_name,
    empty_permutations,
    found_permutation,
    not_found,
    branch_count,
};
static_assert(unsigned(Outcome::not_found) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Model find permutation index"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x170098u, // tag_instances_read
    0x1700a1u, // model_def_ptr_read
    0x1700a5u, // regions_ptr_read
    0x1700adu, // perm_count_read
    0x1700b6u, // perms_ptr_read
    0x1700c0u, // perm_name_read
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::perm_name_read) + 1u);

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t model_datum() const { return this->gp[edx]; }
    std::uint32_t region_index() const { return this->gp[ecx]; }
    std::uint32_t perm_name() const { return this->gp[edi]; }

    void init_not_found() {
        this->gp[eax] = this->flags.logic(this->gp[eax] | logic::invalid_datum, 4);
    }

    bool is_invalid_datum(std::uint32_t d) {
        this->flags.minus(d, logic::invalid_datum, 4);
        return this->flags.zf;
    }

    bool is_invalid_region(std::uint32_t idx) {
        this->flags.minus(idx, logic::invalid_datum, 4);
        return this->flags.zf;
    }

    bool is_zero_name(std::uint32_t name) {
        this->flags.logic(name & name, 4);
        return this->flags.zf;
    }

    std::uint32_t mask_model_datum(std::uint32_t d) {
        this->gp[edx] = this->flags.logic(d & logic::datum_index_mask, 4);
        return this->gp[edx];
    }

    void push_esi() { this->push(0x170097u, this->gp[esi]); }

    std::uint32_t shift_model_slot(std::uint32_t slot) {
        this->gp[edx] = this->flags.shift(slot, logic::tag_entry_shift, 4);
        return this->gp[edx];
    }

    std::uint32_t resolve_region_ptr(std::uint32_t region_idx, std::uint32_t regions_ptr) {
        std::uint32_t off = this->flags.shift(region_idx, logic::region_entry_shift, 4);
        this->gp[ecx] = this->flags.plus(off, regions_ptr, 4);
        return this->gp[ecx];
    }

    bool init_and_check_empty(std::uint32_t count) {
        this->gp[edx] = this->flags.logic(this->gp[edx] ^ this->gp[edx], 4);
        this->flags.logic(count & count, 4);
        return this->flags.zf || (this->flags.sf != this->flags.of);
    }

    bool name_matches(std::uint32_t entry_name, std::uint32_t perm_name) {
        this->flags.minus(entry_name, perm_name, 4);
        return this->flags.zf;
    }

    void set_found_index(std::uint32_t idx) { this->gp[eax] = idx; }

    bool advance(std::uint32_t &idx, std::uint32_t &cur_ptr, std::uint32_t count) {
        idx = this->flags.increment(idx, 4, false);
        this->gp[edx] = idx;
        cur_ptr = this->flags.plus(cur_ptr, logic::permutation_stride, 4);
        this->gp[ecx] = cur_ptr;
        this->flags.minus(idx, count, 4);
        return this->flags.sf != this->flags.of;
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == tag_instances_read || a == regions_ptr_read || a == perm_count_read) this->gp[esi] = value;
        else if (a == model_def_ptr_read) this->gp[edx] = value;
        else if (a == perms_ptr_read) this->gp[ecx] = value;
    }

    void finish(bool pop_esi_reg) {
        if (pop_esi_reg) this->gp[esi] = this->pop(0x1700d0u);
        this->ret(0x1700d1u, 0u);
        this->publish(0x1700d1u);
    }

    void finish_not_found() {
        this->gp[esi] = this->pop(0x1700ccu);
        this->ret(0x1700cdu, 0u);
        this->publish(0x1700cdu);
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::model_find_permutation_index::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x170080u, 0x1700d1u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_model_find_permutation_index_detail
