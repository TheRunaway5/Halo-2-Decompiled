#pragma once
// Boundary adapter for filtered level-handle datum table populator, 1A5F10
// (native_tu15_level_handles_populate_filtered_systems.hpp).
// ABI: stdcall (datum_table*, filter_kind) -> void, RET 8.
// Direct children: 140910, 16E600, 16E6A0.
// HALO2_REFERENCE_LEVEL_HANDLES_POPULATE_FILTERED=1 restores the translated body.
// HALO2_VERIFY_LEVEL_HANDLES_POPULATE_FILTERED=1 records the native run and replays
// the unmodified translated body against it.
#include "campaign/native_tu15_level_handles_populate_filtered_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_level_handles_populate_filtered_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_level_handles_populate_filtered;
using Access = logic::level_handles_populate_filtered::Access;
using Outcome = logic::level_handles_populate_filtered::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_LEVEL_HANDLES_POPULATE_FILTERED"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_LEVEL_HANDLES_POPULATE_FILTERED"); return v; }
enum Branch : unsigned {
    no_block,
    empty_block,
    populated_none_matched,
    populated_handles,
    branch_count,
};
static_assert(unsigned(Outcome::populated_handles) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Level handles populate filtered"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x1a5f10u, 0x1a5f1au, 0x1a5f2bu, 0x1a5f35u, 0x1a5f45u,
    0x1a5f50u, 0x1a5f5fu, 0x1a5f69u, 0x1a5f79u, 0x1a5f7du,
    0x1a5f82u, 0x1a5f86u, 0x1a5f8au, 0x1a5f92u, 0x1a5f97u,
    0x1a5fbcu, 0x1a5fdcu, 0x1a5fdfu, 0x1a5fe8u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::datum_handle_write) + 1u);

template<class State, class SortChild, class ResetChild, class AllocChild>
struct Adapter : Port<State> {
    SortChild &sort_child;
    ResetChild &reset_child;
    AllocChild &alloc_child;

    Adapter(State &s, std::uint32_t *c, Trace<State> *t, SortChild &sc, ResetChild &rc, AllocChild &ac)
        : Port<State>(s, c, t, {}), sort_child(sc), reset_child(rc), alloc_child(ac) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_val() const { return this->gp[esp]; }
    std::uint32_t edi_val() const { return this->gp[edi]; }

    void sub_frame_and_push_ebp_esi(std::uint32_t frame) {
        this->gp[esp] = this->flags.minus(this->gp[esp], frame, 4);
        this->push(0x1a5f18u, this->gp[ebp]);
        this->push(0x1a5f19u, this->gp[esi]);
    }
    bool init_zero_and_check_ptrs(std::uint32_t mh, std::uint32_t meta) {
        this->gp[edx] = this->flags.logic(this->gp[edx] ^ this->gp[edx], 4);
        this->flags.logic(mh & mh, 4);
        this->push(0x1a5f24u, this->gp[edi]);
        if (this->flags.zf) return false;
        this->flags.logic(meta & meta, 4);
        return !this->flags.zf;
    }
    bool is_nonzero32(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !this->flags.zf;
    }
    void zero_edx() { this->gp[edx] = this->flags.logic(this->gp[edx] ^ this->gp[edx], 4); }
    void zero_ecx() { this->gp[ecx] = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4); }
    bool zero_ebp_and_has_block(std::uint32_t block) {
        this->gp[ebp] = this->flags.logic(this->gp[ebp] ^ this->gp[ebp], 4);
        this->flags.logic(block & block, 4);
        return !this->flags.zf;
    }
    void push_ebx_and_zero() {
        this->push(0x1a5f47u, this->gp[ebx]);
        this->gp[ebx] = this->flags.logic(this->gp[ebx] ^ this->gp[ebx], 4);
    }
    bool is_positive32(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !(this->flags.zf || (this->flags.sf != this->flags.of));
    }
    std::uint32_t zero_edi() {
        this->gp[edi] = this->flags.logic(this->gp[edi] ^ this->gp[edi], 4);
        return this->gp[edi];
    }
    bool zero_ecx_and_check_ptrs(std::uint32_t mh, std::uint32_t meta) {
        this->gp[ecx] = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4);
        this->flags.logic(mh & mh, 4);
        if (this->flags.zf) return false;
        this->flags.logic(meta & meta, 4);
        return !this->flags.zf;
    }
    bool zero_eax_and_has_block2(std::uint32_t b2) {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->flags.logic(b2 & b2, 4);
        return !this->flags.zf;
    }
    bool is_gt_zero_eax(std::uint32_t cnt) {
        this->flags.minus(cnt, this->gp[eax], 4);
        return !(this->flags.zf || (this->flags.sf != this->flags.of));
    }
    std::uint32_t add_entry_offset(std::uint32_t data, std::uint32_t off) {
        this->gp[eax] = this->flags.plus(data, off, 4);
        return this->gp[eax];
    }
    bool is_equal32(std::uint32_t a, std::uint32_t b) {
        this->flags.minus(a, b, 4);
        return this->flags.zf;
    }
    std::uint32_t inc_ebp() {
        this->gp[ebp] = this->flags.increment(this->gp[ebp], 4, false);
        return this->gp[ebp];
    }
    bool advance_scan(std::uint32_t cnt, std::uint32_t &off, std::uint32_t stride) {
        this->gp[ebx] = this->flags.increment(this->gp[ebx], 4, false);
        this->gp[edi] = this->flags.plus(this->gp[edi], stride, 4);
        off = this->gp[edi];
        this->flags.minus(this->gp[ebx], cnt, 4);
        return this->flags.sf != this->flags.of;
    }
    void pop_ebx() { this->gp[ebx] = this->pop(0x1a5fa4u); }
    void call_quicksort4(std::uint32_t cnt, std::uint32_t cmp_fn, std::uint32_t target) {
        this->push(0x1a5fa5u, 0u);
        this->push(0x1a5fa7u, cmp_fn);
        this->gp[edx] = this->gp[esp] + 0x6cu;
        this->push(0x1a5fb0u, this->gp[edx]);
        this->gp[eax] = cnt;
        this->gp[ecx] = this->gp[esp] + 0x18u;
        this->call(0x1a5fb7u, 0x1a5fbcu, target, sort_child);
    }
    void call_reset_table(std::uint32_t, std::uint32_t target) {
        this->call(0x1a5fc0u, 0x1a5fc5u, target, reset_child);
    }
    bool zero_edi_and_is_positive(std::uint32_t cnt) {
        this->gp[edi] = this->flags.logic(this->gp[edi] ^ this->gp[edi], 4);
        this->flags.logic(cnt & cnt, 4);
        return !(this->flags.zf || (this->flags.sf != this->flags.of));
    }
    std::uint32_t call_alloc_datum(std::uint32_t tbl, std::uint32_t target) {
        this->gp[edx] = tbl;
        this->call(0x1a5fd2u, 0x1a5fd7u, target, alloc_child);
        return this->gp[eax];
    }
    std::uint32_t mask_low16(std::uint32_t datum) {
        this->gp[eax] = this->flags.logic(datum & 0xffffu, 4);
        return this->gp[eax];
    }
    bool advance_insert(std::uint32_t cnt) {
        this->gp[edi] = this->flags.increment(this->gp[edi], 4, false);
        this->flags.minus(this->gp[edi], cnt, 4);
        return this->flags.sf != this->flags.of;
    }
    void finish(std::uint32_t frame, std::uint32_t pop_bytes) {
        this->gp[edi] = this->pop(0x1a5ff1u);
        this->gp[esi] = this->pop(0x1a5ff2u);
        this->gp[ebp] = this->pop(0x1a5ff3u);
        this->gp[esp] = this->flags.plus(this->gp[esp], frame, 4);
        this->ret(0x1a5ff7u, pop_bytes);
        this->publish(0x1a5ff7u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        switch (a) {
        case map_header_init_read:
        case meta_present_init_read:
        case block_count_init_read:
        case map_header_loop_read:
        case meta_present_loop_read:
        case block_data_ptr_read:
        case entry_handle_read:
        case block_count_loop_read: this->gp[eax] = v; break;
        case scenario_meta_read:
        case arg_table_read: this->gp[esi] = v; break;
        case meta_block_init_read:
        case sorted_handle_read: this->gp[edx] = v; break;
        case meta_block_loop_read:
        case arg_filter_read:
        case table_data_ptr_read: this->gp[ecx] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::level_handles_populate_filtered::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class SortChild, class ResetChild, class AllocChild>
bool bridge(State &s, Reference reference, SortChild sort_child, ResetChild reset_child, AllocChild alloc_child) {
    return run_owner(s, 0x1a5f10u, 0x1a5ff7u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, SortChild, ResetChild, AllocChild>(v, c, t, sort_child, reset_child, alloc_child);
        });
}
} // namespace halo2::native_level_handles_populate_filtered_detail
