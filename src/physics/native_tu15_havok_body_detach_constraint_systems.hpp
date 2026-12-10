#pragma once
// Native TU1.5 Havok rigid-body constraint detach helper (315D10).
// Searches the rigid body's constraint pointer array ([this+0x88], length
// [this+0x8C]) for the constraint pointer argument ([ESP+4]), clears that slot
// to nullptr (or [array-4] if not found, matching original -1 fallback), and
// if the body belongs to a world ([this+8] != nullptr), tail-dispatches to
// 0x316DC0 with ECX = world and [ESP+4] = this.
#include <cstddef>
#include <cstdint>

namespace halo2::native_havok_body_detach_constraint {

inline constexpr std::uint32_t world_notify_target = 0x316dc0u;
inline constexpr std::uint32_t not_found_index = 0xffffffffu;
inline constexpr std::uint32_t stack_cleanup_bytes = 4u;

struct HavokRigidBodyLayout {
    std::byte pad_00[0x08u];
    std::uint32_t world_ptr;         // +0x08
    std::byte pad_0c[0x7cu];
    std::uint32_t constraints_data;  // +0x88
    std::int32_t constraints_count;  // +0x8C
};
static_assert(offsetof(HavokRigidBodyLayout, world_ptr) == 0x08u);
static_assert(offsetof(HavokRigidBodyLayout, constraints_data) == 0x88u);
static_assert(offsetof(HavokRigidBodyLayout, constraints_count) == 0x8cu);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct havok_body_detach_constraint {
    enum class Access : unsigned {
        count_read,
        array_ptr_search_read,
        arg_target_read,
        slot_ptr_read,
        array_ptr_clear_read,
        slot_clear_write,
        world_ptr_read,
        tail_arg_write,
    };

    enum class Outcome : unsigned {
        found_no_world,
        found_notified_world,
        not_found_no_world,
        not_found_notified_world,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame, std::uint32_t body) {
        using enum Access;

        frame.push_esi();
        const std::uint32_t count = memory.load32(
            count_read, at(body, offsetof(HavokRigidBodyLayout, constraints_count)));
        const bool positive = frame.zero_idx_test_count_and_push_edi(count);

        bool found = false;
        std::uint32_t idx = 0u;
        if (positive) {
            std::uint32_t cursor = memory.load32(
                array_ptr_search_read, at(body, offsetof(HavokRigidBodyLayout, constraints_data)));
            const std::uint32_t target = memory.load32(arg_target_read, frame.esp_off(0x0cu));
            for (;;) {
                const std::uint32_t entry = memory.load32(slot_ptr_read, cursor);
                if (frame.entry_matches(entry, target)) {
                    found = true;
                    break;
                }
                if (!frame.advance_search(idx, cursor, count)) {
                    break;
                }
            }
        }

        if (!found) {
            idx = frame.set_not_found(not_found_index);
        }

        const std::uint32_t arr_clear = memory.load32(
            array_ptr_clear_read, at(body, offsetof(HavokRigidBodyLayout, constraints_data)));
        frame.pop_edi();
        memory.store32(slot_clear_write, arr_clear + idx * 4u, 0u);

        const std::uint32_t world = memory.load32(
            world_ptr_read, at(body, offsetof(HavokRigidBodyLayout, world_ptr)));
        const bool has_world = frame.test_world_and_pop_esi(world);
        if (has_world) {
            memory.store32(tail_arg_write, frame.esp_off(4u), body);
            frame.tail_notify_world(world, world_notify_target);
            return found ? Outcome::found_notified_world : Outcome::not_found_notified_world;
        }

        frame.finish_no_world(stack_cleanup_bytes);
        return found ? Outcome::found_no_world : Outcome::not_found_no_world;
    }
};

} // namespace halo2::native_havok_body_detach_constraint
