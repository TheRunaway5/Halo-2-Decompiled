#pragma once
// Native TU1.5 unit damage detach / knockback check (1F5620).
// Clears attachment fields (+0x14/+0x18) on the incoming damage record ECX,
// exits early when object bit 6 at +0xC0 is set, otherwise resolves the
// unit's secondary table entry (stride 0xA0 from 0x52BE5C), queries 0x10EEB0,
// optionally computes velocity magnitude squared (0xB9770, 0x1CD6A0) against
// 0x46A0EC to trigger 0xBBBC0/0xB9390/0xBDA50, and finalizes with 0xBA8C0
// and 0x1D9F10.
#include <cstddef>
#include <cstdint>

namespace halo2::native_unit_damage_detach {

inline constexpr std::uint32_t stack_frame_size = 0x0cu;
inline constexpr std::uint32_t unit_arg_offset = 0x14u;
inline constexpr std::uint32_t object_headers_global = 0x4ecbd0u;
inline constexpr std::uint32_t secondary_array_global = 0x52be5cu;
inline constexpr std::uint32_t speed_sq_threshold_global = 0x46a0ecu;

inline constexpr std::uint32_t query_detach_target = 0x10eeb0u;
inline constexpr std::uint32_t get_velocity_target = 0xb9770u;
inline constexpr std::uint32_t adjust_velocity_target = 0x1cd6a0u;
inline constexpr std::uint32_t notify_impulse_target = 0xbbbc0u;
inline constexpr std::uint32_t release_state_target = 0xb9390u;
inline constexpr std::uint32_t wake_physics_target = 0xbda50u;
inline constexpr std::uint32_t finalize_object_target = 0xba8c0u;
inline constexpr std::uint32_t finalize_entry_target = 0x1d9f10u;

inline constexpr std::uint32_t datum_index_mask = 0xffffu;
inline constexpr std::uint32_t invalid_datum = 0xffffffffu;
inline constexpr std::uint32_t object_flag_bit6_shift = 6u;
inline constexpr std::uint32_t secondary_stride_shift = 5u;

struct DataArrayLayout {
    std::byte header[0x44u];
    std::uint32_t elements;
};
static_assert(offsetof(DataArrayLayout, elements) == 0x44u);

struct ObjectHeaderEntryLayout {
    std::byte header[0x08u];
    std::uint32_t object_ptr;
};
static_assert(offsetof(ObjectHeaderEntryLayout, object_ptr) == 0x08u);

struct DamageRecordLayout {
    std::byte header[0x14u];
    std::uint32_t slot_a;
    std::uint32_t slot_b;
};
static_assert(offsetof(DamageRecordLayout, slot_a) == 0x14u);
static_assert(offsetof(DamageRecordLayout, slot_b) == 0x18u);

struct UnitObjectLayout {
    std::byte header[0xb4u];
    std::uint32_t secondary_datum;
    std::byte mid[0x08u];
    std::uint8_t flags_c0;
};
static_assert(offsetof(UnitObjectLayout, secondary_datum) == 0xb4u);
static_assert(offsetof(UnitObjectLayout, flags_c0) == 0xc0u);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct unit_damage_detach {
    enum class Access : unsigned {
        object_headers_ptr,
        object_headers_data,
        unit_datum_arg,
        object_ptr_read,
        damage_slot_a_write,
        damage_slot_b_write,
        object_flags_read,
        secondary_datum_read,
        secondary_array_ptr,
        secondary_data_ptr,
        vel_x_read,
        vel_y_read,
        vel_z_read,
        speed_thresh_read,
    };

    enum class Outcome : unsigned {
        flag_bit6_set,
        query_false,
        velocity_le_threshold,
        velocity_above_threshold,
    };

    struct Kept {
        std::uint32_t ebp_val;
        std::uint32_t esi_val;
        std::uint32_t edi_val;
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame, std::uint32_t damage_rec) {
        using enum Access;

        const std::uint32_t obj_arr = memory.load32(object_headers_ptr, object_headers_global);
        const std::uint32_t obj_data = memory.load32(object_headers_data, at(obj_arr, offsetof(DataArrayLayout, elements)));
        frame.sub_frame_and_push_ebp();
        const std::uint32_t unit_datum = memory.load32(unit_datum_arg, frame.esp_offset(unit_arg_offset));
        const std::uint32_t entry_words = frame.compute_object_header_index(unit_datum);
        const std::uint32_t obj_ptr = memory.load32(
            object_ptr_read, at(obj_data + entry_words * 4u, offsetof(ObjectHeaderEntryLayout, object_ptr)));
        const std::uint32_t invalid = frame.set_invalid_edx();
        memory.store32(damage_slot_a_write, at(damage_rec, offsetof(DamageRecordLayout, slot_a)), invalid);
        memory.store32(damage_slot_b_write, at(damage_rec, offsetof(DamageRecordLayout, slot_b)), invalid);

        const std::uint32_t flags_byte = memory.load8(
            object_flags_read, at(obj_ptr, offsetof(UnitObjectLayout, flags_c0)));
        if (frame.test_bit6_set(flags_byte)) {
            frame.epilogue_no_esi();
            return Outcome::flag_bit6_set;
        }

        const std::uint32_t sec_datum = memory.load32(
            secondary_datum_read, at(obj_ptr, offsetof(UnitObjectLayout, secondary_datum)));
        const std::uint32_t sec_arr = memory.load32(secondary_array_ptr, secondary_array_global);
        frame.push_esi_and_mul5(sec_datum);
        const std::uint32_t sec_data = memory.load32(
            secondary_data_ptr, at(sec_arr, offsetof(DataArrayLayout, elements)));
        frame.finish_secondary_ptr(sec_data);

        Kept kept{unit_datum, 0u, 0u};
        const bool proceed = frame.call_query_detach(unit_datum, kept);
        Outcome outcome = Outcome::query_false;

        if (proceed) {
            frame.push_ebx_edi_and_call_velocity(kept);
            frame.call_adjust_velocity(kept);

            const std::uint32_t vx = memory.load32(vel_x_read, frame.esp_offset(0x10u));
            frame.square_x(vx);
            const std::uint32_t vy = memory.load32(vel_y_read, frame.esp_offset(0x14u));
            frame.square_y(vy);
            const std::uint32_t vz = memory.load32(vel_z_read, frame.esp_offset(0x18u));
            frame.accum_z(vz);
            const std::uint32_t thresh = memory.load32(speed_thresh_read, speed_sq_threshold_global);
            const bool above = frame.compare_and_pop_ebx_edi(thresh);
            if (!above) {
                outcome = Outcome::velocity_le_threshold;
            } else {
                frame.call_impulse_chain(kept);
                outcome = Outcome::velocity_above_threshold;
            }
        }

        frame.call_finalize_and_epilogue(kept);
        return outcome;
    }
};

} // namespace halo2::native_unit_damage_detach
