#pragma once
// Boundary adapter for scenario light instance creator, C2550
// (native_tu15_scenario_light_create_systems.hpp).
// ABI: EAX = light_tag_datum, [ESP+4] = placement_index, [ESP+8] = override_flag,
// [ESP+12] = placement_ptr (RET 12); returns light_datum in EAX.
// HALO2_REFERENCE_SCENARIO_LIGHT_CREATE=1 restores the translated body.
// HALO2_VERIFY_SCENARIO_LIGHT_CREATE=1 records the native run and replays
// the unmodified translated body against it.
#include "pstencil/native_tu15_scenario_light_create_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"
#include <bit>

namespace halo2::native_scenario_light_create_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
using native_tu15_leaves::ordered_mul_ss;
using native_world_leaves_detail::ordered_add_ss;
namespace logic = halo2::native_scenario_light_create;
using Access = logic::scenario_light_create::Access;
using Outcome = logic::scenario_light_create::Outcome;
using Kept = logic::scenario_light_create::Kept;

inline void set_low_word(std::uint32_t &reg, std::uint32_t value) {
    reg = (reg & 0xffff0000u) | (value & 0xffffu);
}

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SCENARIO_LIGHT_CREATE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SCENARIO_LIGHT_CREATE"); return v; }
enum Branch : unsigned {
    rejected_flag_bit0,
    rejected_lightmap_override_zero,
    alloc_failed_shader_valid,
    alloc_failed_allowed_by_type,
    alloc_failed_allowed_by_override,
    zero_len_frustum_nudged,
    zero_len_spherical_rx_gt_ry,
    nonzero_spherical_rx_le_ry,
    nonzero_frustum_kept_no_nudge,
    nonzero_frustum_fallback_nudged,
    created_other,
    branch_count
};
static_assert(unsigned(Outcome::created_other) == Branch::created_other);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Scenario light create"}; return v; }

inline constexpr std::uint32_t sites[]{
    0xc2556u, 0xc2560u, 0xc256fu, 0xc257au, 0xc257cu, 0xc2584u, 0xc258bu, 0xc2597u,
    0xc25a7u, 0xc25b4u, 0xc25beu, 0xc25c1u, 0xc25c8u, 0xc25e2u, 0xc25e5u, 0xc25e8u,
    0xc25ebu, 0xc25efu, 0xc25f2u, 0xc25f6u, 0xc25f9u, 0xc25fdu, 0xc2603u, 0xc2606u,
    0xc260eu, 0xc2616u, 0xc2628u, 0xc262fu, 0xc2638u, 0xc263bu, 0xc263eu, 0xc2652u,
    0xc265cu, 0xc265eu, 0xc2661u, 0xc2664u, 0xc2667u, 0xc266au, 0xc2676u, 0xc2678u,
    0xc267cu, 0xc267fu, 0xc2683u, 0xc2686u, 0xc2690u, 0xc2692u, 0xc2696u, 0xc2699u,
    0xc269du, 0xc26a0u, 0xc26a5u, 0xc26a9u, 0xc26afu, 0xc26b4u, 0xc26b9u, 0xc26bfu,
    0xc26c4u, 0xc26cdu, 0xc26d8u, 0xc26e3u, 0xc26e9u, 0xc26edu, 0xc26f1u, 0xc26f5u,
    0xc26f9u, 0xc26fdu, 0xc2706u, 0xc270cu, 0xc2718u, 0xc271du, 0xc2722u, 0xc2732u,
    0xc2740u, 0xc274du, 0xc2751u, 0xc2755u, 0xc2759u, 0xc275du, 0xc2761u, 0xc2765u,
    0xc276bu, 0xc2771u, 0xc2780u, 0xc2785u, 0xc2796u, 0xc27a2u, 0xc2848u, 0xc284eu,
    0xc2854u, 0xc27a8u, 0xc27b3u, 0xc27b7u, 0xc27c6u, 0xc27cbu, 0xc27dau, 0xc27dfu,
    0xc27e7u, 0xc27ecu, 0xc27f8u, 0xc27fcu, 0xc2804u, 0xc2809u, 0xc2812u, 0xc2817u,
    0xc281cu, 0xc2826u, 0xc282cu, 0xc282fu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::runtime_slot_write) + 1u);

template<class State, class Dispatch> struct Adapter : Port<State> {
    Dispatch &dispatch;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d)
        : Port<State>(s, c, t, {}), dispatch(d) {}

    std::uint32_t instruction(Access a, std::uint32_t) { return sites[unsigned(a)]; }
    std::uint32_t esp_offset(std::uint32_t off) const { return this->gp[esp] + off; }

    void sub_stack_frame() {
        this->gp[esp] = this->flags.minus(this->gp[esp], logic::stack_frame_size, 4);
    }

    void save_ebx_ebp(std::uint32_t tag_datum) {
        this->push(0xc255cu, this->gp[ebx]);
        this->gp[ebx] = tag_datum;
        this->push(0xc255fu, this->gp[ebp]);
    }

    std::uint32_t compute_tag_entry_offset(std::uint32_t tag_datum) {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(tag_datum & logic::datum_index_mask, 4);
        gp[eax] = this->flags.shift(gp[eax], logic::tag_entry_shift, 4);
        return gp[eax];
    }

    std::uint32_t save_esi_edi_init_allow() {
        auto &gp = this->gp;
        this->push(0xc2573u, gp[esi]);
        this->push(0xc2574u, gp[edi]);
        gp[edi] = this->flags.logic(gp[edi] | logic::invalid_datum, 4);
        set_low_byte(gp[edx], logic::def_flag_disabled_for_lightmap);
        return gp[edi];
    }

    bool test_def_flag0(std::uint32_t def_flags) {
        this->flags.logic((def_flags & 0xffu) & (this->gp[edx] & 0xffu), 1);
        return !this->flags.zf;
    }

    void set_return_invalid(std::uint32_t invalid) { this->gp[eax] = invalid; }

    void clear_allow_flag() {
        const std::uint32_t dl = this->gp[edx] & 0xffu;
        set_low_byte(this->gp[edx], this->flags.logic(dl ^ dl, 1));
    }

    bool is_dynamic_lightmap(std::uint32_t lm_type) {
        this->flags.minus(lm_type & 0xffffu, logic::lightmap_dynamic_type, 2);
        return this->flags.zf != 0;
    }

    bool is_override_nonzero(std::uint32_t ov) {
        this->flags.minus(ov & 0xffu, 0u, 1);
        return !this->flags.zf;
    }

    bool equals_u32(std::uint32_t a, std::uint32_t b) {
        this->flags.minus(a, b, 4);
        return this->flags.zf != 0;
    }

    bool test_allow_flag() {
        const std::uint32_t dl = this->gp[edx] & 0xffu;
        this->flags.logic(dl & dl, 1);
        return !this->flags.zf;
    }

    void sync_kept(Kept &kept) {
        kept = {this->gp[ebx], this->gp[ebp], this->gp[esi], this->gp[edi], this->gp[edx]};
    }

    std::uint32_t call_datum_new(Kept &kept) {
        auto child = [&](State &v) { dispatch(v, logic::datum_new_target, 0xc25adu, false); };
        this->call(0xc25adu, 0xc25b2u, logic::datum_new_target, child);
        sync_kept(kept);
        return this->gp[eax];
    }

    std::uint32_t compute_light_ptr_and_scale(std::uint32_t datum, std::uint32_t elements, std::uint32_t scale_bits) {
        auto &gp = this->gp;
        this->s.xmm[0] = _mm_set_ss(std::bit_cast<float>(scale_bits));
        gp[esi] = datum;
        gp[esi] = this->flags.logic(gp[esi] & logic::datum_index_mask, 4);
        gp[esi] = this->flags.product(gp[esi], static_cast<std::uint32_t>(sizeof(logic::LightDatumLayout)));
        gp[esi] = this->flags.plus(gp[esi], elements, 4);
        gp[ecx] = this->flags.logic(gp[ecx] ^ gp[ecx], 4);
        return gp[esi];
    }

    std::uint32_t build_flags(std::uint32_t pflags) {
        auto &gp = this->gp;
        const std::uint32_t masked = this->flags.logic(pflags & logic::placement_flag_mask, 1);
        set_low_byte(gp[ecx], masked);
        set_low_word(gp[edx], masked);
        std::uint32_t dx = this->flags.shift(gp[edx] & 0xffffu, logic::placement_flag_shift, 2);
        set_low_word(gp[edx], dx);
        dx = this->flags.logic((gp[edx] & 0xffffu) | logic::light_base_flags, 2);
        set_low_word(gp[edx], dx);
        return dx;
    }

    void set_projection_out_edi(std::uint32_t addr) { this->gp[edi] = addr; }

    void call_projection_params(Kept &kept) {
        auto child = [&](State &v) { dispatch(v, logic::projection_params_target, 0xc2633u, false); };
        this->call(0xc2633u, 0xc2638u, logic::projection_params_target, child);
        sync_kept(kept);
    }

    void call_euler_basis(std::uint32_t ez, std::uint32_t ey, std::uint32_t ex, Kept &kept) {
        this->push(0xc2641u, ez);
        this->push(0xc2642u, ey);
        this->push(0xc2643u, ex);
        this->gp[eax] = this->gp[esp] + logic::basis_arg_pre_call_offset;
        auto child = [&](State &v) { dispatch(v, logic::euler_basis_target, 0xc2648u, false); };
        this->call(0xc2648u, 0xc264du, logic::euler_basis_target, child);
        sync_kept(kept);
    }

    void set_pos_ptrs(std::uint32_t src_pos, std::uint32_t) {
        this->gp[eax] = src_pos;
        this->gp[ecx] = src_pos;
    }

    void set_dst_pos_regs(std::uint32_t dst_pos) {
        this->gp[edi] = dst_pos;
        this->gp[edx] = dst_pos;
    }

    void set_dst_fwd_regs(std::uint32_t dst_fwd) {
        this->gp[ebx] = dst_fwd;
        this->gp[edx] = dst_fwd;
    }

    void set_dst_up_reg(std::uint32_t dst_up) { this->gp[edx] = dst_up; }

    std::uint32_t sub_ss_xmm0(std::uint32_t a, std::uint32_t b) {
        this->s.xmm[0] = _mm_set_ss(std::bit_cast<float>(a));
        this->s.xmm[0] = _mm_sub_ss(this->s.xmm[0], _mm_set_ss(std::bit_cast<float>(b)));
        return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[0]));
    }

    void set_normalize_arg_eax(std::uint32_t addr) { this->gp[eax] = addr; }

    void call_normalize_vector(Kept &kept) {
        auto child = [&](State &v) { dispatch(v, logic::normalize_vector_target, 0xc26d3u, false); };
        this->call(0xc26d3u, 0xc26d8u, logic::normalize_vector_target, child);
        sync_kept(kept);
    }

    bool compare_length_nonzero(std::uint32_t zero_bits) {
        this->flags.scalar_compare(this->s.xmm[0], _mm_set_ss(std::bit_cast<float>(zero_bits)), true);
        const std::uint32_t ah = (this->flags.bits() | 2u) & 0xffu;
        this->gp[eax] = (this->gp[eax] & 0xffff00ffu) | (ah << 8u);
        this->flags.logic(ah & logic::lahf_zf_pf_mask, 1);
        return this->flags.pf != 0;
    }

    bool test_proj_type_nonzero(std::uint32_t proj_type) {
        const std::uint32_t ax = proj_type & 0xffffu;
        this->flags.logic(ax & ax, 2);
        return !this->flags.zf;
    }

    void load_dir_yz(std::uint32_t dy, std::uint32_t dz) {
        this->s.xmm[2] = _mm_set_ss(std::bit_cast<float>(dy));
        this->s.xmm[1] = _mm_set_ss(std::bit_cast<float>(dz));
    }

    void load_dir_x(std::uint32_t dx) {
        this->s.xmm[3] = _mm_set_ss(std::bit_cast<float>(dx));
    }

    void load_dir_xyz(std::uint32_t dx, std::uint32_t dy, std::uint32_t dz) {
        this->s.xmm[1] = _mm_set_ss(std::bit_cast<float>(dz));
        this->s.xmm[2] = _mm_set_ss(std::bit_cast<float>(dy));
        this->s.xmm[3] = _mm_set_ss(std::bit_cast<float>(dx));
    }

    void dot1_zy(std::uint32_t fz, std::uint32_t fy, std::uint32_t fx) {
        this->s.xmm[0] = _mm_set_ss(std::bit_cast<float>(fz));
        this->s.xmm[3] = _mm_set_ss(std::bit_cast<float>(fy));
        this->s.xmm[4] = _mm_set_ss(std::bit_cast<float>(fx));
        this->s.xmm[0] = ordered_mul_ss(this->s.xmm[0], this->s.xmm[1]);
        this->s.xmm[3] = ordered_mul_ss(this->s.xmm[3], this->s.xmm[2]);
        this->s.xmm[0] = ordered_add_ss(this->s.xmm[0], this->s.xmm[3]);
    }

    void dot1_x(std::uint32_t dx) {
        this->s.xmm[3] = _mm_set_ss(std::bit_cast<float>(dx));
        this->s.xmm[4] = ordered_mul_ss(this->s.xmm[4], this->s.xmm[3]);
        this->s.xmm[0] = ordered_add_ss(this->s.xmm[0], this->s.xmm[4]);
    }

    bool dot_below_threshold(std::uint32_t thresh_bits) {
        this->s.xmm[4] = _mm_set_ss(std::bit_cast<float>(thresh_bits));
        this->flags.scalar_compare(this->s.xmm[4], this->s.xmm[0], false);
        return !this->flags.cf && !this->flags.zf;
    }

    void dot2_zy(std::uint32_t fz, std::uint32_t fy) {
        this->s.xmm[0] = _mm_set_ss(std::bit_cast<float>(fz));
        this->s.xmm[4] = _mm_set_ss(std::bit_cast<float>(fy));
        this->s.xmm[0] = ordered_mul_ss(this->s.xmm[0], this->s.xmm[1]);
        this->s.xmm[4] = ordered_mul_ss(this->s.xmm[4], this->s.xmm[2]);
        this->s.xmm[0] = ordered_add_ss(this->s.xmm[0], this->s.xmm[4]);
    }

    void dot2_x_and_scale(std::uint32_t fx, std::uint32_t far_bits) {
        this->s.xmm[4] = _mm_set_ss(std::bit_cast<float>(fx));
        this->s.xmm[4] = ordered_mul_ss(this->s.xmm[4], this->s.xmm[3]);
        this->s.xmm[0] = ordered_add_ss(this->s.xmm[0], this->s.xmm[4]);
        this->s.xmm[0] = ordered_mul_ss(this->s.xmm[0], _mm_set_ss(std::bit_cast<float>(far_bits)));
    }

    bool select_max_radius(std::uint32_t rx_bits, std::uint32_t ry_bits) {
        this->s.xmm[0] = _mm_set_ss(std::bit_cast<float>(rx_bits));
        this->s.xmm[4] = _mm_set_ss(std::bit_cast<float>(ry_bits));
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[4], false);
        if (!this->flags.cf && !this->flags.zf) return true;
        this->s.xmm[0] = this->s.xmm[4];
        return false;
    }

    std::uint32_t center_lane(unsigned dir_xmm, std::uint32_t pos_bits) {
        this->s.xmm[4] = this->s.xmm[dir_xmm];
        this->s.xmm[4] = ordered_mul_ss(this->s.xmm[4], this->s.xmm[0]);
        this->s.xmm[4] = ordered_add_ss(this->s.xmm[4], _mm_set_ss(std::bit_cast<float>(pos_bits)));
        return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[4]));
    }

    bool should_nudge_position(std::uint32_t flags_byte) {
        this->flags.logic((flags_byte & 0xffu) & logic::def_nudge_skip_mask, 1);
        return this->flags.zf != 0;
    }

    void load_nudge_const(std::uint32_t nudge_bits) {
        this->s.xmm[0] = _mm_set_ss(std::bit_cast<float>(nudge_bits));
    }

    std::uint32_t nudge_lane(unsigned dir_xmm, std::uint32_t pos_bits) {
        this->s.xmm[dir_xmm] = ordered_mul_ss(this->s.xmm[dir_xmm], this->s.xmm[0]);
        this->s.xmm[dir_xmm] = ordered_add_ss(this->s.xmm[dir_xmm], _mm_set_ss(std::bit_cast<float>(pos_bits)));
        return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[dir_xmm]));
    }

    void call_register_light(std::uint32_t datum, Kept &kept) {
        this->push(0xc2820u, datum);
        auto child = [&](State &v) { dispatch(v, logic::register_light_target, 0xc2821u, false); };
        this->call(0xc2821u, 0xc2826u, logic::register_light_target, child);
        sync_kept(kept);
    }

    std::uint32_t decrement_time(std::uint32_t t) {
        this->gp[eax] = this->flags.increment(t, 4, true);
        return this->gp[eax];
    }

    void set_return_datum(std::uint32_t datum) { this->gp[eax] = datum; }

    void epilogue() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0xc283bu);
        gp[esi] = this->pop(0xc283cu);
        gp[ebp] = this->pop(0xc283du);
        gp[ebx] = this->pop(0xc283eu);
        gp[esp] = this->flags.plus(gp[esp], logic::stack_frame_size, 4);
        this->ret(0xc2845u, 12u);
        this->publish(0xc2845u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        using enum Access;
        switch (a) {
        case tag_instances_ptr:
        case light_def_ptr:
        case light_elements_ptr:
        case euler_y_read:
        case pos_z_read:
        case fwd_x_read:
        case fwd_y_read:
        case fwd_z_read:
        case up_x_read:
        case up_y_read:
        case up_z_read:
        case zfb_fwd_y_read:
        case dfb_fwd_x_read:
        case dfb_fwd_z_read:
            gp[ecx] = v;
            break;
        case placement_ptr_arg:
            gp[ebp] = v;
            break;
        case light_array_ptr:
        case placement_idx_arg:
        case euler_x_read:
        case zfb_fwd_x_read:
        case zfb_fwd_z_read:
        case dfb_fwd_y_read:
        case local_def_reload:
            gp[edx] = v;
            break;
        case placement_flags_read:
            set_low_byte(gp[ecx], v);
            break;
        case euler_z_read:
        case proj_type_read:
        case light_time_read:
            gp[eax] = v;
            break;
        case pos_x_read:
        case pos_y_read:
            gp[ebx] = v;
            break;
        case local_datum_reload:
            gp[edi] = v;
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::scenario_light_create::create(memory, *this, this->gp[eax]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Dispatch>
bool bridge(State &s, Reference reference, Dispatch dispatch) {
    return run_owner(s, 0xc2550u, 0xc2845u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Dispatch>(v, c, t, dispatch); });
}
} // namespace halo2::native_scenario_light_create_detail
