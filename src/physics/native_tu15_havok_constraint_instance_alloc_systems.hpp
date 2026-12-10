#pragma once
// Native TU1.5 Havok constraint instance allocator/ctor (2FBB70).
// Allocates a 0x10-byte object (tag 0x1A) via the Havok allocator at 0x48C938
// vtable[4] (+0x10), then initializes the instance header: vtable = 0x41CE80,
// size/flags = 0x10 (+4), owner = [ESP+0x10] (+8), handle_index = 0xFFFF (+0xC).
#include <cstddef>
#include <cstdint>

namespace halo2::native_havok_constraint_instance_alloc {

inline constexpr std::uint32_t havok_allocator_global = 0x48c938u;
inline constexpr std::uint32_t instance_vtable_addr = 0x41ce80u;

inline constexpr std::uint32_t alloc_size_bytes = 0x10u;
inline constexpr std::uint32_t alloc_tag = 0x1au;
inline constexpr std::uint32_t invalid_handle_u16 = 0xffffu;

struct AllocatorVtableLayout {
    std::byte pad_00[0x10u];
    std::uint32_t alloc_fn; // +0x10
};
static_assert(offsetof(AllocatorVtableLayout, alloc_fn) == 0x10u);

struct ConstraintInstanceLayout {
    std::uint32_t vtable;       // +0x00
    std::uint16_t size_word;    // +0x04
    std::byte pad_06[0x02u];
    std::uint32_t owner_ptr;    // +0x08
    std::uint16_t handle_index; // +0x0C
};
static_assert(offsetof(ConstraintInstanceLayout, vtable) == 0x00u);
static_assert(offsetof(ConstraintInstanceLayout, size_word) == 0x04u);
static_assert(offsetof(ConstraintInstanceLayout, owner_ptr) == 0x08u);
static_assert(offsetof(ConstraintInstanceLayout, handle_index) == 0x0cu);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct havok_constraint_instance_alloc {
    enum class Access : unsigned {
        allocator_ptr_read,
        allocator_vtable_read,
        allocator_alloc_fn_read,
        owner_arg_read,
        size_word_write,
        owner_ptr_write,
        handle_index_write,
        vtable_write,
    };

    enum class Outcome : unsigned {
        allocated_and_constructed,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        const std::uint32_t alloc_obj = memory.load32(allocator_ptr_read, havok_allocator_global);
        const std::uint32_t vtable = memory.load32(allocator_vtable_read, alloc_obj);
        frame.push_alloc_args(alloc_tag, alloc_size_bytes);
        const std::uint32_t alloc_fn = memory.load32(
            allocator_alloc_fn_read, at(vtable, offsetof(AllocatorVtableLayout, alloc_fn)));
        const std::uint32_t inst = frame.call_alloc(alloc_fn);

        const std::uint32_t owner = memory.load32(owner_arg_read, frame.esp_off(0x10u));
        memory.store16(size_word_write, at(inst, offsetof(ConstraintInstanceLayout, size_word)), alloc_size_bytes);
        memory.store32(owner_ptr_write, at(inst, offsetof(ConstraintInstanceLayout, owner_ptr)), owner);
        memory.store16(handle_index_write, at(inst, offsetof(ConstraintInstanceLayout, handle_index)), invalid_handle_u16);
        memory.store32(vtable_write, at(inst, offsetof(ConstraintInstanceLayout, vtable)), instance_vtable_addr);

        frame.finish();
        return Outcome::allocated_and_constructed;
    }
};

} // namespace halo2::native_havok_constraint_instance_alloc
