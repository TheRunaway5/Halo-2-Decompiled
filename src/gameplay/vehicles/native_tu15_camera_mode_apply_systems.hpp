#pragma once
// Native TU1.5 camera mode apply helper (158900).
// Installs a camera mode callback into the player's director slot at
// 0x4F5514 + player_index * 0x140, resets blend weight to 1.0 (0x46A0D0) and
// transition flag, and optionally updates the slot's camera FOV/speed (+0x04)
// from globals[0x4ECC1C]->camera_table (+0xEC) selected by handler address
// (0x245EA0 dead camera, 0x245400 vehicle/track camera, or default).
#include <cstddef>
#include <cstdint>

namespace halo2::native_camera_mode_apply {

inline constexpr std::uint32_t unit_one_global = 0x46a0d0u;
inline constexpr std::uint32_t zero_float_global = 0x46a0e8u;
inline constexpr std::uint32_t director_slots_base = 0x4f5514u;
inline constexpr std::uint32_t camera_globals_enabled_global = 0x4ecc20u;
inline constexpr std::uint32_t camera_globals_ptr_global = 0x4ecc1cu;

inline constexpr std::uint32_t dead_camera_handler = 0x245ea0u;
inline constexpr std::uint32_t track_camera_handler = 0x245400u;

inline constexpr std::uint32_t director_slot_stride = 0x140u;
inline constexpr std::uint32_t stack_cleanup_bytes = 4u;

struct DirectorSlotLayout {
    std::byte pad_00[0x04u];
    float active_fov;          // +0x04
    std::byte pad_08[0x04u];
    std::uint32_t handler;     // +0x0C
    std::byte pad_10[0xf8u];
    std::uint8_t blend_active; // +0x108
    std::byte pad_109[0x03u];
    float blend_weight;        // +0x10C
};
static_assert(offsetof(DirectorSlotLayout, active_fov) == 0x04u);
static_assert(offsetof(DirectorSlotLayout, handler) == 0x0cu);
static_assert(offsetof(DirectorSlotLayout, blend_active) == 0x108u);
static_assert(offsetof(DirectorSlotLayout, blend_weight) == 0x10cu);

struct CameraGlobalsLayout {
    std::byte pad_00[0xecu];
    std::uint32_t camera_params_ptr; // +0xEC
};
static_assert(offsetof(CameraGlobalsLayout, camera_params_ptr) == 0xecu);

struct CameraParamsLayout {
    std::byte pad_00[0x08u];
    float default_fov; // +0x08
    float track_fov;   // +0x0C
    float dead_fov;    // +0x10
};
static_assert(offsetof(CameraParamsLayout, default_fov) == 0x08u);
static_assert(offsetof(CameraParamsLayout, track_fov) == 0x0cu);
static_assert(offsetof(CameraParamsLayout, dead_fov) == 0x10u);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct camera_mode_apply {
    enum class Access : unsigned {
        unit_one_read,
        apply_flag_read,
        handler_write,
        blend_weight_write,
        blend_active_write,
        camera_enabled_read,
        camera_globals_ptr_read,
        camera_params_ptr_read,
        dead_fov_read,
        track_fov_read,
        default_fov_read,
        zero_float_read,
        active_fov_write,
    };

    enum class Outcome : unsigned {
        no_fov_update,
        camera_disabled,
        dead_fov_written,
        track_fov_written,
        default_fov_written,
        fov_equals_zero_skipped,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame, std::uint32_t player_index, std::uint32_t handler) {
        using enum Access;

        const std::uint32_t one_bits = memory.load32(unit_one_read, unit_one_global);
        const std::uint32_t slot = frame.compute_slot(player_index);
        const std::uint32_t apply_flag = memory.load8(apply_flag_read, frame.esp_off(4u));
        const bool want_fov = frame.finalize_slot_and_test_flag(apply_flag);

        memory.store32(handler_write, at(slot, offsetof(DirectorSlotLayout, handler)), handler);
        memory.store32(blend_weight_write, at(slot, offsetof(DirectorSlotLayout, blend_weight)), one_bits);
        memory.store8(blend_active_write, at(slot, offsetof(DirectorSlotLayout, blend_active)), 0u);

        if (!want_fov) {
            frame.finish(stack_cleanup_bytes);
            return Outcome::no_fov_update;
        }

        const std::uint32_t enabled = memory.load32(camera_enabled_read, camera_globals_enabled_global);
        if (!frame.test_enabled(enabled)) {
            frame.finish(stack_cleanup_bytes);
            return Outcome::camera_disabled;
        }

        const bool is_dead = frame.cmp_dead_handler(handler);
        const std::uint32_t cam_globals = memory.load32(camera_globals_ptr_read, camera_globals_ptr_global);
        const std::uint32_t params = memory.load32(
            camera_params_ptr_read, at(cam_globals, offsetof(CameraGlobalsLayout, camera_params_ptr)));

        std::uint32_t fov_bits = 0u;
        Outcome selected_outcome = Outcome::default_fov_written;
        if (is_dead) {
            fov_bits = memory.load32(dead_fov_read, at(params, offsetof(CameraParamsLayout, dead_fov)));
            selected_outcome = Outcome::dead_fov_written;
        } else if (frame.cmp_track_handler(handler)) {
            fov_bits = memory.load32(track_fov_read, at(params, offsetof(CameraParamsLayout, track_fov)));
            selected_outcome = Outcome::track_fov_written;
        } else {
            fov_bits = memory.load32(default_fov_read, at(params, offsetof(CameraParamsLayout, default_fov)));
            selected_outcome = Outcome::default_fov_written;
        }

        const std::uint32_t zero_bits = memory.load32(zero_float_read, zero_float_global);
        if (!frame.compare_fov_neq_zero(fov_bits, zero_bits)) {
            frame.finish(stack_cleanup_bytes);
            return Outcome::fov_equals_zero_skipped;
        }

        memory.store32(active_fov_write, at(slot, offsetof(DirectorSlotLayout, active_fov)), fov_bits);
        frame.finish(stack_cleanup_bytes);
        return selected_outcome;
    }
};

} // namespace halo2::native_camera_mode_apply
