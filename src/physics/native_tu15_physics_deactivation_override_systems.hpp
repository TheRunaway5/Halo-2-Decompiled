#pragma once
// Native TU1.5 gameplay rigid-body deactivation override check (1D9BC0).
// Resolves the owning game object (0x4ECBD0) and Havok physics model instance
// (0x52BE5C) from rigid_body->object_datum (+0x60) and body_index (+0x64),
// checks the body's lock byte (+0x44 == 1), and dispatches by object_type (+0x03):
//   - type 0 (biped): exempt if obj+0x34B == 1 (returns 0), else locked || run_e7790
//   - type 1 (vehicle): locked || call 0xF20C0
//   - type >= 2: returns locked
#include <cstddef>
#include <cstdint>

namespace halo2::native_physics_deactivation_override {

inline constexpr std::uint32_t objects_datum_array_global = 0x4ecbd0u;
inline constexpr std::uint32_t physics_models_datum_array_global = 0x52be5cu;
inline constexpr std::uint32_t vehicle_controls_target = 0xf20c0u;
inline constexpr std::uint32_t biped_guard_target = 0xe7790u;

inline constexpr std::uint8_t body_locked_flag = 1u;
inline constexpr std::uint8_t biped_exempt_state = 1u;

struct DatumArrayLayout {
    std::byte pad_00[0x44u];
    std::uint32_t data; // +0x44
};
static_assert(offsetof(DatumArrayLayout, data) == 0x44u);

struct ObjectHeaderEntryLayout {
    std::byte pad_00[0x03u];
    std::uint8_t object_type; // +0x03
    std::byte pad_04[0x04u];
    std::uint32_t object_ptr; // +0x08
};
static_assert(offsetof(ObjectHeaderEntryLayout, object_type) == 0x03u);
static_assert(offsetof(ObjectHeaderEntryLayout, object_ptr) == 0x08u);
static_assert(sizeof(ObjectHeaderEntryLayout) == 0x0cu);

struct HavokRigidBodyUserLayout {
    std::byte pad_00[0x60u];
    std::uint32_t object_datum; // +0x60
    std::uint32_t body_index;   // +0x64
};
static_assert(offsetof(HavokRigidBodyUserLayout, object_datum) == 0x60u);
static_assert(offsetof(HavokRigidBodyUserLayout, body_index) == 0x64u);

struct ObjectPhysicsRefLayout {
    std::byte pad_00[0xb4u];
    std::uint32_t physics_datum; // +0xB4
    std::byte pad_b8[0x293u];
    std::uint8_t biped_exempt;   // +0x34B
};
static_assert(offsetof(ObjectPhysicsRefLayout, physics_datum) == 0xb4u);
static_assert(offsetof(ObjectPhysicsRefLayout, biped_exempt) == 0x34bu);

struct PhysicsModelInstanceLayout {
    std::byte pad_00[0x70u];
    std::uint32_t rigid_bodies_ptr; // +0x70
    std::byte pad_74[0x2cu];
};
static_assert(offsetof(PhysicsModelInstanceLayout, rigid_bodies_ptr) == 0x70u);
static_assert(sizeof(PhysicsModelInstanceLayout) == 0xa0u);

struct RigidBodyStateEntryLayout {
    std::byte pad_00[0x44u];
    std::uint8_t lock_state; // +0x44
    std::byte pad_45[0x1bu];
};
static_assert(offsetof(RigidBodyStateEntryLayout, lock_state) == 0x44u);
static_assert(sizeof(RigidBodyStateEntryLayout) == 0x60u);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct physics_deactivation_override {
    enum class Access : unsigned {
        objects_array_ptr,
        objects_data_ptr,
        body_object_datum_read,
        object_ptr_read,
        obj_physics_datum_read,
        phys_array_ptr,
        phys_data_ptr,
        body_index_read,
        rigid_bodies_ptr_read,
        body_lock_state_read,
        object_type_read,
        local_zero_write,
        biped_exempt_read,
        local_zero_read,
    };

    enum class Outcome : unsigned {
        other_object_type,
        vehicle_body_locked,
        vehicle_controls_active,
        vehicle_can_deactivate,
        biped_exempt_zero,
        biped_body_locked,
        biped_guard_active,
        biped_can_deactivate,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame, std::uint32_t body) {
        using enum Access;

        frame.push_ecx();
        const std::uint32_t obj_arr = memory.load32(objects_array_ptr, objects_datum_array_global);
        const std::uint32_t obj_data = memory.load32(
            objects_data_ptr, at(obj_arr, offsetof(DatumArrayLayout, data)));
        frame.push_saved_regs(body);

        const std::uint32_t obj_datum = memory.load32(
            body_object_datum_read, at(body, offsetof(HavokRigidBodyUserLayout, object_datum)));
        const std::uint32_t obj_triple = frame.compute_obj_triple(obj_datum);
        const std::uint32_t header = obj_data + obj_triple * 4u;
        const std::uint32_t obj = memory.load32(
            object_ptr_read, at(header, offsetof(ObjectHeaderEntryLayout, object_ptr)));
        frame.set_edx_header(header);

        const std::uint32_t phys_datum = memory.load32(
            obj_physics_datum_read, at(obj, offsetof(ObjectPhysicsRefLayout, physics_datum)));
        const std::uint32_t phys_x5 = frame.compute_phys_x5(phys_datum);
        const std::uint32_t phys_arr = memory.load32(phys_array_ptr, physics_models_datum_array_global);
        const std::uint32_t phys_data = memory.load32(
            phys_data_ptr, at(phys_arr, offsetof(DatumArrayLayout, data)));
        const std::uint32_t body_idx = memory.load32(
            body_index_read, at(body, offsetof(HavokRigidBodyUserLayout, body_index)));
        const std::uint32_t phys_off = frame.shl5_ebx(phys_x5);
        const std::uint32_t bodies_ptr = memory.load32(
            rigid_bodies_ptr_read, phys_data + phys_off + offsetof(PhysicsModelInstanceLayout, rigid_bodies_ptr));
        const std::uint32_t body_off = frame.compute_body_off(body_idx);
        const std::uint32_t lock_byte = memory.load8(
            body_lock_state_read, bodies_ptr + body_off + offsetof(RigidBodyStateEntryLayout, lock_state));
        const std::uint32_t obj_type = memory.load8(
            object_type_read, at(header, offsetof(ObjectHeaderEntryLayout, object_type)));

        const bool is_locked = frame.eval_lock_and_sub_type(lock_byte, obj_type);
        memory.store8(local_zero_write, frame.local_zero_addr(), 0u);

        if (frame.type_is_biped()) {
            const std::uint32_t exempt = memory.load8(
                biped_exempt_read, at(obj, offsetof(ObjectPhysicsRefLayout, biped_exempt)));
            if (frame.is_biped_exempt(exempt)) {
                (void)memory.load8(local_zero_read, frame.local_zero_addr());
                frame.finish_biped_exempt();
                return Outcome::biped_exempt_zero;
            }
            if (frame.test_bl_nonzero(is_locked)) {
                frame.finish_true();
                return Outcome::biped_body_locked;
            }
            const std::uint32_t guard = frame.call_biped_guard();
            if (frame.test_al_nonzero(guard)) {
                frame.finish_true();
                return Outcome::biped_guard_active;
            }
            frame.finish_biped_false();
            return Outcome::biped_can_deactivate;
        }

        if (frame.dec_type_is_vehicle()) {
            if (frame.test_bl_nonzero(is_locked)) {
                frame.finish_true();
                return Outcome::vehicle_body_locked;
            }
            const std::uint32_t ctrl = frame.call_vehicle_controls();
            if (frame.test_al_nonzero(ctrl)) {
                frame.finish_true();
                return Outcome::vehicle_controls_active;
            }
            frame.finish_vehicle_false();
            return Outcome::vehicle_can_deactivate;
        }

        frame.finish_other_type();
        return Outcome::other_object_type;
    }
};

} // namespace halo2::native_physics_deactivation_override
