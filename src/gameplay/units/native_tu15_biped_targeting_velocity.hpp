#pragma once
// Boundary adapter for biped targeting velocity projection, 1AF490
// (native_tu15_biped_targeting_velocity_systems.hpp).
// ABI: stdcall (uint32_t unit_datum, Vec3 *out_vel) (RET 8).
// Dispatches 0xE65A0, 0x10EEB0, 0xBCDF0, 0xBBE00, 0x1D8CD0, 0xBC200.
// HALO2_REFERENCE_BIPED_TARGETING_VELOCITY=1 restores the translated body.
// HALO2_VERIFY_BIPED_TARGETING_VELOCITY=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "gameplay/units/native_tu15_biped_targeting_velocity_systems.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_biped_targeting_velocity_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
using native_tu15_leaves::ordered_mul_ss;
using native_world_leaves_detail::ordered_add_ss;
namespace logic = halo2::native_biped_targeting_velocity;
using Access = logic::biped_targeting_velocity::Access;
using Outcome = logic::biped_targeting_velocity::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_BIPED_TARGETING_VELOCITY"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_BIPED_TARGETING_VELOCITY"); return v; }
enum Branch : unsigned {
    unprojected_not_eligible,
    projected_surface_vel_direct,
    projected_standing_physics_vel,
    projected_default_zero_ref,
    branch_count,
};
static_assert(unsigned(Outcome::projected_default_zero_ref) == Branch::projected_default_zero_ref);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Biped targeting velocity"}; return v; }

inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }
inline std::uint32_t scalar_bits(__m128 v) { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(v)); }

inline constexpr std::uint32_t sites[]{
    0x1af490u, 0x1af496u, 0x1af49eu, 0x1af4a3u, 0x1af4b1u, 0x1af4cau, 0x1af4cdu, 0x1af4d7u,
    0x1af4e3u, 0x1af4feu, 0x1af503u, 0x1af505u, 0x1af508u, 0x1af50bu, 0x1af517u, 0x1af51bu,
    0x1af528u, 0x1af53eu, 0x1af549u, 0x1af557u, 0x1af55fu, 0x1af56du, 0x1af579u, 0x1af586u,
    0x1af598u, 0x1af5a7u, 0x1af5afu, 0x1af5b4u, 0x1af5bau, 0x1af5bfu, 0x1af5c5u, 0x1af5cau,
    0x1af5d4u, 0x1af5e0u, 0x1af5ecu, 0x1af5f8u, 0x1af604u, 0x1af618u, 0x1af621u, 0x1af626u,
    0x1af62fu, 0x1af634u, 0x1af63fu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::vel_z_write) + 1u);

template<class State, class Dispatch, bool PublishInstructions = false>
struct Adapter : Port<State, PublishInstructions> {
    Dispatch &dispatch_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &dc)
        : Port<State, PublishInstructions>(s, c, t, {}), dispatch_child(dc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[esp] + off; }

    void prologue_begin() {
        auto &gp = this->gp;
        this->at(0x1af499u);
        gp[esp] = this->flags.minus(gp[esp], logic::stack_frame_bytes, 4);
        this->push(0x1af49cu, gp[ebx]);
        this->push(0x1af49du, gp[ebp]);
    }

    void push_esi() { this->push(0x1af4a2u, this->gp[esi]); }

    std::uint32_t compute_triple(std::uint32_t datum) {
        auto &gp = this->gp;
        this->at(0x1af4a7u);
        gp[eax] = datum;
        this->at(0x1af4a9u);
        gp[eax] = this->flags.logic(gp[eax] & 0xffffu, 4);
        this->at(0x1af4aeu);
        gp[eax] = gp[eax] + gp[eax] * 2u;
        return gp[eax];
    }

    std::uint32_t set_eax_entry_and_push_edi(std::uint32_t obj_data, std::uint32_t triple, std::uint32_t obj_type) {
        auto &gp = this->gp;
        this->at(0x1af4b5u);
        gp[eax] = obj_data + triple * 4u;
        this->at(0x1af4b8u);
        gp[edx] = 1u;
        this->at(0x1af4bdu);
        gp[ebx] = gp[edx];
        this->at(0x1af4bfu);
        gp[ebx] = this->flags.shift(gp[ebx], obj_type & 0xffu, 4);
        this->push(0x1af4c1u, gp[edi]);
        return gp[eax];
    }

    bool is_biped_type() {
        this->at(0x1af4c2u);
        this->flags.logic((this->gp[edx] & 0xffu) & (this->gp[ebx] & 0xffu), 1);
        this->at(0x1af4c4u);
        return !this->flags.zf;
    }

    bool eq32(std::uint32_t a, std::uint32_t b, Access access = Access::parent_datum_read) {
        // The parent comparison reads its operand in the comparison instruction.
        if (access != Access::parent_datum_read)
            this->at(access == Access::standing_obj_datum_read ? 0x1af52eu : 0x1af544u);
        this->flags.minus(a, b, 4);
        const auto branch = access == Access::parent_datum_read ? 0x1af4d1u
                          : access == Access::standing_obj_datum_read ? 0x1af531u : 0x1af547u;
        this->at(branch);
        return this->flags.zf;
    }

    bool bit0_clear(std::uint32_t b) {
        this->flags.logic((b & 0xffu) & (this->gp[edx] & 0xffu), 1);
        this->at(0x1af4ddu);
        return this->flags.zf;
    }

    bool eq8_one(std::uint32_t b) {
        this->flags.minus(b & 0xffu, this->gp[edx] & 0xffu, 1);
        this->at(0x1af4e9u);
        return this->flags.zf;
    }

    bool call_biped_exempt_zero(std::uint32_t unit_datum) {
        this->at(0x1af4efu);
        this->gp[eax] = unit_datum;
        this->push(0x1af4f1u, 0x1af4f6u);
        this->enter(logic::biped_exempt_query_target, [&](State &st) {
            dispatch_child(st, logic::biped_exempt_query_target, 0x1af4f1u, false);
        });
        this->at(0x1af4f6u);
        const std::uint32_t al = this->gp[eax] & 0xffu;
        this->flags.logic(al & al, 1);
        this->at(0x1af4f8u);
        return this->flags.zf;
    }

    void push_surface_vel_args(std::uint32_t unit_datum) {
        this->push(0x1af50fu, 0u);
        this->at(0x1af511u);
        this->gp[ecx] = this->gp[esp] + 0x2cu;
        this->push(0x1af515u, this->gp[ecx]);
        this->push(0x1af516u, unit_datum);
    }

    bool call_biped_surface_vel() {
        this->push(0x1af51fu, 0x1af524u);
        this->enter(logic::biped_surface_vel_target, [&](State &st) {
            dispatch_child(st, logic::biped_surface_vel_target, 0x1af51fu, false);
        });
        this->at(0x1af524u);
        const std::uint32_t al = this->gp[eax] & 0xffu;
        this->flags.logic(al & al, 1);
        this->at(0x1af526u);
        return !this->flags.zf;
    }

    std::uint32_t call_try_get_object(std::uint32_t datum) {
        this->gp[eax] = datum;
        this->push(0x1af533u, 0xffffffffu);
        this->push(0x1af535u, 0x1af53au);
        this->enter(logic::object_try_get_target, [&](State &st) {
            dispatch_child(st, logic::object_try_get_target, 0x1af535u, false);
        });
        return this->gp[eax];
    }

    bool test_nonnull(std::uint32_t v) {
        this->at(0x1af53au);
        this->flags.logic(v & v, 4);
        this->at(0x1af53cu);
        return !this->flags.zf;
    }

    std::uint32_t mask_phys_index(std::uint32_t phys_datum) {
        auto &gp = this->gp;
        this->at(0x1af54fu);
        gp[eax] = this->flags.logic(phys_datum & 0xffffu, 4);
        this->at(0x1af554u);
        gp[ebx] = gp[eax] + gp[eax] * 4u;
        return gp[ebx];
    }

    std::uint32_t compute_phys_record(std::uint32_t quint, std::uint32_t phys_data) {
        auto &gp = this->gp;
        this->at(0x1af55au);
        gp[ebx] = this->flags.shift(quint, 5u, 4);
        this->at(0x1af55du);
        gp[ebx] = this->flags.plus(gp[ebx], phys_data, 4);
        return gp[ebx];
    }

    bool is_negative(std::uint32_t idx) {
        this->at(0x1af565u);
        this->flags.logic(idx & idx, 4);
        this->at(0x1af567u);
        return this->flags.sf != this->flags.of;
    }

    bool cmp_zero_eq(std::uint32_t idx) {
        this->at(0x1af569u);
        this->gp[ecx] = this->flags.logic(0, 4);
        this->at(0x1af56bu);
        return compare_remaining_body_index(idx);
    }

    bool compare_remaining_body_index(std::uint32_t idx) {
        this->at(0x1af575u);
        this->flags.minus(this->gp[ecx], idx, 4);
        this->at(0x1af577u);
        return this->flags.zf;
    }

    bool check_body_in_range(std::uint32_t idx, std::uint32_t rb_cnt) {
        this->at(0x1af570u);
        this->gp[ecx] = this->flags.increment(rb_cnt, 4, true);
        this->at(0x1af571u);
        this->flags.minus(idx, this->gp[ecx], 4);
        this->at(0x1af573u);
        if (this->flags.zf || (this->flags.sf != this->flags.of)) return true;
        return compare_remaining_body_index(idx);
    }

    void call_object_center(std::uint32_t unit_datum) {
        this->gp[eax] = unit_datum;
        this->at(0x1af57du);
        this->gp[esi] = this->gp[esp] + 0x1cu;
        this->push(0x1af581u, 0x1af586u);
        this->enter(logic::object_center_query_target, [&](State &st) {
            dispatch_child(st, logic::object_center_query_target, 0x1af581u, false);
        });
    }

    void call_physics_point_vel(std::uint32_t body_idx, std::uint32_t phys_rec) {
        this->gp[eax] = body_idx;
        this->at(0x1af58cu);
        this->gp[ecx] = this->gp[esi];
        this->push(0x1af58eu, phys_rec);
        this->at(0x1af58fu);
        this->gp[esi] = this->gp[esp] + 0x2cu;
        this->push(0x1af593u, 0x1af598u);
        this->enter(logic::physics_point_vel_target, [&](State &st) {
            dispatch_child(st, logic::physics_point_vel_target, 0x1af593u, false);
        });
    }

    void call_object_velocity(std::uint32_t unit_datum, std::uint32_t out_vel) {
        this->push(0x1af59cu, 0u);
        this->at(0x1af59eu);
        this->gp[ecx] = out_vel;
        this->at(0x1af5a0u);
        this->gp[eax] = unit_datum;
        this->push(0x1af5a2u, 0x1af5a7u);
        this->enter(logic::object_velocity_query_target, [&](State &st) {
            dispatch_child(st, logic::object_velocity_query_target, 0x1af5a2u, false);
        });
    }

    void call_vel_and_finish_unprojected(std::uint32_t unit_datum, std::uint32_t out_vel) {
        auto &gp = this->gp;
        this->push(0x1af64cu, 0u);
        this->at(0x1af64eu);
        gp[ecx] = out_vel;
        this->at(0x1af650u);
        gp[eax] = unit_datum;
        this->push(0x1af652u, 0x1af657u);
        this->enter(logic::object_velocity_query_target, [&](State &st) {
            dispatch_child(st, logic::object_velocity_query_target, 0x1af652u, false);
        });
        gp[edi] = this->pop(0x1af657u);
        gp[esi] = this->pop(0x1af658u);
        gp[ebp] = this->pop(0x1af659u);
        gp[ebx] = this->pop(0x1af65au);
        this->at(0x1af65bu);
        gp[esp] = this->flags.plus(gp[esp], logic::stack_frame_bytes, 4);
        this->ret(0x1af65eu, logic::stack_cleanup_bytes);
        this->publish(0x1af65eu);
    }

    void dot_step_x() {
        this->at(0x1af5d0u);
        auto &x = this->s.xmm;
        x[0] = ordered_mul_ss(x[0], x[1]);
    }

    void dot_step_z_mul(std::uint32_t nz) {
        auto &x = this->s.xmm;
        this->at(0x1af5dcu);
        x[1] = ordered_mul_ss(scalar(nz), x[3]);
    }

    void dot_step_z_add(std::uint32_t nz) {
        auto &x = this->s.xmm;
        x[3] = scalar(nz);
        this->at(0x1af5e8u);
        x[0] = ordered_add_ss(x[0], x[1]);
    }

    void dot_step_y_mul(std::uint32_t ny) {
        auto &x = this->s.xmm;
        this->at(0x1af5f4u);
        x[1] = ordered_mul_ss(scalar(ny), x[2]);
    }

    void dot_step_y_add(std::uint32_t ny) {
        auto &x = this->s.xmm;
        x[2] = scalar(ny);
        this->at(0x1af600u);
        x[0] = ordered_add_ss(x[0], x[1]);
    }

    void scale_normals(std::uint32_t nx) {
        auto &x = this->s.xmm;
        this->at(0x1af60cu);
        x[1] = ordered_mul_ss(scalar(nx), x[0]);
        this->at(0x1af610u);
        x[2] = ordered_mul_ss(x[2], x[0]);
        this->at(0x1af614u);
        x[3] = ordered_mul_ss(x[3], x[0]);
    }

    std::uint32_t sub_proj_x(std::uint32_t vx) {
        this->at(0x1af61du);
        this->s.xmm[0] = _mm_sub_ss(scalar(vx), this->s.xmm[1]);
        return scalar_bits(this->s.xmm[0]);
    }

    std::uint32_t sub_proj_y(std::uint32_t vy) {
        this->at(0x1af62bu);
        this->s.xmm[0] = _mm_sub_ss(scalar(vy), this->s.xmm[2]);
        return scalar_bits(this->s.xmm[0]);
    }

    std::uint32_t pop_edi_esi_and_sub_proj_z(std::uint32_t vz) {
        this->s.xmm[0] = scalar(vz);
        this->gp[edi] = this->pop(0x1af639u);
        this->gp[esi] = this->pop(0x1af63au);
        this->at(0x1af63bu);
        this->s.xmm[0] = _mm_sub_ss(this->s.xmm[0], this->s.xmm[3]);
        return scalar_bits(this->s.xmm[0]);
    }

    void finish_projected() {
        auto &gp = this->gp;
        gp[ebp] = this->pop(0x1af644u);
        gp[ebx] = this->pop(0x1af645u);
        this->at(0x1af646u);
        gp[esp] = this->flags.plus(gp[esp], logic::stack_frame_bytes, 4);
        this->ret(0x1af649u, logic::stack_cleanup_bytes);
        this->publish(0x1af649u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        using enum Access;
        switch (a) {
        case objects_array_read:
        case zero_vec_x_read:
        case rigid_body_count_read:
            gp[ecx] = v;
            break;
        case objects_data_read:
        case zero_vec_y_read:
        case phys_array_read:
            gp[edx] = v;
            break;
        case out_vel_arg_read:
            gp[ebp] = v;
            break;
        case unit_datum_arg_read:
        case unit_datum_reload_read:
            gp[esi] = v;
            break;
        case object_type_read:
            set_low_byte(gp[ecx], v);
            break;
        case object_ptr_read:
            gp[edi] = v;
            break;
        case zero_vec_ptr_read:
        case zero_vec_z_read:
        case standing_obj_datum_read:
        case support_phys_datum_read:
        case phys_data_read:
        case standing_body_idx_read:
        case unit_datum_center_read:
        case standing_body_idx_call_read:
            gp[eax] = v;
            break;
        case normal_x_dot_read:
        case vel_x_reload_read:
        case vel_y_reload_read:
        case vel_z_reload_read:
            this->s.xmm[0] = scalar(v);
            break;
        case vel_x_sub_read:
        case normal_z_dot_read:
        case normal_y_dot_read:
        case normal_x_scale_read:
            this->s.xmm[1] = scalar(v);
            break;
        case vel_z_sub_read:
        case normal_z_scale_read:
            this->s.xmm[3] = scalar(v);
            break;
        case vel_y_sub_read:
        case normal_y_scale_read:
            this->s.xmm[2] = scalar(v);
            break;
        case ref_x_sub_read:
            this->s.xmm[1] = _mm_sub_ss(this->s.xmm[1], scalar(v));
            break;
        case ref_z_sub_read:
            this->s.xmm[3] = _mm_sub_ss(this->s.xmm[3], scalar(v));
            break;
        case ref_y_sub_read:
            this->s.xmm[2] = _mm_sub_ss(this->s.xmm[2], scalar(v));
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::biped_targeting_velocity::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Dispatch>
void run_native(State &s, Dispatch dispatch_child) {
    Adapter<State, Dispatch, true> owner(s, nullptr, nullptr, dispatch_child);
    owner.run();
}

template<class State, class Reference, class Dispatch>
bool bridge(State &s, Reference reference, Dispatch dispatch_child) {
    return run_owner(s, 0x1af490u, 0x1af65eu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Dispatch>(v, c, t, dispatch_child);
        });
}
} // namespace halo2::native_biped_targeting_velocity_detail
