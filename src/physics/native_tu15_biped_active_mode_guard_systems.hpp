#pragma once
// Native TU1.5 biped active-mode deactivation guard (E7790).
// Looks up the unit object at objects_datum_array[EAX & 0xFFFF], checks byte
// +0x3DC (biped physics mode == 1), and either tail-jumps to 0xE65A0 or
// returns AL = 0.
#include <cstddef>
#include <cstdint>

namespace halo2::native_biped_active_mode_guard {

inline constexpr std::uint32_t objects_datum_array_global = 0x4ecbd0u;
inline constexpr std::uint32_t active_motion_check_target = 0xe65a0u;
inline constexpr std::uint8_t active_biped_mode = 1u;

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

struct BipedModeLayout {
    std::byte pad_00[0x3dcu];
    std::uint8_t physics_mode; // +0x3DC
};
static_assert(offsetof(BipedModeLayout, physics_mode) == 0x3dcu);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct biped_active_mode_guard {
    enum class Access : unsigned {
        objects_array_ptr,
        objects_data_ptr,
        object_ptr_read,
        biped_mode_read,
    };

    enum class Outcome : unsigned {
        forwarded_active_mode,
        inactive_mode_false,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame, std::uint32_t unit_datum) {
        using enum Access;

        frame.push_ebx_esi();
        const std::uint32_t arr = memory.load32(objects_array_ptr, objects_datum_array_global);
        const std::uint32_t data = memory.load32(objects_data_ptr, at(arr, offsetof(DatumArrayLayout, data)));
        const std::uint32_t triple = frame.compute_obj_triple(unit_datum);
        const std::uint32_t obj = memory.load32(
            object_ptr_read, data + triple * 4u + offsetof(ObjectHeaderEntryLayout, object_ptr));
        const std::uint32_t mode = memory.load8(
            biped_mode_read, at(obj, offsetof(BipedModeLayout, physics_mode)));
        if (frame.check_active_mode_and_restore(mode)) {
            frame.tail_enter_active_check();
            return Outcome::forwarded_active_mode;
        }
        frame.finish_false();
        return Outcome::inactive_mode_false;
    }
};

} // namespace halo2::native_biped_active_mode_guard
