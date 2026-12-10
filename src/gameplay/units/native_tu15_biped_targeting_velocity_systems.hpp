#pragma once
// Native TU1.5 biped targeting velocity projection onto standing surface (1AF490).
// Looks up the unit object from objects_datum_array[unit_datum & 0xFFFF]; if it
// is a grounded, unparented biped (object type 0, parent==-1, bit 0 of +0xC1
// clear, biped airborne/ground state +0x3DC == 1, and not exempted by 0xE65A0),
// computes the reference surface velocity (via 0x10EEB0, or standing physics
// object velocity via 0xBCDF0 + 0xBBE00 + 0x1D8CD0), queries object velocity
// (0xBC200), and removes the component along the ground normal (+0x450..+0x45B).
// Otherwise simply queries object velocity via 0xBC200. Returns RET 8.
#include <cstddef>
#include <cstdint>

namespace halo2::native_biped_targeting_velocity {

inline constexpr std::uint32_t objects_datum_array_global = 0x4ecbd0u;
inline constexpr std::uint32_t default_zero_vec_ptr_global = 0x474d04u;
inline constexpr std::uint32_t physics_models_datum_array_global = 0x52be5cu;

inline constexpr std::uint32_t biped_exempt_query_target = 0xe65a0u;
inline constexpr std::uint32_t biped_surface_vel_target = 0x10eeb0u;
inline constexpr std::uint32_t object_try_get_target = 0xbcdf0u;
inline constexpr std::uint32_t object_center_query_target = 0xbbe00u;
inline constexpr std::uint32_t physics_point_vel_target = 0x1d8cd0u;
inline constexpr std::uint32_t object_velocity_query_target = 0xbc200u;

inline constexpr std::uint32_t stack_frame_bytes = 0x24u;
inline constexpr std::uint32_t stack_cleanup_bytes = 8u;
inline constexpr std::uint32_t invalid_datum = 0xffffffffu;
inline constexpr std::uint8_t grounded_state_value = 1u;

struct DatumArrayLayout {
    std::byte pad_00[0x44u];
    std::uint32_t data; // +0x44
};
static_assert(offsetof(DatumArrayLayout, data) == 0x44u);

struct ObjectHeaderEntryLayout {
    std::byte pad_00[3];
    std::uint8_t object_type; // +0x03
    std::uint32_t pad_04;
    std::uint32_t object_ptr; // +0x08
};
static_assert(offsetof(ObjectHeaderEntryLayout, object_type) == 0x03u);
static_assert(offsetof(ObjectHeaderEntryLayout, object_ptr) == 0x08u);
static_assert(sizeof(ObjectHeaderEntryLayout) == 0x0cu);

struct BipedObjectLayout {
    std::byte pad_00[0x14u];
    std::uint32_t parent_datum;       // +0x14
    std::byte pad_18[0x9cu];
    std::uint32_t physics_model_datum;// +0xB4 (on support object)
    std::byte pad_b8[0x09u];
    std::uint8_t flags_c1;            // +0xC1
    std::byte pad_c2[0x31au];
    std::uint8_t ground_state;        // +0x3DC
    std::byte pad_3dd[0x2fu];
    std::int32_t standing_body_index; // +0x40C
    std::byte pad_410[0x38u];
    std::uint32_t standing_obj_datum; // +0x448
    std::uint32_t pad_44c;
    float ground_normal_x;            // +0x450
    float ground_normal_y;            // +0x454
    float ground_normal_z;            // +0x458
};
static_assert(offsetof(BipedObjectLayout, parent_datum) == 0x14u);
static_assert(offsetof(BipedObjectLayout, physics_model_datum) == 0xb4u);
static_assert(offsetof(BipedObjectLayout, flags_c1) == 0xc1u);
static_assert(offsetof(BipedObjectLayout, ground_state) == 0x3dcu);
static_assert(offsetof(BipedObjectLayout, standing_body_index) == 0x40cu);
static_assert(offsetof(BipedObjectLayout, standing_obj_datum) == 0x448u);
static_assert(offsetof(BipedObjectLayout, ground_normal_x) == 0x450u);
static_assert(offsetof(BipedObjectLayout, ground_normal_y) == 0x454u);
static_assert(offsetof(BipedObjectLayout, ground_normal_z) == 0x458u);

struct PhysicsModelLayout {
    std::byte pad_00[0x74u];
    std::int32_t rigid_body_count; // +0x74
};
static_assert(offsetof(PhysicsModelLayout, rigid_body_count) == 0x74u);

struct Vec3Layout {
    float x; // +0x00
    float y; // +0x04
    float z; // +0x08
};
static_assert(offsetof(Vec3Layout, x) == 0x00u);
static_assert(offsetof(Vec3Layout, y) == 0x04u);
static_assert(offsetof(Vec3Layout, z) == 0x08u);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct biped_targeting_velocity {
    enum class Access : unsigned {
        objects_array_read,
        objects_data_read,
        out_vel_arg_read,
        unit_datum_arg_read,
        object_type_read,
        object_ptr_read,
        parent_datum_read,
        flags_c1_read,
        ground_state_read,
        zero_vec_ptr_read,
        zero_vec_x_read,
        zero_vec_y_read,
        zero_vec_z_read,
        local_ref_x_write,
        local_ref_y_write,
        local_ref_z_write,
        standing_obj_datum_read,
        support_phys_datum_read,
        phys_array_read,
        phys_data_read,
        standing_body_idx_read,
        rigid_body_count_read,
        unit_datum_center_read,
        standing_body_idx_call_read,
        unit_datum_reload_read,
        normal_x_dot_read,
        vel_x_sub_read,
        ref_x_sub_read,
        vel_z_sub_read,
        ref_z_sub_read,
        vel_y_sub_read,
        ref_y_sub_read,
        normal_z_dot_read,
        normal_z_scale_read,
        normal_y_dot_read,
        normal_y_scale_read,
        normal_x_scale_read,
        vel_x_reload_read,
        vel_x_write,
        vel_y_reload_read,
        vel_y_write,
        vel_z_reload_read,
        vel_z_write,
    };

    enum class Outcome : unsigned {
        unprojected_not_eligible,
        projected_surface_vel_direct,
        projected_standing_physics_vel,
        projected_default_zero_ref,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        const std::uint32_t obj_arr = memory.load32(objects_array_read, objects_datum_array_global);
        const std::uint32_t obj_data = memory.load32(objects_data_read, at(obj_arr, offsetof(DatumArrayLayout, data)));
        frame.prologue_begin();
        const std::uint32_t out_vel = memory.load32(out_vel_arg_read, frame.esp_off(0x34u));
        frame.push_esi();
        const std::uint32_t unit_datum = memory.load32(unit_datum_arg_read, frame.esp_off(0x34u));
        const std::uint32_t triple = frame.compute_triple(unit_datum);
        const std::uint32_t obj_type = memory.load8(
            object_type_read, obj_data + triple * 4u + offsetof(ObjectHeaderEntryLayout, object_type));
        const std::uint32_t entry_ptr = frame.set_eax_entry_and_push_edi(obj_data, triple, obj_type);

        if (!frame.is_biped_type()) {
            frame.call_vel_and_finish_unprojected(unit_datum, out_vel);
            return Outcome::unprojected_not_eligible;
        }

        const std::uint32_t unit_obj = memory.load32(
            object_ptr_read, at(entry_ptr, offsetof(ObjectHeaderEntryLayout, object_ptr)));
        const std::uint32_t parent = memory.load32(
            parent_datum_read, at(unit_obj, offsetof(BipedObjectLayout, parent_datum)));
        if (!frame.eq32(parent, invalid_datum)) {
            frame.call_vel_and_finish_unprojected(unit_datum, out_vel);
            return Outcome::unprojected_not_eligible;
        }

        const std::uint32_t fc1 = memory.load8(flags_c1_read, at(unit_obj, offsetof(BipedObjectLayout, flags_c1)));
        if (!frame.bit0_clear(fc1)) {
            frame.call_vel_and_finish_unprojected(unit_datum, out_vel);
            return Outcome::unprojected_not_eligible;
        }

        const std::uint32_t gstate = memory.load8(
            ground_state_read, at(unit_obj, offsetof(BipedObjectLayout, ground_state)));
        if (!frame.eq8_one(gstate)) {
            frame.call_vel_and_finish_unprojected(unit_datum, out_vel);
            return Outcome::unprojected_not_eligible;
        }

        if (!frame.call_biped_exempt_zero(unit_datum)) {
            frame.call_vel_and_finish_unprojected(unit_datum, out_vel);
            return Outcome::unprojected_not_eligible;
        }

        const std::uint32_t zvec = memory.load32(zero_vec_ptr_read, default_zero_vec_ptr_global);
        const std::uint32_t zx = memory.load32(zero_vec_x_read, at(zvec, offsetof(Vec3Layout, x)));
        const std::uint32_t zy = memory.load32(zero_vec_y_read, at(zvec, offsetof(Vec3Layout, y)));
        const std::uint32_t zz = memory.load32(zero_vec_z_read, at(zvec, offsetof(Vec3Layout, z)));
        memory.store32(local_ref_x_write, frame.esp_off(0x10u), zx);
        frame.push_surface_vel_args(unit_datum);
        memory.store32(local_ref_y_write, frame.esp_off(0x20u), zy);
        memory.store32(local_ref_z_write, frame.esp_off(0x24u), zz);

        bool got_surface_vel = false;
        bool got_physics_vel = false;
        std::uint32_t cur_unit_datum = unit_datum;

        if (frame.call_biped_surface_vel()) {
            got_surface_vel = true;
        } else {
            const std::uint32_t stand_datum = memory.load32(
                standing_obj_datum_read, at(unit_obj, offsetof(BipedObjectLayout, standing_obj_datum)));
            if (!frame.eq32(stand_datum, invalid_datum, standing_obj_datum_read)) {
                const std::uint32_t support_obj = frame.call_try_get_object(stand_datum);
                if (frame.test_nonnull(support_obj)) {
                    const std::uint32_t phys_datum = memory.load32(
                        support_phys_datum_read, at(support_obj, offsetof(BipedObjectLayout, physics_model_datum)));
                    if (!frame.eq32(phys_datum, invalid_datum, support_phys_datum_read)) {
                        const std::uint32_t phys_arr = memory.load32(phys_array_read, physics_models_datum_array_global);
                        const std::uint32_t phys_idx = frame.mask_phys_index(phys_datum);
                        const std::uint32_t phys_data = memory.load32(
                            phys_data_read, at(phys_arr, offsetof(DatumArrayLayout, data)));
                        const std::uint32_t phys_rec = frame.compute_phys_record(phys_idx, phys_data);
                        const std::uint32_t body_idx = memory.load32(
                            standing_body_idx_read, at(unit_obj, offsetof(BipedObjectLayout, standing_body_index)));
                        bool valid_body = false;
                        if (frame.is_negative(body_idx)) {
                            valid_body = frame.cmp_zero_eq(body_idx);
                        } else {
                            const std::uint32_t rb_cnt = memory.load32(
                                rigid_body_count_read, at(phys_rec, offsetof(PhysicsModelLayout, rigid_body_count)));
                            valid_body = frame.check_body_in_range(body_idx, rb_cnt);
                        }
                        if (valid_body) {
                            const std::uint32_t u_arg = memory.load32(unit_datum_center_read, frame.esp_off(0x38u));
                            frame.call_object_center(u_arg);
                            const std::uint32_t b_idx = memory.load32(
                                standing_body_idx_call_read, at(unit_obj, offsetof(BipedObjectLayout, standing_body_index)));
                            frame.call_physics_point_vel(b_idx, phys_rec);
                            cur_unit_datum = memory.load32(unit_datum_reload_read, frame.esp_off(0x38u));
                            got_physics_vel = true;
                        }
                    }
                }
            }
        }

        frame.call_object_velocity(cur_unit_datum, out_vel);

        memory.load32(normal_x_dot_read, at(unit_obj, offsetof(BipedObjectLayout, ground_normal_x)));
        memory.load32(vel_x_sub_read, at(out_vel, offsetof(Vec3Layout, x)));
        memory.load32(ref_x_sub_read, frame.esp_off(0x10u));
        memory.load32(vel_z_sub_read, at(out_vel, offsetof(Vec3Layout, z)));
        memory.load32(ref_z_sub_read, frame.esp_off(0x18u));
        memory.load32(vel_y_sub_read, at(out_vel, offsetof(Vec3Layout, y)));
        memory.load32(ref_y_sub_read, frame.esp_off(0x14u));
        frame.dot_step_x();

        const std::uint32_t nz0 = memory.load32(normal_z_dot_read, at(unit_obj, offsetof(BipedObjectLayout, ground_normal_z)));
        frame.dot_step_z_mul(nz0);
        const std::uint32_t nz1 = memory.load32(normal_z_scale_read, at(unit_obj, offsetof(BipedObjectLayout, ground_normal_z)));
        frame.dot_step_z_add(nz1);

        const std::uint32_t ny0 = memory.load32(normal_y_dot_read, at(unit_obj, offsetof(BipedObjectLayout, ground_normal_y)));
        frame.dot_step_y_mul(ny0);
        const std::uint32_t ny1 = memory.load32(normal_y_scale_read, at(unit_obj, offsetof(BipedObjectLayout, ground_normal_y)));
        frame.dot_step_y_add(ny1);

        const std::uint32_t nx1 = memory.load32(normal_x_scale_read, at(unit_obj, offsetof(BipedObjectLayout, ground_normal_x)));
        frame.scale_normals(nx1);

        const std::uint32_t vx1 = memory.load32(vel_x_reload_read, at(out_vel, offsetof(Vec3Layout, x)));
        memory.store32(vel_x_write, at(out_vel, offsetof(Vec3Layout, x)), frame.sub_proj_x(vx1));
        const std::uint32_t vy1 = memory.load32(vel_y_reload_read, at(out_vel, offsetof(Vec3Layout, y)));
        memory.store32(vel_y_write, at(out_vel, offsetof(Vec3Layout, y)), frame.sub_proj_y(vy1));
        const std::uint32_t vz1 = memory.load32(vel_z_reload_read, at(out_vel, offsetof(Vec3Layout, z)));
        const std::uint32_t out_z = frame.pop_edi_esi_and_sub_proj_z(vz1);
        memory.store32(vel_z_write, at(out_vel, offsetof(Vec3Layout, z)), out_z);

        frame.finish_projected();
        if (got_surface_vel) return Outcome::projected_surface_vel_direct;
        if (got_physics_vel) return Outcome::projected_standing_physics_vel;
        return Outcome::projected_default_zero_ref;
    }
};

} // namespace halo2::native_biped_targeting_velocity
