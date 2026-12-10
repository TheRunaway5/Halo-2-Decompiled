#pragma once
// Native TU1.5 vehicle active-control deactivation check (F20C0).
// Looks up a vehicle object (objects_datum_array[EAX & 0xFFFF]) and its tag
// definition (tag_instances[obj->tag_datum & 0xFFFF]), then tests five control
// bits in veh_def->flags (+0x1EC):
//   bit 0: obj+0x354 != 0.0f || obj+0x38B != 0xFF
//   bit 1: obj+0x35C != 0.0f
//   bit 2: obj+0x25C != 0.0f
//   bit 3: obj+0x260 != 0.0f
//   bit 5: obj+0x358 != 0.0f
// Returns EAX = 1 if any enabled control is active, otherwise 0.
#include <cstddef>
#include <cstdint>

namespace halo2::native_vehicle_active_controls_check {

inline constexpr std::uint32_t objects_datum_array_global = 0x4ecbd0u;
inline constexpr std::uint32_t tag_instances_global = 0x4f0414u;
inline constexpr std::uint8_t inactive_aux_byte = 0xffu;

struct DatumArrayLayout {
    std::byte pad_00[0x44u];
    std::uint32_t data; // +0x44
};
static_assert(offsetof(DatumArrayLayout, data) == 0x44u);

struct ObjectHeaderEntryLayout {
    std::byte pad_00[0x08u];
    std::uint32_t object_ptr; // +0x08
};
static_assert(offsetof(ObjectHeaderEntryLayout, object_ptr) == 0x08u);
static_assert(sizeof(ObjectHeaderEntryLayout) == 0x0cu);

struct TagInstanceLayout {
    std::byte pad_00[0x08u];
    std::uint32_t definition_ptr; // +0x08
    std::uint32_t pad_0c;
};
static_assert(offsetof(TagInstanceLayout, definition_ptr) == 0x08u);
static_assert(sizeof(TagInstanceLayout) == 0x10u);

struct VehicleDefinitionLayout {
    std::byte pad_00[0x1ecu];
    std::uint32_t control_flags; // +0x1EC
};
static_assert(offsetof(VehicleDefinitionLayout, control_flags) == 0x1ecu);

struct VehicleObjectLayout {
    std::uint32_t tag_datum;     // +0x00
    std::byte pad_04[0x258u];
    float control_25c;           // +0x25C
    float control_260;           // +0x260
    std::byte pad_264[0xf0u];
    float control_354;           // +0x354
    float control_358;           // +0x358
    float control_35c;           // +0x35C
    std::byte pad_360[0x2bu];
    std::uint8_t aux_state_38b;  // +0x38B
};
static_assert(offsetof(VehicleObjectLayout, tag_datum) == 0x00u);
static_assert(offsetof(VehicleObjectLayout, control_25c) == 0x25cu);
static_assert(offsetof(VehicleObjectLayout, control_260) == 0x260u);
static_assert(offsetof(VehicleObjectLayout, control_354) == 0x354u);
static_assert(offsetof(VehicleObjectLayout, control_358) == 0x358u);
static_assert(offsetof(VehicleObjectLayout, control_35c) == 0x35cu);
static_assert(offsetof(VehicleObjectLayout, aux_state_38b) == 0x38bu);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct vehicle_active_controls_check {
    enum class Access : unsigned {
        objects_array_ptr,
        objects_data_ptr,
        object_ptr_read,
        obj_tag_datum_read,
        tag_instances_ptr,
        veh_def_ptr_read,
        flags_byte0_read,
        control_354_read,
        aux_state_38b_read,
        flags_dword_read,
        control_35c_read,
        control_25c_read,
        control_260_read,
        control_358_read,
    };

    enum class Outcome : unsigned {
        active_bit0_float,
        active_bit0_aux,
        active_bit1,
        active_bit2,
        active_bit3,
        active_bit5,
        inactive,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame, std::uint32_t vehicle_datum) {
        using enum Access;

        const std::uint32_t obj_arr = memory.load32(objects_array_ptr, objects_datum_array_global);
        const std::uint32_t obj_data = memory.load32(
            objects_data_ptr, at(obj_arr, offsetof(DatumArrayLayout, data)));
        const std::uint32_t triple = frame.zero_xmm0_and_obj_triple(vehicle_datum);
        const std::uint32_t obj = memory.load32(
            object_ptr_read, obj_data + triple * 4u + offsetof(ObjectHeaderEntryLayout, object_ptr));
        const std::uint32_t obj_tag = memory.load32(
            obj_tag_datum_read, at(obj, offsetof(VehicleObjectLayout, tag_datum)));
        const std::uint32_t tags = memory.load32(tag_instances_ptr, tag_instances_global);
        const std::uint32_t tag_off = frame.compute_tag_off(obj_tag);
        const std::uint32_t veh_def = memory.load32(
            veh_def_ptr_read, tags + tag_off + offsetof(TagInstanceLayout, definition_ptr));

        const std::uint32_t fl0 = memory.load8(
            flags_byte0_read, at(veh_def, offsetof(VehicleDefinitionLayout, control_flags)));
        if (frame.test_bit0(fl0)) {
            const std::uint32_t c354 = memory.load32(
                control_354_read, at(obj, offsetof(VehicleObjectLayout, control_354)));
            if (frame.scalar_nonzero_ucomiss(c354)) {
                frame.finish_true();
                return Outcome::active_bit0_float;
            }
            const std::uint32_t aux = memory.load8(
                aux_state_38b_read, at(obj, offsetof(VehicleObjectLayout, aux_state_38b)));
            if (frame.aux_byte_active(aux)) {
                frame.finish_true();
                return Outcome::active_bit0_aux;
            }
        }

        const std::uint32_t fl = memory.load32(
            flags_dword_read, at(veh_def, offsetof(VehicleDefinitionLayout, control_flags)));

        if (frame.test_shifted_bit_eax(fl, 1u)) {
            const std::uint32_t c35c = memory.load32(
                control_35c_read, at(obj, offsetof(VehicleObjectLayout, control_35c)));
            if (frame.scalar_nonzero_ucomiss(c35c)) {
                frame.finish_true();
                return Outcome::active_bit1;
            }
        }

        if (frame.test_shifted_bit_eax(fl, 2u)) {
            const std::uint32_t c25c = memory.load32(
                control_25c_read, at(obj, offsetof(VehicleObjectLayout, control_25c)));
            if (frame.scalar_nonzero_ucomiss(c25c)) {
                frame.finish_true();
                return Outcome::active_bit2;
            }
        }

        if (frame.test_shifted_bit_eax(fl, 3u)) {
            const std::uint32_t c260 = memory.load32(
                control_260_read, at(obj, offsetof(VehicleObjectLayout, control_260)));
            if (frame.scalar_nonzero_ucomiss(c260)) {
                frame.finish_true();
                return Outcome::active_bit3;
            }
        }

        if (frame.test_bit5_edx(fl)) {
            const std::uint32_t c358 = memory.load32(
                control_358_read, at(obj, offsetof(VehicleObjectLayout, control_358)));
            if (frame.scalar_nonzero_ucomiss(c358)) {
                frame.finish_true();
                return Outcome::active_bit5;
            }
        }

        frame.finish_false();
        return Outcome::inactive;
    }
};

} // namespace halo2::native_vehicle_active_controls_check
