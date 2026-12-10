#pragma once
// Boundary adapter for object region permutation setter, BC440
// (native_tu15_object_set_region_permutation_systems.hpp).
// ABI: [ESP+4] = object_handle, [ESP+8] = region_name, [ESP+0xC] = perm_name -> RET 12.
// HALO2_REFERENCE_OBJECT_SET_REGION_PERMUTATION=1 restores the translated body.
// HALO2_VERIFY_OBJECT_SET_REGION_PERMUTATION=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/objects/native_tu15_object_set_region_permutation_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>

namespace halo2::native_object_set_region_permutation_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_object_set_region_permutation;
using Access = logic::object_set_region_permutation::Access;
using Outcome = logic::object_set_region_permutation::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_OBJECT_SET_REGION_PERMUTATION"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_OBJECT_SET_REGION_PERMUTATION"); return v; }
enum Branch : unsigned {
    no_model_tag,
    no_regions,
    updated_no_scenery_reset,
    updated_with_scenery_reset,
    skipped_regions_only,
    branch_count,
};
static_assert(unsigned(Outcome::skipped_regions_only) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Object set region permutation"}; return v; }

inline constexpr std::uint32_t sites[]{
    0xbc443u, // arg_object_handle_read
    0xbc447u, // obj_table_ptr_read
    0xbc44du, // obj_table_data_read
    0xbc450u, // tag_instances_read
    0xbc461u, // local_header_ptr_write
    0xbc466u, // header_object_ptr_read
    0xbc469u, // object_def_datum_read
    0xbc474u, // object_def_ptr_read
    0xbc478u, // model_tag_datum_read
    0xbc47eu, // local_object_def_write
    0xbc48bu, // arg_region_name_read
    0xbc494u, // region_block_size_read
    0xbc49bu, // region_block_offset_read
    0xbc4a2u, // local_target_region_write
    0xbc4adu, // local_header_ptr_read
    0xbc4c4u, // local_perm_bytes_ptr_write
    0xbc4ccu, // copy_old_perms_dword_read
    0xbc4ccu, // copy_old_perms_dword_write
    0xbc4d3u, // copy_old_perms_byte_read
    0xbc4d3u, // copy_old_perms_byte_write
    0xbc4d5u, // header_type_read
    0xbc4dbu, // object_parent_check_read
    0xbc4e2u, // object_anim_flags_read
    0xbc4ebu, // arg_handle_anim_reset_read
    0xbc4fau, // loop_perm_bytes_init_read
    0xbc502u, // local_target_region_read
    0xbc508u, // arg_region_name_check_read
    0xbc510u, // local_object_def_read
    0xbc514u, // arg_perm_name_read
    0xbc518u, // loop_model_tag_read
    0xbc52bu, // write_perm_bytes_ptr_read
    0xbc52fu, // region_perm_write
    0xbc532u, // region_state_m2_write
    0xbc536u, // region_state_m1_write
    0xbc53au, // region_state_0_write
    0xbc53du, // region_state_p2_write
    0xbc54cu, // arg_handle_finalize_read
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::arg_handle_finalize_read) + 1u);

template<class State, class Route, class FindRegion, class FindPerm> struct Adapter : Port<State> {
    Route route;
    FindRegion find_region;
    FindPerm find_perm;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route r, FindRegion fr, FindPerm fp)
        : Port<State>(s, c, t, {}), route(r), find_region(fr), find_perm(fp) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[esp] + off; }
    std::uint32_t eax_reg() const { return this->gp[eax]; }
    std::uint32_t esi_reg() const { return this->gp[esi]; }
    std::uint32_t edi_reg() const { return this->gp[edi]; }

    void sub_esp() {
        this->gp[esp] = this->flags.minus(this->gp[esp], logic::stack_frame_bytes, 4);
    }

    std::uint32_t compute_header_ptr(std::uint32_t handle, std::uint32_t obj_data) {
        std::uint32_t idx = this->flags.logic(handle & logic::handle_index_mask, 4);
        idx = idx + idx * 2u;
        this->gp[eax] = obj_data + idx * 4u;
        return this->gp[eax];
    }

    void push_ebp() { this->push(0xbc465u, this->gp[ebp]); }

    std::uint32_t tag_entry_offset(std::uint32_t datum) {
        std::uint32_t idx = this->flags.logic(datum & logic::handle_index_mask, 4);
        idx = this->flags.shift(idx, logic::tag_entry_shift, 4);
        this->gp[eax] = idx;
        return idx;
    }

    bool is_invalid_datum(std::uint32_t val) {
        this->flags.minus(val, logic::invalid_datum, 4);
        return this->flags.zf;
    }

    void push_saved_regs() {
        this->push(0xbc488u, this->gp[ebx]);
        this->push(0xbc489u, this->gp[esi]);
        this->push(0xbc48au, this->gp[edi]);
    }

    void call_find_region() {
        this->call(0xbc48fu, 0xbc494u, 0x170030u, find_region);
    }

    void mul_div10_magic(std::uint16_t raw_size) {
        const std::int32_t signed_size = std::int32_t(std::bit_cast<std::int16_t>(raw_size));
        this->gp[eax] = logic::div10_magic;
        const std::int64_t prod = std::int64_t(std::bit_cast<std::int32_t>(this->gp[eax])) * std::int64_t(signed_size);
        this->gp[eax] = std::uint32_t(prod);
        this->gp[edx] = std::uint32_t(std::uint64_t(prod) >> 32u);
        this->flags.cf = this->flags.of = (prod != std::int64_t(std::bit_cast<std::int32_t>(this->gp[eax])));
    }

    std::uint32_t finish_region_count_and_src(std::uint32_t obj_ptr, std::uint16_t raw_off) {
        const std::uint32_t hi = this->flags.right(this->gp[edx], 2u, 4, true);
        this->gp[edx] = hi;
        std::uint32_t cnt = this->flags.right(hi, 0x1fu, 4, false);
        cnt = this->flags.plus(cnt, hi, 4);
        this->gp[ebx] = cnt;
        const std::uint32_t off = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(raw_off)));
        this->gp[esi] = this->flags.plus(off, obj_ptr, 4);
        return cnt;
    }

    std::uint32_t prepare_copy_dwords(std::uint32_t region_count) {
        this->gp[ecx] = region_count;
        this->gp[edx] = region_count;
        this->gp[ecx] = this->flags.right(region_count, 2u, 4, false);
        return this->gp[ecx];
    }

    void init_copy_dst() { this->gp[edi] = this->gp[esp] + 0x20u; }

    void step_copy_dword() {
        const std::uint32_t delta = (this->s.other_flags & 1024u) ? 0xfffffffcu : 4u;
        this->gp[esi] += delta;
        this->gp[edi] += delta;
        --this->gp[ecx];
    }

    std::uint32_t prepare_copy_bytes() {
        this->gp[ecx] = this->flags.logic(this->gp[edx] & 3u, 4);
        return this->gp[ecx];
    }

    void step_copy_byte() {
        const std::uint32_t delta = (this->s.other_flags & 1024u) ? 0xffffffffu : 1u;
        this->gp[esi] += delta;
        this->gp[edi] += delta;
        --this->gp[ecx];
    }

    bool is_scenery_type(std::uint8_t t) {
        this->flags.minus(t, logic::scenery_object_type, 1);
        return this->flags.zf;
    }

    bool is_invalid16(std::uint16_t v) {
        this->flags.minus(v, logic::invalid_datum & 0xffffu, 2);
        return this->flags.zf;
    }

    bool needs_scenery_anim_reset(std::uint8_t f) {
        this->flags.logic(f & logic::anim_skip_flag_mask, 1);
        return this->flags.zf;
    }

    void call_scenery_anim_reset(std::uint32_t target) {
        this->call_routed(route, 0xbc4efu, 0xbc4f4u, target);
    }

    bool begin_region_loop(std::uint32_t region_count) {
        this->gp[ebp] = this->flags.logic(this->gp[ebp] ^ this->gp[ebp], 4);
        this->flags.logic(region_count & region_count, 4);
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }

    std::uint32_t init_damage_ptr(std::uint32_t perm_base, std::uint32_t region_count) {
        this->gp[esi] = perm_base + region_count * 2u + 2u;
        return this->gp[esi];
    }

    bool region_index_matches(std::uint32_t idx, std::uint32_t target_region) {
        this->flags.minus(idx, target_region, 4);
        return this->flags.zf;
    }

    bool is_zero_dword(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return this->flags.zf;
    }

    void call_find_permutation(std::uint32_t region_idx) {
        this->gp[ecx] = region_idx;
        this->call(0xbc51du, 0xbc522u, 0x170080u, find_perm);
    }

    bool advance_region_loop(std::uint32_t &idx, std::uint32_t &dmg_ptr, std::uint32_t region_count) {
        idx = this->flags.increment(idx, 4, false);
        this->gp[ebp] = idx;
        dmg_ptr = this->flags.plus(dmg_ptr, logic::region_damage_stride, 4);
        this->gp[esi] = dmg_ptr;
        this->flags.minus(idx, region_count, 4);
        return this->flags.sf != this->flags.of;
    }

    void call_finalize_notifications(std::uint32_t handle, std::uint32_t update_target, std::uint32_t notify_target) {
        this->gp[eax] = handle;
        this->call_routed(route, 0xbc552u, 0xbc557u, update_target);
        this->push(0xbc557u, this->gp[esi]);
        this->gp[eax] = this->gp[esp] + 0x24u;
        this->call_routed(route, 0xbc55cu, 0xbc561u, notify_target);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == arg_object_handle_read || a == object_def_datum_read || a == object_def_ptr_read
            || a == local_header_ptr_read || a == arg_handle_anim_reset_read || a == arg_region_name_check_read)
            this->gp[eax] = value;
        else if (a == obj_table_ptr_read || a == tag_instances_read || a == model_tag_datum_read
            || a == loop_perm_bytes_init_read || a == write_perm_bytes_ptr_read)
            this->gp[ecx] = value;
        else if (a == obj_table_data_read || a == local_object_def_read || a == loop_model_tag_read)
            this->gp[edx] = value;
        else if (a == header_object_ptr_read) this->gp[ebp] = value;
        else if (a == arg_region_name_read || a == arg_perm_name_read) this->gp[edi] = value;
        else if (a == region_block_size_read)
            this->gp[ecx] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(value))));
        else if (a == region_block_offset_read)
            this->gp[esi] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(value))));
        else if (a == arg_handle_finalize_read) this->gp[esi] = value;
    }

    void finish(bool pop_saved) {
        if (pop_saved) {
            this->gp[edi] = this->pop(0xbc561u);
            this->gp[esi] = this->pop(0xbc562u);
            this->gp[ebx] = this->pop(0xbc563u);
        }
        this->gp[ebp] = this->pop(0xbc564u);
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::stack_frame_bytes, 4);
        this->ret(0xbc568u, logic::ret_pop_bytes);
        this->publish(0xbc568u);
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::object_set_region_permutation::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route, class FindRegion, class FindPerm>
bool bridge(State &s, Reference reference, Route route, FindRegion find_region, FindPerm find_perm) {
    return run_owner(s, 0xbc440u, 0xbc568u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route, FindRegion, FindPerm>(v, c, t, route, find_region, find_perm);
        });
}
} // namespace halo2::native_object_set_region_permutation_detail
