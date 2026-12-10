#pragma once
// Boundary adapter for transparent geometry collector, 44C80
// (native_tu15_transparent_collection_systems.hpp).
// ABI: 8 stack args (RET 32); dispatches 45CD0 and 41030.
// HALO2_REFERENCE_TRANSPARENT_COLLECTION=1 restores the translated body.
// HALO2_VERIFY_TRANSPARENT_COLLECTION=1 records the native run and replays the
// unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "rendering/native_tu15_transparent_collection_systems.hpp"

namespace halo2::native_transparent_collection_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_transparent_collection;
using Access = logic::transparent_collection::Access;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_TRANSPARENT_COLLECTION"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_TRANSPARENT_COLLECTION"); return v; }
enum Branch : unsigned {
    pass_zero,
    pass_nonzero,
    empty_range,
    skip_layer_mask,
    skip_render_layer,
    skip_bit0_clear,
    skip_zero_byte_1a,
    sort_key_invalid,
    sort_key_table,
    source_render_model,
    source_bsp_cluster,
    source_bsp_instanced,
    skip_null_parts,
    material_override_ff,
    material_keep_args,
    skip_nonpositive_parts,
    part_filter_reject,
    part_submit_arg7_nonzero,
    part_submit_ah_sign,
    part_submit_force_none,
    inner_loop_continue,
    outer_loop_continue,
    branch_count
};
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Transparent collection"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x44c83u, 0x44c87u, 0x44c91u, 0x44c9eu, 0x44cb6u,
    0x44cc2u, 0x44cddu, 0x44ce0u, 0x44cfdu, 0x44d08u,
    0x44d11u, 0x44d15u, 0x44d1du, 0x44d21u, 0x44d2eu,
    0x44d35u, 0x44d39u, 0x44d41u, 0x44d4fu, 0x44d53u,
    0x44d56u, 0x44d64u, 0x44d68u, 0x44d76u, 0x44d79u,
    0x44d7fu, 0x44d93u, 0x44d99u, 0x44d9cu, 0x44da1u,
    0x44db3u, 0x44db8u, 0x44dc4u, 0x44dc8u, 0x44dccu,
    0x44dd8u, 0x44ddbu, 0x44de1u, 0x44de5u, 0x44de9u,
    0x44dedu, 0x44df1u, 0x44df9u, 0x44e00u, 0x44e15u,
    0x44e1du, 0x44e29u, 0x44e2du, 0x44e31u, 0x44e36u,
    0x44e45u, 0x44e55u, 0x44e59u, 0x44e60u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::reload_limit_outer) + 1u);

template<class State, class Dispatch> struct Adapter : Port<State> {
    Dispatch &dispatch;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d)
        : Port<State>(s, c, t, {}), dispatch(d) {}

    std::uint32_t instruction(Access a, std::uint32_t) { return sites[unsigned(a)]; }

    void mark_pass_zero() { this->reached(Branch::pass_zero); }
    void mark_pass_nonzero() { this->reached(Branch::pass_nonzero); }
    void mark_empty_range() { this->reached(Branch::empty_range); }
    void mark_skip_layer_mask() { this->reached(Branch::skip_layer_mask); }
    void mark_skip_render_layer() { this->reached(Branch::skip_render_layer); }
    void mark_skip_bit0_clear() { this->reached(Branch::skip_bit0_clear); }
    void mark_skip_zero_byte_1a() { this->reached(Branch::skip_zero_byte_1a); }
    void mark_sort_key_invalid() { this->reached(Branch::sort_key_invalid); }
    void mark_sort_key_table() { this->reached(Branch::sort_key_table); }
    void mark_source_render_model() { this->reached(Branch::source_render_model); }
    void mark_source_bsp_cluster() { this->reached(Branch::source_bsp_cluster); }
    void mark_source_bsp_instanced() { this->reached(Branch::source_bsp_instanced); }
    void mark_skip_null_parts() { this->reached(Branch::skip_null_parts); }
    void mark_material_override_ff() { this->reached(Branch::material_override_ff); }
    void mark_material_keep_args() { this->reached(Branch::material_keep_args); }
    void mark_skip_nonpositive_parts() { this->reached(Branch::skip_nonpositive_parts); }
    void mark_part_filter_reject() { this->reached(Branch::part_filter_reject); }
    void mark_part_submit_arg7_nonzero() { this->reached(Branch::part_submit_arg7_nonzero); }
    void mark_part_submit_ah_sign() { this->reached(Branch::part_submit_ah_sign); }
    void mark_part_submit_force_none() { this->reached(Branch::part_submit_force_none); }
    void mark_inner_loop_continue() { this->reached(Branch::inner_loop_continue); }
    void mark_outer_loop_continue() { this->reached(Branch::outer_loop_continue); }

    void open_frame() {
        this->gp[esp] = this->flags.minus(this->gp[esp], logic::stack_frame_bytes, 4);
    }
    std::uint32_t arg0_init_addr() const { return this->gp[esp] + 0x44u; }
    std::uint32_t limit_init_slot() const { return this->gp[esp] + 0x14u; }
    std::uint32_t parts_slot() const { return this->gp[esp] + 0x10u; }
    std::uint32_t sort_key_slot() const { return this->gp[esp] + 0x14u; }
    std::uint32_t sub_flags_slot() const { return this->gp[esp] + 0x18u; }
    std::uint32_t shader_idx_slot() const { return this->gp[esp] + 0x1cu; }
    std::uint32_t limit_loop_slot() const { return this->gp[esp] + 0x20u; }
    std::uint32_t arg1_loop_addr() const { return this->gp[esp] + 0x58u; }
    std::uint32_t arg2_loop_addr() const { return this->gp[esp] + 0x5cu; }
    std::uint32_t arg3_loop_addr() const { return this->gp[esp] + 0x60u; }
    std::uint32_t arg4_loop_addr() const { return this->gp[esp] + 0x64u; }
    std::uint32_t arg5_loop_addr() const { return this->gp[esp] + 0x68u; }
    std::uint32_t arg6_loop_addr() const { return this->gp[esp] + 0x6cu; }
    std::uint32_t arg7_loop_addr() const { return this->gp[esp] + 0x70u; }
    std::uint32_t arg2_after_1push_addr() const { return this->gp[esp] + 0x60u; }
    std::uint32_t arg0_after_4push_addr() const { return this->gp[esp] + 0x64u; }

    bool test_pass_selector_first(std::uint32_t pass_sel, std::uint32_t split_cnt) {
        this->flags.logic(pass_sel & pass_sel, 4);
        this->gp[eax] = split_cnt;
        return !this->flags.zf;
    }

    std::uint32_t select_limit(std::uint32_t pass_sel, std::uint32_t split_cnt, std::uint32_t total_cnt, bool nonzero) {
        if (nonzero) this->gp[eax] = total_cnt;
        else this->gp[eax] = split_cnt;
        this->flags.logic(pass_sel & pass_sel, 4);
        this->gp[eax] = this->gp[eax] & 0xffffu;
        return this->gp[eax];
    }

    void push_edi() { this->push(0x44c9du, this->gp[edi]); }
    std::uint32_t start_index_zero() {
        this->gp[edi] = this->flags.logic(0u, 4);
        return 0u;
    }
    std::uint32_t start_index_split(std::uint32_t split_cnt) {
        this->gp[edi] = split_cnt & 0xffffu;
        return this->gp[edi];
    }

    bool cmp_idx_lt_limit(std::uint32_t idx, std::uint32_t limit) {
        this->flags.minus(idx, limit, 4);
        return this->flags.sf != this->flags.of;
    }

    void push_ebx_ebp_esi() {
        this->push(0x44cb3u, this->gp[ebx]);
        this->push(0x44cb4u, this->gp[ebp]);
        this->push(0x44cb5u, this->gp[esi]);
    }

    std::uint32_t sign_extend_idx(std::uint32_t idx) {
        this->gp[ecx] = logic::widen16(idx);
        return this->gp[ecx];
    }

    std::uint32_t entry_byte_offset(std::uint32_t signed_idx) {
        this->gp[eax] = this->flags.shift(signed_idx, 5u, 4);
        return this->gp[eax];
    }

    std::uint32_t set_entry_ptr(std::uint32_t ptr) {
        this->gp[ebp] = ptr;
        return ptr;
    }

    bool test_layer_mask(std::uint32_t entry_flags, std::uint32_t layer_mask) {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(entry_flags & layer_mask, 4);
        this->flags.logic(gp[eax] & logic::layer_mask_bits, 4);
        return !this->flags.zf;
    }

    bool match_render_layer(std::uint32_t packed_meta, std::uint32_t target_layer) {
        auto &gp = this->gp;
        gp[esi] = this->flags.right(packed_meta, 4u, 4, false);
        gp[esi] = this->flags.logic(gp[esi] & logic::render_layer_mask, 4);
        this->flags.minus(gp[esi], target_layer, 4);
        return this->flags.zf != 0;
    }

    bool test_entry_active_bit(std::uint32_t entry_flags) {
        this->flags.logic((entry_flags & 0xffu) & 1u, 1);
        return !this->flags.zf;
    }

    bool test_visible_byte(std::uint32_t vis) {
        this->flags.logic((vis & 0xffu) & (vis & 0xffu), 1);
        return !this->flags.cf && !this->flags.zf;
    }

    std::uint32_t extract_shader_idx(std::uint32_t packed_meta) {
        this->gp[eax] = this->flags.logic(packed_meta & logic::shader_index_mask, 4);
        return this->gp[eax];
    }

    bool cmp_sort_idx_ff(std::uint32_t sort_idx) {
        this->flags.minus(sort_idx & 0xffu, 0xffu, 1);
        return this->flags.zf != 0;
    }

    std::uint32_t sort_key_offset(std::uint32_t sort_idx) {
        this->gp[ecx] = sort_idx & 0xffu;
        return this->gp[ecx] * 4u;
    }

    bool is_invalid_datum(std::uint32_t datum) {
        this->flags.minus(datum, logic::invalid_datum, 4);
        return this->flags.zf != 0;
    }

    std::uint32_t model_tag_offset(std::uint32_t datum) {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(datum & 0xffffu, 4);
        gp[eax] = this->flags.shift(gp[eax], 4u, 4);
        return gp[eax];
    }

    std::uint32_t model_section_offset(std::uint32_t meta) {
        auto &gp = this->gp;
        gp[eax] = this->flags.right(meta, 9u, 4, false);
        gp[eax] = this->flags.logic(gp[eax] & logic::section_index_mask, 4);
        gp[eax] = this->flags.product(gp[eax], logic::model_section_stride);
        return gp[eax];
    }

    bool test_instanced_bit(std::uint32_t entry_flags) {
        auto &gp = this->gp;
        gp[edx] = this->flags.right(entry_flags, 0xcu, 4, false);
        this->flags.logic((gp[edx] & 0xffu) & 1u, 1);
        return !this->flags.zf;
    }

    std::uint32_t bsp_cluster_offset(std::uint32_t meta) {
        auto &gp = this->gp;
        gp[eax] = this->flags.right(meta, 9u, 4, false);
        gp[eax] = this->flags.logic(gp[eax] & logic::section_index_mask, 4);
        gp[eax] = this->flags.product(gp[eax], logic::bsp_cluster_stride);
        return gp[eax];
    }

    std::uint32_t bsp_instance_offset(std::uint32_t meta) {
        auto &gp = this->gp;
        gp[ecx] = this->flags.right(meta, 0x12u, 4, false);
        gp[ecx] = this->flags.logic(gp[ecx] & logic::instance_index_mask, 4);
        gp[ecx] = this->flags.product(gp[ecx], logic::bsp_instance_stride);
        return gp[ecx];
    }

    std::uint32_t bsp_instance_def_offset(std::uint32_t def_idx) {
        this->gp[ecx] = this->flags.product(def_idx, logic::bsp_instance_def_stride);
        return this->gp[ecx];
    }

    bool test_non_null(std::uint32_t ptr) {
        this->flags.logic(ptr & ptr, 4);
        return !this->flags.zf;
    }

    bool cmp_byte_ff(std::uint32_t b) {
        this->flags.minus(b & 0xffu, 0xffu, 1);
        return this->flags.zf != 0;
    }

    std::uint32_t init_part_index() {
        this->gp[esi] = this->flags.logic(0u, 4);
        return 0u;
    }

    bool test_positive(std::uint32_t count) {
        this->flags.logic(count & count, 4);
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }

    bool call_part_filter(std::uint32_t shader_idx, std::uint32_t pidx, std::uint32_t entry_idx) {
        auto &gp = this->gp;
        this->push(0x44e04u, shader_idx);
        this->push(0x44e05u, pidx);
        gp[eax] = gp[esp] + 0x2cu;
        gp[ecx] = entry_idx;
        auto child = [&](State &v) { dispatch(v, logic::part_filter_target, 0x44e0cu, false); };
        this->call(0x44e0cu, 0x44e11u, logic::part_filter_target, child);
        this->flags.logic((gp[eax] & 0xffu) & (gp[eax] & 0xffu), 1);
        return !this->flags.zf;
    }

    bool test_force_sort(std::uint32_t force_byte) {
        this->flags.logic((force_byte & 0xffu) & (force_byte & 0xffu), 1);
        return !this->flags.zf;
    }

    bool test_entry_ah_sign(std::uint32_t flags_dw) {
        const std::uint32_t ah = (flags_dw >> 8) & 0xffu;
        this->flags.logic(ah & ah, 1);
        return this->flags.sf != 0;
    }

    std::uint32_t force_sort_invalid() {
        this->gp[eax] = this->flags.logic(this->gp[eax] | logic::invalid_datum, 4);
        return this->gp[eax];
    }

    void push_submit_arg4(std::uint32_t arg4) { this->push(0x44e35u, arg4); }

    void prepare_submit_middle(std::uint32_t arg2, std::uint32_t arg3, std::uint32_t submit_sort) {
        auto &gp = this->gp;
        this->flags.minus(arg2, logic::special_render_layer, 4);
        set_low_byte(gp[ecx], !this->flags.zf ? 1u : 0u);
        this->push(0x44e3eu, arg3);
        gp[edx] = gp[esp] + 0x2cu;
        this->push(0x44e43u, gp[ecx]);
        this->push(0x44e44u, submit_sort);
    }

    void call_part_submit(std::uint32_t arg0_val, std::uint32_t sub_dword, std::uint32_t pidx, std::uint32_t entry_idx) {
        auto &gp = this->gp;
        this->push(0x44e49u, gp[edx]);
        this->push(0x44e4au, sub_dword);
        this->push(0x44e4bu, arg0_val);
        gp[ecx] = pidx;
        gp[edx] = entry_idx;
        auto child = [&](State &v) { dispatch(v, logic::part_submit_target, 0x44e50u, false); };
        this->call(0x44e50u, 0x44e55u, logic::part_submit_target, child);
    }

    std::uint32_t inc_part_index(std::uint32_t pidx) {
        this->gp[esi] = this->flags.increment(pidx, 4, false);
        return this->gp[esi];
    }

    bool cmp_part_lt_count(std::uint32_t pidx, std::uint32_t count) {
        this->flags.minus(pidx, count, 4);
        return this->flags.sf != this->flags.of;
    }

    std::uint32_t inc_outer_index(std::uint32_t idx) {
        this->gp[edi] = this->flags.increment(idx, 4, false);
        return this->gp[edi];
    }

    void epilogue_after_loop() {
        this->gp[esi] = this->pop(0x44e6du);
        this->gp[ebp] = this->pop(0x44e6eu);
        this->gp[ebx] = this->pop(0x44e6fu);
        epilogue_no_loop();
    }

    void epilogue_no_loop() {
        this->gp[edi] = this->pop(0x44e70u);
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::stack_frame_bytes, 4);
        this->ret(0x44e74u, 32u);
        this->publish(0x44e74u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        using enum Access;
        switch (a) {
        case arg0_pass_selector:
        case tag_instances_ptr:
        case model_sections_ptr:
        case bsp_ptr_cluster:
        case entry_packed_meta_inst:
        case entry_material_ptr:
        case arg6_fallback_b:
        case parts_count_init:
        case load_arg4_for_submit:
        case reload_parts_inner:
            gp[ecx] = v;
            break;
        case split_count_load:
        case entry_flags_load:
        case render_model_def_ptr:
        case model_parts_ptr:
        case bsp_clusters_ptr:
        case bsp_instances_ptr:
        case bsp_inst_defs_ptr:
        case arg5_fallback_a:
        case load_shader_idx_inner:
        case load_arg3_for_submit:
            gp[edx] = v;
            break;
        case arg1_layer_mask:
        case arg2_target_layer:
        case load_sub_flags_dword:
            gp[ebx] = v;
            break;
        case entry_visible_byte:
        case sub_flags_byte:
            set_low_byte(gp[ebx], v);
            break;
        case entry_packed_meta_layer:
        case sort_key_table_load:
        case entry_model_datum:
        case entry_packed_meta_model:
        case entry_packed_meta_cluster:
        case cluster_parts_ptr:
        case bsp_ptr_inst:
        case inst_parts_ptr:
        case reload_parts_ptr:
        case entry_flags_ah_check:
        case load_sort_key_inner:
        case load_arg0_for_submit:
        case parts_count_inner:
        case reload_limit_outer:
            gp[eax] = v;
            break;
        case sort_idx_byte:
        case arg7_force_sort_byte:
            set_low_byte(gp[eax], v);
            break;
        case bsp_instance_def_idx:
            gp[ecx] = logic::widen16(v);
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        logic::transparent_collection::collect(memory, *this);
    }
};

template<class State, class Reference, class Dispatch>
bool bridge(State &s, Reference reference, Dispatch dispatch) {
    return run_owner(s, 0x44c80u, 0x44e74u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Dispatch>(v, c, t, dispatch); });
}
} // namespace halo2::native_transparent_collection_detail
