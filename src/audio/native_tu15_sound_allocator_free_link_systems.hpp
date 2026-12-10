#pragma once
// Native TU1.5 sound allocator free-node intrusive list insertion (38A313).
// Links node ([ESP+4]) at the front of doubly-linked list list_head ([ESP+12]),
// clears node->flags (+0x0C) via RMW AND 0, stores size_bytes ([ESP+8]) into
// node->size (+0x08), and returns with stdcall RET 12.
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_allocator_free_link {

inline constexpr std::uint32_t node_arg_offset = 0x04u;
inline constexpr std::uint32_t size_arg_offset = 0x08u;
inline constexpr std::uint32_t head_arg_offset = 0x0cu;
inline constexpr std::uint32_t stack_cleanup_bytes = 12u;

struct SoundFreeNodeLayout {
    std::uint32_t next;  // +0x00
    std::uint32_t prev;  // +0x04
    std::uint32_t size;  // +0x08
    std::uint32_t flags; // +0x0C
};
static_assert(offsetof(SoundFreeNodeLayout, next) == 0x00u);
static_assert(offsetof(SoundFreeNodeLayout, prev) == 0x04u);
static_assert(offsetof(SoundFreeNodeLayout, size) == 0x08u);
static_assert(offsetof(SoundFreeNodeLayout, flags) == 0x0cu);
static_assert(sizeof(SoundFreeNodeLayout) == 0x10u);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct sound_allocator_free_link {
    enum class Access : unsigned {
        node_arg_read,
        head_arg_read,
        head_next_read,
        node_prev_write,
        node_next_write,
        old_first_prev_write,
        node_prev_reload,
        head_next_write,
        size_arg_read,
        node_flags_clear_read,
        node_flags_clear_write,
        node_size_write,
    };

    enum class Outcome : unsigned {
        linked_node,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        const std::uint32_t node = memory.load32(node_arg_read, frame.arg_addr(node_arg_offset));
        const std::uint32_t head = memory.load32(head_arg_read, frame.arg_addr(head_arg_offset));
        const std::uint32_t old_first = memory.load32(head_next_read, at(head, offsetof(SoundFreeNodeLayout, next)));
        memory.store32(node_prev_write, at(node, offsetof(SoundFreeNodeLayout, prev)), head);
        frame.move_old_first_to_ecx(old_first);
        memory.store32(node_next_write, at(node, offsetof(SoundFreeNodeLayout, next)), old_first);
        memory.store32(old_first_prev_write, at(old_first, offsetof(SoundFreeNodeLayout, prev)), node);
        const std::uint32_t prev_head = memory.load32(node_prev_reload, at(node, offsetof(SoundFreeNodeLayout, prev)));
        memory.store32(head_next_write, at(prev_head, offsetof(SoundFreeNodeLayout, next)), node);
        const std::uint32_t size = memory.load32(size_arg_read, frame.arg_addr(size_arg_offset));
        const std::uint32_t old_flags = memory.load32(
            node_flags_clear_read, at(node, offsetof(SoundFreeNodeLayout, flags)));
        const std::uint32_t zero_flags = frame.clear_flags(old_flags);
        memory.store32(node_flags_clear_write, at(node, offsetof(SoundFreeNodeLayout, flags)), zero_flags);
        memory.store32(node_size_write, at(node, offsetof(SoundFreeNodeLayout, size)), size);
        frame.finish();
        return Outcome::linked_node;
    }
};

} // namespace halo2::native_sound_allocator_free_link
