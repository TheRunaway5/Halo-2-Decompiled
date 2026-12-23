#pragma once
// Boundary adapter for Havok capsule/sphere contact collector, 185190
// (native_tu15_physics_capsule_sweep_systems.hpp).
// ECX = collector, stack arg [ESP+4] = hit info (RET 4).
// Direct children: 14CE30 (RET 4), 184C50 (RET 0), 186C10 (RET 0).
// Dispatched children: virtual vtable+0x14 calls (RET 0), 1F66D0 (RET 0),
// 185A00 (RET 8), 1D7530 (RET 0), 1D75B0 (RET 0).
// HALO2_REFERENCE_PHYSICS_CAPSULE_SWEEP=1 restores the translated body.
// HALO2_VERIFY_PHYSICS_CAPSULE_SWEEP=1 verifies native execution against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_frame_pair_cache.hpp"
#include "physics/runtime/native_tu15_frame_contact_material.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/native_tu15_physics_capsule_sweep_systems.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"
#include <iterator>

namespace halo2::native_physics_capsule_sweep_detail {

using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
using native_tu15_leaves::ordered_mul_ss;
using native_world_leaves_detail::ordered_add_ss;
namespace logic = halo2::native_physics_capsule_sweep;
namespace fp_math = halo2::physics_step_detail;
using Access = logic::Access;
using Kept = logic::Kept;

inline bool reference_mode() {
    static const bool value = flag("HALO2_REFERENCE_PHYSICS_CAPSULE_SWEEP");
    return value;
}
inline bool verify_mode() {
    static const bool value = flag("HALO2_VERIFY_PHYSICS_CAPSULE_SWEEP");
    return value;
}

enum Branch : unsigned {
    parent_chain_walked,
    not_body_type,
    null_entity,
    prop_2001_found,
    prop_2001_missing,
    filter_rejected,
    filter_passed,
    sphere_not_4,
    ignored_object,
    slot_adjusted,
    slot_negative_rejected,
    slot_oob_rejected,
    not_closer,
    bsp_zero_key,
    bsp_surf_material,
    bsp_front,
    bsp_back,
    inst_front,
    inst_back,
    bsp_back_rejected,
    dyn_with_entity,
    dyn_no_entity,
    normal_z_rejected,
    hit_published,
    branch_count,
};

inline std::atomic<std::uint64_t> &coverage() {
    static std::atomic<std::uint64_t> value{0};
    return value;
}
inline VerifySummary &summary() {
    static VerifySummary value{"Physics capsule sweep"};
    return value;
}

inline constexpr std::uint32_t sites[]{
    0x185193u, 0x185198u, 0x18519du, 0x1851a4u, 0x1851a7u, 0x1851abu, 0x1851b7u, 0x1851beu,
    0x1851cau, 0x1851d5u, 0x1851dfu, 0x1851e4u, 0x1852c3u, 0x185200u, 0x18520cu, 0x18520eu,
    0x185210u, 0x185218u, 0x18521au, 0x185221u, 0x18523cu, 0x18523fu, 0x18524eu, 0x185252u,
    0x185254u, 0x185256u, 0x185262u, 0x185272u, 0x185276u, 0x18527bu, 0x185280u, 0x185288u,
    0x18528au, 0x185292u, 0x185294u, 0x1852afu, 0x1852b2u, 0x1852b4u, 0x1852ccu, 0x1852dcu,
    0x1852e2u, 0x1852e7u, 0x1852ecu, 0x1852f2u, 0x1852f7u, 0x1852fdu, 0x185301u, 0x185305u,
    0x18530au, 0x18530eu, 0x185314u, 0x185319u, 0x18531fu, 0x185324u, 0x185327u, 0x18532du,
    0x185336u, 0x18533fu, 0x185345u, 0x185351u, 0x185353u, 0x185358u, 0x18535du, 0x185361u,
    0x185365u, 0x185371u, 0x185373u, 0x185378u, 0x18539fu, 0x1853a8u, 0x1853aeu, 0x1853b8u,
    0x1853beu, 0x1853c4u, 0x1853d5u, 0x1853dbu, 0x1853e1u, 0x1853e7u, 0x1853ecu, 0x1853f1u,
    0x185402u, 0x185412u, 0x18541fu, 0x185430u, 0x185439u, 0x185446u, 0x18544fu, 0x185458u,
    0x185469u, 0x18546du, 0x185473u, 0x185479u, 0x185483u, 0x185488u, 0x18548eu, 0x185498u,
    0x18549eu, 0x1854b4u, 0x1854c1u, 0x1854c4u, 0x1854ccu, 0x1854d0u, 0x1854d2u, 0x1854d6u,
    0x1854d9u, 0x1854e1u, 0x1854e6u, 0x1854e9u, 0x1854fau, 0x185500u, 0x185503u, 0x185510u,
    0x185513u, 0x185517u, 0x18551bu, 0x185521u, 0x185527u, 0x18552du, 0x185537u, 0x18553du,
    0x185547u, 0x18554du, 0x185556u, 0x185559u, 0x185561u, 0x185565u, 0x185567u, 0x18556bu,
    0x18556eu, 0x185573u, 0x185583u, 0x185586u, 0x185589u, 0x18558eu, 0x18561du, 0x185623u,
    0x18562au, 0x185631u, 0x185635u, 0x185659u, 0x185662u, 0x185596u, 0x18559au, 0x18559fu,
    0x1855a5u, 0x1855a8u, 0x1855acu, 0x1855b3u, 0x1855b7u, 0x1855b9u, 0x1855bdu, 0x1855c0u,
    0x1855c4u, 0x1855c7u, 0x1855cau, 0x1855cfu, 0x1855d4u, 0x1855dbu, 0x1855ddu, 0x1855e1u,
    0x1855e6u, 0x1855ecu, 0x1855f1u, 0x1855f4u, 0x1855fau, 0x1855fdu, 0x185601u, 0x185604u,
    0x185608u,
};
static_assert(std::size(sites) == unsigned(Access::count));

inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(fp_math::f(bits)); }
inline std::uint32_t sx16(std::uint32_t v) { return std::uint32_t(std::int32_t(std::int16_t(v))); }

template<class State, class Dispatch, class Direct>
struct Adapter : Port<State> {
    Dispatch &dispatch;
    Direct &direct;

    Adapter(State &state, std::uint32_t *cursor, Trace<State> *trace, Dispatch &disp, Direct &dir)
        : Port<State>(state, cursor, trace, {}), dispatch(disp), direct(dir) {}

    std::uint32_t instruction(Access access, std::uint32_t) const { return sites[unsigned(access)]; }

    void loaded(Access access, std::uint32_t, std::uint32_t value) {
        auto &gp = this->gp;
        using enum Access;
        switch (access) {
        case arg_hit_info:
        case root_entity:
        case walk_parent_2:
        case filter_shape_ptr:
        case filter_key_3:
        case vcall2_vtable:
        case collector_ignore_obj:
        case sphere_parent:
        case adj_target_shape:
        case adj_parent_1:
        case adj_parent_2:
        case adj_parent_offset:
        case collector_max_slots:
        case sphere_sub_shape:
        case arg_hit_info_2:
        case collector_out_1:
        case bsp_shape_key:
        case collector_out_inst:
        case reload_inst_ny:
        case bsp_coll_global:
        case collector_out_pub2:
        case reload_pos_x:
        case reload_pos_y:
        case reload_pos_z:
        case collector_out_pub5:
        case reload_mat_b_pub: gp[eax] = value; break;
        case hit_target_cd:
        case bsp_shape_ptr:
        case reload_bsp_shape: gp[ebx] = value; break;
        case target_parent_1:
        case reload_sphere_cd_1:
        case sphere_slot_idx: gp[edi] = value; break;
        case hit_sphere_cd:
        case walk_parent_1:
        case root_type:
        case vcall1_shape:
        case filter_key_1:
        case vcall2_shape:
        case sphere_parent_shape:
        case sphere_shape_ptr:
        case vcall4_shape:
        case bsp_surfaces_ptr:
        case collector_out_bsp2:
        case reload_bsp_nx:
        case reload_bsp_nz:
        case collector_out_dyn:
        case reload_target_cd_dyn:
        case dyn_target_shape:
        case arg_hit_info_3:
        case hit_normal_x_pub:
        case reload_mat_a_pub: gp[ecx] = value; break;
        case entity_prop_count:
        case vcall1_vtable:
        case filter_key_2:
        case vcall3_vtable:
        case adj_target_key:
        case vcall4_vtable:
        case inst_bsp_global:
        case inst_surfaces_ptr:
        case reload_inst_nx:
        case reload_inst_nz:
        case collector_out_bsp1:
        case collector_out_bsp3:
        case reload_bsp_ny:
        case collector_out_1f6:
        case collector_out_pub1:
        case collector_out_pub3:
        case collector_out_pub4:
        case collector_out_pub6: gp[edx] = value; break;
        case entity_props_ptr:
        case prop_value_load:
        case reload_sphere_cd_2:
        case dyn_body_entity: gp[esi] = value; break;
        case inst_def_idx:
        case bsp_surf_mat_idx: gp[eax] = sx16(value); break;
        case inst_plane_idx:
        case bsp_plane_idx: gp[edx] = sx16(value); break;
        case load_1f66d0_word: gp[eax] = (gp[eax] & 0xffff0000u) | (value & 0xffffu); break;
        case load_accept_check: set_low_byte(gp[eax], value); break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t slot(std::uint32_t offset) const { return this->gp[esp] + offset; }
    std::uint32_t xmm_bits(unsigned reg) const { return fp_math::u(_mm_cvtss_f32(this->s.xmm[reg])); }

    void refresh(Kept &kept) {
        auto &gp = this->gp;
        kept.target_cd = gp[ebx];
        kept.collector = gp[ebp];
        kept.object_handle = gp[esi];
        kept.slot_or_parent = gp[edi];
    }

    std::uint32_t vcall(std::uint32_t pc, std::uint32_t target, Kept &kept) {
        auto route = [&](State &v, std::uint32_t t, std::uint32_t site) { dispatch(v, t, site); };
        const bool typed =
            (pc == 0x185256u && native_frame_pair_cache::shape_type<0x185256u>(*this, target)) ||
            (pc == 0x185365u && native_frame_pair_cache::shape_type<0x185365u>(*this, target));
        if (!typed) this->call_routed(route, pc, pc + 3u, target);
        refresh(kept);
        return this->gp[eax];
    }

    void open_frame() { this->gp[esp] = this->flags.minus(this->gp[esp], 0x44u, 4); }
    void save_ebx() { this->push(0x185197u, this->gp[ebx]); }
    void save_ebp_edi() {
        this->push(0x18519bu, this->gp[ebp]);
        this->push(0x18519cu, this->gp[edi]);
    }

    bool test_parent_and_set_collector(std::uint32_t parent, std::uint32_t collector) {
        this->flags.logic(parent & parent, 4);
        this->gp[ebp] = collector;
        return !this->flags.zf;
    }

    std::uint32_t init_root(std::uint32_t target_cd) { return this->gp[eax] = target_cd; }
    std::uint32_t begin_walk1(std::uint32_t parent) {
        this->reached(parent_chain_walked);
        return this->gp[ecx] = parent;
    }
    std::uint32_t step_walk1_set_root(std::uint32_t cur) { return this->gp[eax] = cur; }
    bool nonzero_ptr(std::uint32_t p) { this->flags.logic(p & p, 4); return !this->flags.zf; }

    bool root_is_body(std::uint32_t t) {
        this->flags.minus(t, 1u, 4);
        if (!this->flags.zf) { this->reached(not_body_type); return false; }
        return true;
    }

    bool entity_nonzero(std::uint32_t e) {
        this->flags.logic(e & e, 4);
        if (this->flags.zf) { this->reached(null_entity); return false; }
        return true;
    }

    void save_esi_and_test_props(std::uint32_t pcount) {
        this->gp[ecx] = this->flags.logic(0u, 4);
        this->flags.logic(pcount & pcount, 4);
        this->push(0x1851dcu, this->gp[esi]);
    }

    bool has_properties() const { return !this->flags.zf && (this->flags.sf == this->flags.of); }
    std::uint32_t init_prop_scan(std::uint32_t base) { return this->gp[eax] = base; }

    bool is_object_property(std::uint32_t key) {
        this->flags.minus(key, logic::property_key_object, 4);
        if (this->flags.zf) { this->reached(prop_2001_found); return true; }
        return false;
    }

    bool advance_prop_scan(std::uint32_t &idx, std::uint32_t &ptr, std::uint32_t count) {
        auto &gp = this->gp;
        idx = gp[ecx] = this->flags.increment(idx, 4, false);
        ptr = gp[eax] = this->flags.plus(ptr, 8u, 4);
        this->flags.minus(idx, count, 4);
        return this->flags.sf != this->flags.of;
    }

    std::uint32_t clear_object_handle() {
        this->reached(prop_2001_missing);
        return this->gp[esi] = this->flags.logic(0u, 4);
    }

    bool test_parent2(std::uint32_t p) { this->flags.logic(p & p, 4); return !this->flags.zf; }
    std::uint32_t begin_walk2(std::uint32_t p) { return this->gp[eax] = p; }
    bool object_not_none(std::uint32_t obj) { this->flags.minus(obj, logic::none, 4); return !this->flags.zf; }
    bool type_is_bsp_18(std::uint32_t t) { this->flags.minus(t, 0x18u, 4); return this->flags.zf; }
    bool filter_key_nonzero(std::uint32_t k) { this->flags.logic(k & k, 4); return !this->flags.zf; }

    bool filter_key_out_of_1_16(std::uint32_t k) {
        auto &gp = this->gp;
        gp[ecx] = 1u;
        this->flags.minus(1u, k, 4);
        if (!this->flags.zf && (this->flags.sf == this->flags.of)) return true;
        gp[ecx] = 0x10u;
        this->flags.minus(0x10u, k, 4);
        if (this->flags.sf != this->flags.of) return true;
        gp[ecx] = k;
        this->flags.minus(k, k, 4);
        return !this->flags.zf;
    }

    bool filter_byte_rejects(std::uint32_t b) {
        this->flags.minus(b & 0xffu, 0xffu, 1);
        const std::uint32_t nz = this->flags.zf ? 0u : 1u;
        set_low_byte(this->gp[eax], nz);
        this->test8(nz);
        const bool reject = !this->flags.zf;
        this->reached(reject ? filter_rejected : filter_passed);
        return reject;
    }

    bool sphere_type_is_4(std::uint32_t t) {
        this->flags.minus(t, 4u, 4);
        if (!this->flags.zf) { this->reached(sphere_not_4); return false; }
        return true;
    }

    bool matches_ignored_object(std::uint32_t ign, std::uint32_t obj) {
        this->flags.minus(ign, logic::none, 4);
        if (this->flags.zf) return false;
        this->flags.minus(ign, obj, 4);
        if (this->flags.zf) { this->reached(ignored_object); return true; }
        return false;
    }

    bool test_sphere_parent(std::uint32_t p) { this->flags.logic(p & p, 4); return !this->flags.zf; }
    bool sp_shape_nonzero(std::uint32_t s) {
        this->flags.logic(s & s, 4);
        if (!this->flags.zf) this->gp[eax] = s;
        return !this->flags.zf;
    }
    bool type_is_9(std::uint32_t t) { this->flags.minus(t, 9u, 4); return this->flags.zf; }

    bool key_in_1_16_adjust(std::uint32_t k) {
        auto &gp = this->gp;
        gp[ecx] = 1u;
        this->flags.minus(1u, k, 4);
        if (!this->flags.zf && (this->flags.sf == this->flags.of)) return false;
        gp[ecx] = 0x10u;
        this->flags.minus(0x10u, k, 4);
        if (this->flags.sf != this->flags.of) return false;
        gp[ecx] = k;
        this->flags.minus(k, k, 4);
        return this->flags.zf;
    }

    std::uint32_t adjust_slot_index(std::uint32_t idx, std::uint32_t off) {
        this->reached(slot_adjusted);
        return this->gp[edi] = idx + off * 8u - 8u;
    }

    bool slot_index_negative(std::uint32_t idx) {
        this->flags.logic(idx & idx, 4);
        return this->flags.sf != this->flags.of;
    }

    std::uint32_t clear_eax_for_slot() { return this->gp[eax] = this->flags.logic(0u, 4); }
    std::uint32_t dec_max_slots(std::uint32_t m) { return this->gp[eax] = this->flags.increment(m, 4, true); }

    bool slot_within_max(std::uint32_t idx, std::uint32_t last) {
        this->flags.minus(idx, last, 4);
        return this->flags.zf || (this->flags.sf != this->flags.of);
    }

    bool slot_equals_limit(std::uint32_t lim, std::uint32_t idx) {
        this->flags.minus(lim, idx, 4);
        if (!this->flags.zf) {
            this->reached(std::int32_t(idx) < 0 ? slot_negative_rejected : slot_oob_rejected);
            return false;
        }
        return true;
    }

    std::uint32_t scale_slot_offset(std::uint32_t idx) { return this->gp[edi] = this->flags.product(idx, 0x3cu); }

    std::uint32_t set_xmm0_and_sub50(std::uint32_t s58, std::uint32_t sub_shape) {
        this->s.xmm[0] = scalar(s58);
        return this->gp[eax] = this->flags.plus(sub_shape, 0x50u, 4);
    }

    void set_xmm0(std::uint32_t bits) { this->s.xmm[0] = scalar(bits); }
    void set_xmm1_xmm2(std::uint32_t y, std::uint32_t x) {
        this->s.xmm[1] = scalar(y);
        this->s.xmm[2] = scalar(x);
    }

    std::uint32_t add_radius(std::uint32_t srad) {
        auto &x = this->s.xmm;
        x[1] = scalar(srad);
        x[0] = ordered_add_ss(x[0], x[1]);
        return xmm_bits(0u);
    }

    bool is_closer(std::uint32_t best_bits) {
        auto &x = this->s.xmm;
        x[1] = scalar(best_bits);
        this->flags.scalar_compare(x[1], x[0], false);
        if (this->flags.cf || this->flags.zf) { this->reached(not_closer); return false; }
        return true;
    }

    std::uint32_t set_eax_none() { return this->gp[eax] = this->flags.logic(this->gp[eax] | logic::none, 4); }
    bool type4_is_bsp_18(std::uint32_t t) { this->flags.minus(t, 0x18u, 4); return this->flags.zf; }

    bool test_bsp_key(std::uint32_t k) {
        this->flags.logic(k & k, 4);
        if (this->flags.zf) { this->reached(bsp_zero_key); return false; }
        return true;
    }

    bool bsp_key_is_world_surface(std::uint32_t k) {
        auto &gp = this->gp;
        gp[ecx] = this->flags.right(k, 0x10u, 4, false);
        gp[eax] = this->flags.right(k, 0x1du, 4, false);
        gp[esi] = this->flags.logic(k & 0xffffu, 4);
        gp[ecx] = this->flags.logic(gp[ecx] & 0x1fffu, 4);
        gp[eax] = this->flags.increment(gp[eax], 4, true);
        return this->flags.zf;
    }

    std::uint32_t bsp_surface_addr(std::uint32_t surfs) { return this->gp[esi] = surfs + this->gp[esi] * 8u; }

    void call_14ce30_bsp(std::uint32_t bcoll, std::uint32_t, Kept &kept) {
        this->push(0x1854f0u, bcoll);
        this->gp[eax] = this->gp[esp] + 0x48u;
        this->call(0x1854f5u, 0x1854fau, 0x14ce30u, [&](State &v) { direct(v, 0x14ce30u); });
        refresh(kept);
    }

    bool bsp_surf_has_material_flag(std::uint32_t f) {
        this->flags.logic((f & 0xffu) & 0x20u, 1);
        if (!this->flags.zf) { this->reached(bsp_surf_material); return true; }
        return false;
    }

    std::uint32_t call_184c50_bsp(std::uint32_t out_base, std::uint32_t, Kept &kept) {
        this->gp[ebx] = out_base + kept.slot_or_parent + 0x30u;
        this->call(0x18550bu, 0x185510u, 0x184c50u, [&](State &v) { direct(v, 0x184c50u); });
        refresh(kept);
        return this->gp[eax] & 0xffu;
    }

    bool bsp_plane_front(std::uint32_t py, std::uint32_t cy, std::uint32_t pz, std::uint32_t cz,
                         std::uint32_t px, std::uint32_t cx, std::uint32_t pd, std::uint32_t zc) {
        auto &x = this->s.xmm;
        x[0] = ordered_mul_ss(scalar(py), scalar(cy));
        x[1] = ordered_mul_ss(scalar(pz), scalar(cz));
        x[0] = ordered_add_ss(x[0], x[1]);
        x[1] = ordered_mul_ss(scalar(px), scalar(cx));
        x[0] = ordered_add_ss(x[0], x[1]);
        x[0] = _mm_sub_ss(x[0], scalar(pd));
        this->flags.scalar_compare(x[0], scalar(zc), false);
        const bool front = !this->flags.cf && !this->flags.zf;
        this->reached(front ? bsp_front : bsp_back);
        return front;
    }

    std::uint32_t bsp_normal_dst(std::uint32_t out_base, std::uint32_t slot_off) {
        return this->gp[eax] = out_base + slot_off + 0x18u;
    }

    std::uint32_t inst_entry_addr(std::uint32_t itbl) {
        auto &gp = this->gp;
        gp[esi] = this->flags.product(gp[esi], 0x58u);
        return gp[esi] = this->flags.plus(gp[esi], itbl, 4);
    }

    std::uint32_t inst_def_addr(std::uint32_t idefs, std::uint32_t) {
        auto &gp = this->gp;
        gp[eax] = this->flags.product(gp[eax], 0xc8u);
        return gp[eax] = this->flags.plus(gp[eax], idefs, 4);
    }

    std::uint32_t inst_surf_idx() const { return this->gp[ecx]; }

    void call_14ce30_inst(std::uint32_t idef, std::uint32_t, Kept &kept) {
        auto &gp = this->gp;
        gp[eax] = this->flags.plus(idef, 0x70u, 4);
        this->push(0x1853cbu, gp[eax]);
        gp[eax] = gp[esp] + 0x48u;
        this->call(0x1853d0u, 0x1853d5u, 0x14ce30u, [&](State &v) { direct(v, 0x14ce30u); });
        refresh(kept);
    }

    void inst_xform_1(std::uint32_t py, std::uint32_t pz, std::uint32_t px,
                      std::uint32_t m1c, std::uint32_t m10, std::uint32_t m14) {
        auto &x = this->s.xmm;
        x[0] = scalar(py);
        x[4] = scalar(pz);
        x[3] = scalar(px);
        x[1] = scalar(m1c);
        x[2] = scalar(m10);
        x[6] = scalar(m14);
        x[2] = ordered_mul_ss(x[2], x[0]);
        x[1] = ordered_mul_ss(x[1], x[4]);
        x[1] = ordered_add_ss(x[1], x[2]);
    }
    void inst_xform_2(std::uint32_t m04) {
        auto &x = this->s.xmm;
        x[2] = ordered_mul_ss(scalar(m04), x[3]);
        x[5] = x[0];
        x[6] = ordered_mul_ss(x[6], x[0]);
    }
    void inst_xform_3(std::uint32_t m08) {
        auto &x = this->s.xmm;
        x[0] = ordered_mul_ss(scalar(m08), x[3]);
        x[1] = ordered_add_ss(x[1], x[2]);
    }
    void inst_xform_4(std::uint32_t m20) {
        auto &x = this->s.xmm;
        x[2] = ordered_mul_ss(scalar(m20), x[4]);
        x[2] = ordered_add_ss(x[2], x[6]);
        x[2] = ordered_add_ss(x[2], x[0]);
    }
    void inst_xform_5(std::uint32_t m24) {
        auto &x = this->s.xmm;
        x[0] = ordered_mul_ss(scalar(m24), x[4]);
    }
    void inst_xform_6(std::uint32_t m18) {
        auto &x = this->s.xmm;
        x[4] = ordered_mul_ss(scalar(m18), x[5]);
        x[0] = ordered_add_ss(x[0], x[4]);
    }
    void inst_xform_7(std::uint32_t m0c) {
        auto &x = this->s.xmm;
        x[4] = ordered_mul_ss(scalar(m0c), x[3]);
    }
    void inst_xform_8(std::uint32_t m30) {
        auto &x = this->s.xmm;
        x[3] = scalar(m30);
        x[0] = ordered_add_ss(x[0], x[4]);
    }
    void inst_xform_9(std::uint32_t m2c) {
        auto &x = this->s.xmm;
        x[4] = scalar(m2c);
        x[3] = ordered_mul_ss(x[3], x[0]);
        x[4] = ordered_mul_ss(x[4], x[2]);
        x[3] = ordered_add_ss(x[3], x[4]);
    }
    void inst_xform_10(std::uint32_t m00, std::uint32_t pd) {
        auto &x = this->s.xmm;
        x[4] = ordered_mul_ss(scalar(m00), scalar(pd));
    }
    void inst_xform_11(std::uint32_t cz) {
        auto &x = this->s.xmm;
        x[0] = ordered_mul_ss(x[0], scalar(cz));
        x[3] = ordered_add_ss(x[3], x[4]);
    }
    void inst_xform_12(std::uint32_t m28, std::uint32_t cy) {
        auto &x = this->s.xmm;
        x[4] = ordered_mul_ss(scalar(m28), x[1]);
        x[2] = ordered_mul_ss(x[2], scalar(cy));
    }

    bool inst_plane_front(std::uint32_t cx, std::uint32_t zc) {
        auto &x = this->s.xmm;
        x[1] = ordered_mul_ss(x[1], scalar(cx));
        x[0] = ordered_add_ss(x[0], x[2]);
        x[3] = ordered_add_ss(x[3], x[4]);
        x[0] = ordered_add_ss(x[0], x[1]);
        x[0] = _mm_sub_ss(x[0], x[3]);
        this->flags.scalar_compare(x[0], scalar(zc), false);
        const bool front = !this->flags.cf && !this->flags.zf;
        this->reached(front ? inst_front : inst_back);
        return front;
    }

    std::uint32_t inst_normal_dst(std::uint32_t out_base, std::uint32_t slot_off) {
        return this->gp[ecx] = out_base + slot_off + 0x18u;
    }

    std::uint32_t call_1f66d0(Kept &kept) {
        auto &gp = this->gp;
        gp[eax] = gp[esp] + 0x14u;
        gp[edx] = kept.target_cd;
        auto route = [&](State &v, std::uint32_t t, std::uint32_t site) {
            if (this->trace || !native_frame_contact_material::complete(v, this->cursor, site, t))
                dispatch(v, t, site);
        };
        this->call_routed(route, 0x18557eu, 0x185583u, 0x1f66d0u);
        refresh(kept);
        return gp[eax];
    }

    bool bsp_accepted(std::uint32_t a) {
        this->test8(a);
        if (this->flags.zf) { this->reached(bsp_back_rejected); return false; }
        return true;
    }

    std::uint32_t call_186c10_dyn(Kept &kept) {
        this->gp[ecx] = kept.target_cd;
        this->call(0x185618u, 0x18561du, 0x186c10u, [&](State &v) { direct(v, 0x186c10u); });
        refresh(kept);
        return this->gp[eax];
    }

    bool dyn_type_is_body(std::uint32_t t) { this->flags.minus(t, 1u, 4); return this->flags.zf; }
    std::uint32_t clear_dyn_entity() { return this->gp[esi] = this->flags.logic(0u, 4); }

    void call_185a00_dyn(std::uint32_t out_base, std::uint32_t, Kept &kept) {
        auto &gp = this->gp;
        gp[edx] = out_base + kept.slot_or_parent + 8u;
        this->push(0x185637u, gp[edx]);
        gp[eax] = gp[esp] + 0x28u;
        this->push(0x18563cu, gp[eax]);
        gp[ebx] = gp[esp] + 0x20u;
        gp[eax] = kept.object_handle;
        auto route = [&](State &v, std::uint32_t t, std::uint32_t site) { dispatch(v, t, site); };
        this->call_routed(route, 0x185643u, 0x185648u, 0x185a00u);
        refresh(kept);
    }

    bool dyn_entity_nonzero(std::uint32_t e) {
        this->flags.logic(e & e, 4);
        const bool nz = !this->flags.zf;
        this->reached(nz ? dyn_with_entity : dyn_no_entity);
        return nz;
    }

    std::uint32_t call_1d7530_dyn(Kept &kept) {
        this->gp[ecx] = kept.object_handle;
        auto route = [&](State &v, std::uint32_t t, std::uint32_t site) { dispatch(v, t, site); };
        this->call_routed(route, 0x185652u, 0x185657u, 0x1d7530u);
        refresh(kept);
        this->gp[ecx] = kept.object_handle;
        return this->gp[eax];
    }

    std::uint32_t call_1d75b0_dyn(Kept &kept) {
        auto route = [&](State &v, std::uint32_t t, std::uint32_t site) { dispatch(v, t, site); };
        this->call_routed(route, 0x18565du, 0x185662u, 0x1d75b0u);
        refresh(kept);
        return this->gp[eax];
    }

    bool normal_z_passes(std::uint32_t nz, std::uint32_t min_nz) {
        this->s.xmm[0] = scalar(nz);
        this->flags.scalar_compare(this->s.xmm[0], scalar(min_nz), false);
        const bool ok = !this->flags.cf && !this->flags.zf;
        this->reached(ok ? hit_published : normal_z_rejected);
        return ok;
    }

    std::uint32_t pub_pos_dst(std::uint32_t out_base, std::uint32_t slot_off) {
        return this->gp[edx] = out_base + slot_off + 0x0cu;
    }

    std::uint32_t pub_normal_dst(std::uint32_t out_base, std::uint32_t slot_off,
                                 std::uint32_t nz, std::uint32_t ny) {
        this->s.xmm[0] = scalar(nz);
        this->s.xmm[1] = scalar(ny);
        return this->gp[eax] = out_base + slot_off + 0x18u;
    }

    void finish_with_esi() {
        this->gp[esi] = this->pop(0x18560cu);
        finish_no_esi();
    }

    void finish_no_esi() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0x18560du);
        gp[ebp] = this->pop(0x18560eu);
        gp[ebx] = this->pop(0x18560fu);
        gp[esp] = this->flags.plus(gp[esp], 0x44u, 4);
        this->ret(0x185613u, 4u);
        this->publish(0x185613u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        logic::collect_contact(memory, *this, this->gp[ecx]);
    }
};

template<class State, class Reference, class Dispatch, class Direct>
bool bridge(State &state, Reference reference, Dispatch dispatch, Direct direct) {
    return run_owner(state, 0x185190u, 0x185613u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *cursor, Trace<State> *trace) {
            return Adapter<State, Dispatch, Direct>{v, cursor, trace, dispatch, direct};
        });
}

} // namespace halo2::native_physics_capsule_sweep_detail
