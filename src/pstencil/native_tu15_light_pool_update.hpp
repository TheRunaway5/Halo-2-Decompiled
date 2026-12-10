#pragma once
// Boundary adapter for dynamic light pool frame updater, C3430
// (native_tu15_light_pool_update_systems.hpp).
// ABI: void(); dispatches 16EA60, C2CB0, 1D30F0, C4D30, C5290.
// HALO2_REFERENCE_LIGHT_POOL_UPDATE=1 restores the translated body.
// HALO2_VERIFY_LIGHT_POOL_UPDATE=1 records the native run and replays the
// unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "pstencil/native_tu15_light_pool_update_systems.hpp"
#include <bit>

namespace halo2::native_light_pool_update_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
using native_tu15_leaves::ordered_mul_ss;
namespace logic = halo2::native_light_pool_update;
using Access = logic::light_pool_update::Access;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_LIGHT_POOL_UPDATE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_LIGHT_POOL_UPDATE"); return v; }
enum Branch : unsigned {
    first_slot_none,
    first_slot_found,
    first_datum_invalid,
    attach_flag_clear,
    attach_primary_valid,
    attach_secondary_valid,
    attach_both_none,
    attach_obj_visible,
    detach_with_cluster,
    detach_without_cluster,
    timed_flag_clear,
    timed_not_expired,
    timed_expired,
    iter_at_limit,
    iter_scan_skip,
    iter_scan_hit,
    iter_scan_exhausted,
    iter_continue,
    iter_done,
    datum_none_reset,
    iter_start_negative,
    branch_count
};
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Light pool update"}; return v; }

inline constexpr std::uint32_t sites[]{
    0xc3433u, 0xc3438u, 0xc343du, 0xc3443u, 0xc3458u,
    0xc345bu, 0xc3461u, 0xc3477u, 0xc3480u, 0xc3483u,
    0xc3498u, 0xc34a7u, 0xc34acu, 0xc34b0u, 0xc34b9u,
    0xc34bfu, 0xc34c7u, 0xc34d7u, 0xc34dcu, 0xc34dfu,
    0xc34ecu, 0xc34f2u, 0xc34f5u, 0xc350eu, 0xc350eu,
    0xc3518u, 0xc351cu, 0xc3522u, 0xc3525u, 0xc3529u,
    0xc3531u, 0xc3539u, 0xc3541u, 0xc3562u, 0xc356fu,
    0xc3576u, 0xc3591u, 0xc35a7u, 0xc35aau, 0xc35b0u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::next_salt) + 1u);

template<class State, class Dispatch> struct Adapter : Port<State> {
    Dispatch &dispatch;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d)
        : Port<State>(s, c, t, {}), dispatch(d) {}

    std::uint32_t instruction(Access a, std::uint32_t) { return sites[unsigned(a)]; }

    void mark_first_slot_none() { this->reached(Branch::first_slot_none); }
    void mark_first_slot_found() { this->reached(Branch::first_slot_found); }
    void mark_first_datum_invalid() { this->reached(Branch::first_datum_invalid); }
    void mark_attach_flag_clear() { this->reached(Branch::attach_flag_clear); }
    void mark_attach_primary_valid() { this->reached(Branch::attach_primary_valid); }
    void mark_attach_secondary_valid() { this->reached(Branch::attach_secondary_valid); }
    void mark_attach_both_none() { this->reached(Branch::attach_both_none); }
    void mark_attach_obj_visible() { this->reached(Branch::attach_obj_visible); }
    void mark_detach_with_cluster() { this->reached(Branch::detach_with_cluster); }
    void mark_detach_without_cluster() { this->reached(Branch::detach_without_cluster); }
    void mark_timed_flag_clear() { this->reached(Branch::timed_flag_clear); }
    void mark_timed_not_expired() { this->reached(Branch::timed_not_expired); }
    void mark_timed_expired() { this->reached(Branch::timed_expired); }
    void mark_iter_at_limit() { this->reached(Branch::iter_at_limit); }
    void mark_iter_scan_skip() { this->reached(Branch::iter_scan_skip); }
    void mark_iter_scan_hit() { this->reached(Branch::iter_scan_hit); }
    void mark_iter_scan_exhausted() { this->reached(Branch::iter_scan_exhausted); }
    void mark_iter_continue() { this->reached(Branch::iter_continue); }
    void mark_iter_done() { this->reached(Branch::iter_done); }
    void mark_datum_none_reset() { this->reached(Branch::datum_none_reset); }
    void mark_iter_start_negative() { this->reached(Branch::iter_start_negative); }

    void open_frame() {
        this->gp[esp] = this->flags.minus(this->gp[esp], logic::stack_frame_bytes, 4);
    }
    void push_ebx_esi() {
        this->push(0xc343bu, this->gp[ebx]);
        this->push(0xc343cu, this->gp[esi]);
    }
    std::uint32_t tick_slot_init() const { return this->gp[esp] + 0xcu; }

    std::uint32_t find_first_slot(std::uint32_t light_array) {
        auto &gp = this->gp;
        gp[edx] = this->flags.logic(0u, 4);
        gp[ecx] = light_array;
        auto child = [&](State &v) { dispatch(v, logic::datum_first_target, 0xc344bu, false); };
        this->call(0xc344bu, 0xc3450u, logic::datum_first_target, child);
        return gp[eax];
    }

    std::uint32_t init_datum_invalid() {
        this->gp[ebx] = this->flags.logic(this->gp[ebx] | logic::invalid_datum, 4);
        return this->gp[ebx];
    }

    bool is_valid_index(std::uint32_t idx) {
        this->flags.minus(idx, logic::invalid_datum, 4);
        return !this->flags.zf;
    }

    bool is_invalid_datum(std::uint32_t datum) {
        this->flags.minus(datum, logic::invalid_datum, 4);
        return this->flags.zf != 0;
    }

    std::uint32_t mul_first_slot(std::uint32_t dsize, std::uint32_t idx) {
        this->gp[edx] = this->flags.product(dsize, idx);
        return this->gp[edx];
    }

    std::uint32_t pack_first_datum(std::uint32_t salt, std::uint32_t idx) {
        auto &gp = this->gp;
        gp[ebx] = this->flags.shift(salt, 0x10u, 4);
        gp[ebx] = this->flags.logic(gp[ebx] | idx, 4);
        return gp[ebx];
    }

    void push_ebp_edi() {
        this->push(0xc3473u, this->gp[ebp]);
        this->push(0xc3474u, this->gp[edi]);
    }

    std::uint32_t extract_slot_index(std::uint32_t datum) {
        auto &gp = this->gp;
        gp[ebp] = datum;
        gp[ebp] = this->flags.logic(gp[ebp] & 0xffffu, 4);
        return gp[ebp];
    }

    std::uint32_t mul_light_stride(std::uint32_t slot_idx) {
        auto &gp = this->gp;
        gp[edi] = slot_idx;
        gp[edi] = this->flags.product(gp[edi], logic::light_entry_stride);
        return gp[edi];
    }

    std::uint32_t advance_light_ptr(std::uint32_t base, std::uint32_t off) {
        this->gp[esi] = this->flags.plus(base, off, 4);
        return this->gp[esi];
    }

    std::uint32_t light_tag_offset(std::uint32_t tag_datum) {
        auto &gp = this->gp;
        gp[edx] = this->flags.logic(tag_datum & 0xffffu, 4);
        gp[edx] = this->flags.shift(gp[edx], 4u, 4);
        return gp[edx];
    }

    void push_light_datum_for_update(std::uint32_t datum) { this->push(0xc34abu, datum); }
    std::uint32_t saved_slot_push_addr() const { return this->gp[esp] + 0x14u; }
    std::uint32_t saved_tag_push_addr() const { return this->gp[esp] + 0x1cu; }
    std::uint32_t saved_slot_loop_addr() const { return this->gp[esp] + 0x10u; }
    std::uint32_t saved_tick_loop_addr() const { return this->gp[esp] + 0x14u; }
    std::uint32_t saved_tag_loop_addr() const { return this->gp[esp] + 0x18u; }

    void call_light_update() {
        auto child = [&](State &v) { dispatch(v, logic::light_update_target, 0xc34b4u, false); };
        this->call(0xc34b4u, 0xc34b9u, logic::light_update_target, child);
    }

    bool test_attach_flag(std::uint32_t f) {
        this->flags.logic((f & 0xffu) & logic::light_flag_attached, 1);
        return !this->flags.zf;
    }

    std::uint32_t object_header_slot(std::uint32_t obj_datum) {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(obj_datum & 0xffffu, 4);
        gp[edx] = gp[eax] + gp[eax] * 2u;
        return gp[edx] * 4u;
    }

    bool test_object_detached(std::uint32_t obj_flags) {
        auto &gp = this->gp;
        std::uint32_t v = this->flags.right(obj_flags & 0xffu, 2u, 1, false);
        set_low_byte(gp[eax], v);
        v = this->flags.logic(v & 1u, 1);
        set_low_byte(gp[eax], v);
        this->flags.logic(v & v, 1);
        return !this->flags.zf;
    }

    std::uint32_t advance_detach_ptr(std::uint32_t base, std::uint32_t off) {
        this->gp[ebp] = this->flags.plus(base, off, 4);
        return this->gp[ebp];
    }

    bool test_cluster_flag(std::uint32_t f) {
        this->flags.logic((f & 0xffu) & logic::light_flag_in_cluster, 1);
        return !this->flags.zf;
    }

    void call_cluster_unlink(std::uint32_t anchor, std::uint32_t datum) {
        auto &gp = this->gp;
        gp[eax] = anchor;
        this->push(0xc3502u, gp[eax]);
        this->push(0xc3503u, datum);
        gp[edi] = logic::light_cluster_ref_global;
        auto child = [&](State &v) { dispatch(v, logic::cluster_unlink_target, 0xc3509u, false); };
        this->call(0xc3509u, 0xc350eu, logic::cluster_unlink_target, child);
    }

    std::uint32_t clear_attach_bit(std::uint32_t old_f) {
        return this->flags.logic((old_f & 0xffu) & logic::light_flag_clear_attached_mask, 1);
    }

    void call_light_detach(std::uint32_t datum) {
        this->push(0xc3512u, datum);
        auto child = [&](State &v) { dispatch(v, logic::light_detach_target, 0xc3513u, false); };
        this->call(0xc3513u, 0xc3518u, logic::light_detach_target, child);
    }

    bool test_timed_flag(std::uint32_t f) {
        this->flags.logic((f & 0xffu) & logic::light_flag_timed, 1);
        return !this->flags.zf;
    }

    std::uint32_t sub_elapsed_ticks(std::uint32_t now, std::uint32_t created) {
        this->gp[ecx] = this->flags.minus(now, created, 4);
        return this->gp[ecx];
    }

    void convert_elapsed_to_xmm0(std::uint32_t elapsed) {
        this->s.xmm[0] = _mm_cvtsi32_ss(this->s.xmm[0], std::bit_cast<std::int32_t>(elapsed));
    }

    void convert_tps_to_xmm1(std::uint32_t tps) {
        this->s.xmm[1] = _mm_cvtsi32_ss(this->s.xmm[1], std::bit_cast<std::int32_t>(tps));
    }

    bool is_expired(std::uint32_t dur_bits) {
        this->s.xmm[1] = ordered_mul_ss(this->s.xmm[1], _mm_set_ss(std::bit_cast<float>(dur_bits)));
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[1], false);
        return !this->flags.cf && !this->flags.zf;
    }

    void call_light_expire(std::uint32_t datum) {
        this->push(0xc354eu, 1u);
        this->push(0xc3550u, datum);
        auto child = [&](State &v) { dispatch(v, logic::light_expire_target, 0xc3551u, false); };
        this->call(0xc3551u, 0xc3556u, logic::light_expire_target, child);
    }

    std::uint32_t zero_scan_index() {
        this->gp[eax] = this->flags.logic(0u, 4);
        return 0u;
    }

    std::uint32_t next_scan_index(std::uint32_t slot_idx) {
        this->gp[eax] = slot_idx + 1u;
        return this->gp[eax];
    }

    std::uint32_t init_next_slot_invalid() {
        this->gp[esi] = this->flags.logic(this->gp[esi] | logic::invalid_datum, 4);
        return this->gp[esi];
    }

    bool test_scan_non_negative(std::uint32_t idx) {
        this->flags.logic(idx & idx, 4);
        return this->flags.sf == this->flags.of;
    }

    bool cmp_scan_lt_max(std::uint32_t idx, std::uint32_t max_cnt) {
        this->flags.minus(idx, max_cnt, 4);
        return this->flags.sf != this->flags.of;
    }

    std::uint32_t prepare_bitmask_probe(std::uint32_t idx) {
        auto &gp = this->gp;
        gp[ecx] = idx;
        gp[ecx] = this->flags.logic(gp[ecx] & 0x1fu, 4);
        gp[ebp] = 1u;
        gp[ebp] = this->flags.shift(gp[ebp], gp[ecx] & 0xffu, 4);
        gp[ecx] = idx;
        gp[ecx] = this->flags.right(gp[ecx], 5u, 4, true);
        return gp[ecx] * 4u;
    }

    bool test_bitmask_word(std::uint32_t word) {
        this->flags.logic(word & this->gp[ebp], 4);
        return !this->flags.zf;
    }

    std::uint32_t accept_found_slot(std::uint32_t idx) {
        this->gp[esi] = idx;
        return idx;
    }

    std::uint32_t inc_scan_index(std::uint32_t idx) {
        this->gp[eax] = this->flags.increment(idx, 4, false);
        return this->gp[eax];
    }

    std::uint32_t init_next_datum_invalid() {
        this->gp[eax] = this->flags.logic(this->gp[eax] | logic::invalid_datum, 4);
        return this->gp[eax];
    }

    std::uint32_t mul_next_slot(std::uint32_t dsize, std::uint32_t slot) {
        this->gp[edx] = this->flags.product(dsize, slot);
        return this->gp[edx];
    }

    std::uint32_t pack_next_datum(std::uint32_t salt, std::uint32_t slot) {
        auto &gp = this->gp;
        gp[eax] = this->flags.shift(salt, 0x10u, 4);
        gp[eax] = this->flags.logic(gp[eax] | slot, 4);
        return gp[eax];
    }

    std::uint32_t commit_next_datum(std::uint32_t next_datum) {
        this->flags.minus(next_datum, logic::invalid_datum, 4);
        this->gp[ebx] = next_datum;
        return next_datum;
    }

    bool should_exit_loop() const { return this->flags.zf != 0; }

    void epilogue_after_loop() {
        this->gp[edi] = this->pop(0xc35c4u);
        this->gp[ebp] = this->pop(0xc35c5u);
        epilogue_no_loop();
    }

    void epilogue_no_loop() {
        this->gp[esi] = this->pop(0xc35c6u);
        this->gp[ebx] = this->pop(0xc35c7u);
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::stack_frame_bytes, 4);
        this->ret(0xc35cbu, 0u);
        this->publish(0xc35cbu);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        using enum Access;
        switch (a) {
        case game_time_init:
        case tag_instances_ptr:
        case primary_object_datum:
        case secondary_object_datum:
        case object_headers_ptr:
        case creation_tick:
        case next_data_base:
            gp[eax] = v;
            break;
        case current_tick_init:
        case first_data_base:
        case light_tag_def_ptr:
        case object_headers_data:
        case reload_current_tick:
        case reload_tag_def_ptr:
            gp[ecx] = v;
            break;
        case light_array_init:
        case light_array_loop:
        case loop_data_base:
            gp[esi] = v;
            break;
        case first_datum_size:
        case light_tag_datum:
        case light_array_detach:
        case game_time_expire:
        case iter_bitmask_ptr:
        case next_datum_size:
            gp[edx] = v;
            break;
        case first_salt:
            gp[ebx] = logic::widen16(v);
            break;
        case object_header_flags:
        case detach_flags_load:
            set_low_byte(gp[eax], v);
            break;
        case detach_data_base:
        case reload_slot_idx:
            gp[ebp] = v;
            break;
        case ticks_per_second:
        case next_salt:
            gp[eax] = logic::widen16(v);
            break;
        case light_array_iter:
            gp[ebx] = v;
            break;
        case iter_max_count:
            gp[edi] = v;
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        logic::light_pool_update::update(memory, *this);
    }
};

template<class State, class Reference, class Dispatch>
bool bridge(State &s, Reference reference, Dispatch dispatch) {
    return run_owner(s, 0xc3430u, 0xc35cbu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Dispatch>(v, c, t, dispatch); });
}
} // namespace halo2::native_light_pool_update_detail
