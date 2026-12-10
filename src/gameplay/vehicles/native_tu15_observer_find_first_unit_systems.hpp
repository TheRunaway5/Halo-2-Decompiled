#pragma once
// Native TU1.5 observer first matching unit finder (247020).
// Iterates objects with type mask 0x40 using run_bcee0 on a stack-allocated
// iterator block, returning the last visited object datum whose parent datum
// (+0x14) is invalid (0xFFFFFFFF) and whose uint16 field (+0x2C) is not 0xFFFF
// (or 0xFFFFFFFF if none matched).
#include <cstddef>
#include <cstdint>

namespace halo2::native_observer_find_first_unit {

inline constexpr std::uint32_t object_iterator_next_target = 0xbcee0u;
inline constexpr std::uint32_t iterator_sentinel_magic = 0x86868686u;
inline constexpr std::uint32_t iterator_type_mask = 0x40u;
inline constexpr std::uint32_t invalid_datum = 0xffffffffu;
inline constexpr std::uint32_t frame_alloc_bytes = 0x14u;

struct ObjectCandidateLayout {
    std::byte pad_00[0x14u];
    std::uint32_t parent_datum; // +0x14
    std::byte pad_18[0x14u];
    std::uint16_t slot_index;   // +0x2C
};
static_assert(offsetof(ObjectCandidateLayout, parent_datum) == 0x14u);
static_assert(offsetof(ObjectCandidateLayout, slot_index) == 0x2cu);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct observer_find_first_unit {
    enum class Access : unsigned {
        iter_sentinel_write,
        iter_mask_write,
        iter_flag_write,
        iter_index_write,
        iter_datum_write,
        init_obj_ptr_write,
        obj_parent_read,
        obj_slot_read,
        iter_current_datum_read,
        next_obj_ptr_write,
    };

    enum class Outcome : unsigned {
        empty_list,
        scanned_none_matched,
        scanned_matched,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        frame.prologue_alloc_and_push_iter(frame_alloc_bytes);
        memory.store32(iter_sentinel_write, frame.esp_off(0x1cu), iterator_sentinel_magic);
        memory.store32(iter_mask_write, frame.esp_off(0x10u), iterator_type_mask);
        memory.store8(iter_flag_write, frame.esp_off(0x14u), 0u);
        memory.store16(iter_index_write, frame.esp_off(0x16u), 0u);
        memory.store32(iter_datum_write, frame.esp_off(0x18u), invalid_datum);

        std::uint32_t obj = frame.call_next_initial();
        const bool any_obj = frame.test_obj_ptr(obj);
        memory.store32(init_obj_ptr_write, frame.esp_off(0x08u), obj);
        if (!any_obj) {
            frame.finish(frame_alloc_bytes);
            return Outcome::empty_list;
        }

        bool matched = false;
        for (;;) {
            const std::uint32_t parent = memory.load32(
                obj_parent_read, at(obj, offsetof(ObjectCandidateLayout, parent_datum)));
            if (frame.parent_is_invalid(parent)) {
                const std::uint32_t slot = memory.load16(
                    obj_slot_read, at(obj, offsetof(ObjectCandidateLayout, slot_index)));
                if (frame.slot_is_valid(slot)) {
                    (void)memory.load32(iter_current_datum_read, frame.esp_off(0x14u));
                    matched = true;
                }
            }
            obj = frame.call_next_loop();
            const bool more = frame.test_obj_ptr(obj);
            memory.store32(next_obj_ptr_write, frame.esp_off(0x08u), obj);
            if (!more) {
                break;
            }
        }

        frame.finish(frame_alloc_bytes);
        return matched ? Outcome::scanned_matched : Outcome::scanned_none_matched;
    }
};

} // namespace halo2::native_observer_find_first_unit
