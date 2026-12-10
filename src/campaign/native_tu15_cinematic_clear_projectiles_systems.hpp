#pragma once
// Native TU1.5 cinematic projectile clearer (FD190).
// Checks [game_options+0x0C] (byte): if != 4, iterates all projectile objects
// (type mask 0x20) via 0xBCEE0 and deletes each via 0xBA570.
#include <cstddef>
#include <cstdint>

namespace halo2::native_cinematic_clear_projectiles {

inline constexpr std::uint32_t game_options_ptr_global = 0x4f3218u;
inline constexpr std::uint32_t object_iter_next_target = 0xbcee0u;
inline constexpr std::uint32_t object_delete_target = 0xba570u;

inline constexpr std::uint32_t skip_mode_value = 4u;
inline constexpr std::uint32_t iterator_sentinel_magic = 0x86868686u;
inline constexpr std::uint32_t projectile_type_mask = 0x20u;
inline constexpr std::uint32_t invalid_datum = 0xffffffffu;
inline constexpr std::uint32_t frame_alloc_bytes = 0x14u;

struct GameOptionsLayout {
    std::byte pad_00[0x0cu];
    std::uint8_t mode_byte; // +0x0C
};
static_assert(offsetof(GameOptionsLayout, mode_byte) == 0x0cu);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct cinematic_clear_projectiles {
    enum class Access : unsigned {
        game_options_ptr_read,
        mode_byte_read,
        iter_sentinel_write,
        iter_mask_write,
        iter_flag_write,
        iter_index_write,
        iter_datum_write,
        init_obj_ptr_write,
        iter_datum_read,
        next_obj_ptr_write,
    };

    enum class Outcome : unsigned {
        skipped_mode_four,
        empty_projectiles,
        deleted_projectiles,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        const std::uint32_t opts = memory.load32(game_options_ptr_read, game_options_ptr_global);
        const std::uint32_t mode = memory.load8(mode_byte_read, at(opts, offsetof(GameOptionsLayout, mode_byte)));
        if (frame.alloc_and_is_skip_mode(frame_alloc_bytes, mode, skip_mode_value)) {
            frame.finish(frame_alloc_bytes);
            return Outcome::skipped_mode_four;
        }

        frame.push_iter_ptr();
        memory.store32(iter_sentinel_write, frame.esp_off(0x14u), iterator_sentinel_magic);
        memory.store32(iter_mask_write, frame.esp_off(0x08u), projectile_type_mask);
        memory.store8(iter_flag_write, frame.esp_off(0x0cu), 0u);
        memory.store16(iter_index_write, frame.esp_off(0x0eu), 0u);
        memory.store32(iter_datum_write, frame.esp_off(0x10u), invalid_datum);

        std::uint32_t obj = frame.call_iter_initial(object_iter_next_target);
        const bool any = frame.test_obj_nonnull(obj);
        memory.store32(init_obj_ptr_write, frame.esp_off(0u), obj);
        if (!any) {
            frame.finish(frame_alloc_bytes);
            return Outcome::empty_projectiles;
        }

        for (;;) {
            const std::uint32_t datum = memory.load32(iter_datum_read, frame.esp_off(0x0cu));
            frame.call_delete(datum, object_delete_target);
            obj = frame.call_iter_next(object_iter_next_target);
            const bool more = frame.test_obj_nonnull(obj);
            memory.store32(next_obj_ptr_write, frame.esp_off(0u), obj);
            if (!more) {
                break;
            }
        }

        frame.finish(frame_alloc_bytes);
        return Outcome::deleted_projectiles;
    }
};

} // namespace halo2::native_cinematic_clear_projectiles
