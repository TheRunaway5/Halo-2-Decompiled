#pragma once
// Boundary adapter for model region index lookup, 170030
// (native_tu15_model_find_region_index_systems.hpp).
// ABI: ECX = model_tag_datum, EDI = region_string_id -> EAX = index or -1 (RET 0).
// HALO2_REFERENCE_MODEL_FIND_REGION_INDEX=1 restores the translated body.
// HALO2_VERIFY_MODEL_FIND_REGION_INDEX=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/objects/native_tu15_model_find_region_index_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_model_find_region_index_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_model_find_region_index;
using Access = logic::model_find_region_index::Access;
using Outcome = logic::model_find_region_index::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_MODEL_FIND_REGION_INDEX"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_MODEL_FIND_REGION_INDEX"); return v; }
enum Branch : unsigned {
    invalid_model_tag,
    zero_region_name,
    empty_regions,
    found_region,
    not_found,
    branch_count,
};
static_assert(unsigned(Outcome::not_found) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Model find region index"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x17003cu, // tag_instances_read
    0x17004bu, // model_def_ptr_read
    0x170050u, // region_count_read
    0x170059u, // regions_ptr_read
    0x170060u, // region_name_read
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::region_name_read) + 1u);

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t model_datum() const { return this->gp[ecx]; }
    std::uint32_t region_name() const { return this->gp[edi]; }

    void init_not_found() {
        this->gp[eax] = this->flags.logic(this->gp[eax] | logic::invalid_datum, 4);
    }

    bool is_invalid_datum(std::uint32_t d) {
        this->flags.minus(d, logic::invalid_datum, 4);
        return this->flags.zf;
    }

    bool is_zero_name(std::uint32_t name) {
        this->flags.logic(name & name, 4);
        return this->flags.zf;
    }

    std::uint32_t tag_entry_offset(std::uint32_t d) {
        std::uint32_t idx = this->flags.logic(d & logic::datum_index_mask, 4);
        idx = this->flags.shift(idx, logic::tag_entry_shift, 4);
        this->gp[ecx] = idx;
        return idx;
    }

    void push_esi() { this->push(0x17004fu, this->gp[esi]); }

    bool init_and_check_empty(std::uint32_t count) {
        this->gp[edx] = this->flags.logic(this->gp[edx] ^ this->gp[edx], 4);
        this->flags.logic(count & count, 4);
        return this->flags.zf || (this->flags.sf != this->flags.of);
    }

    bool name_matches(std::uint32_t entry_name, std::uint32_t region_name) {
        this->flags.minus(entry_name, region_name, 4);
        return this->flags.zf;
    }

    void set_found_index(std::uint32_t idx) { this->gp[eax] = idx; }

    bool advance(std::uint32_t &idx, std::uint32_t &cur_ptr, std::uint32_t count) {
        idx = this->flags.increment(idx, 4, false);
        this->gp[edx] = idx;
        cur_ptr = this->flags.plus(cur_ptr, logic::region_stride, 4);
        this->gp[ecx] = cur_ptr;
        this->flags.minus(idx, count, 4);
        return this->flags.sf != this->flags.of;
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == tag_instances_read) this->gp[edx] = value;
        else if (a == model_def_ptr_read || a == regions_ptr_read) this->gp[ecx] = value;
        else if (a == region_count_read) this->gp[esi] = value;
    }

    void finish(bool pop_esi_reg) {
        if (pop_esi_reg) this->gp[esi] = this->pop(0x170070u);
        this->ret(0x170071u, 0u);
        this->publish(0x170071u);
    }

    void finish_not_found() {
        this->gp[esi] = this->pop(0x17006cu);
        this->ret(0x17006du, 0u);
        this->publish(0x17006du);
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::model_find_region_index::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x170030u, 0x170071u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_model_find_region_index_detail
