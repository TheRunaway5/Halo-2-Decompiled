#pragma once
// Native TU1.5 DirectSound free-block allocator constructor (38A57D).
// Initializes vtable (0x4212F4), refcount (1), global singleton [0x3911EC],
// and two self-linked circular list heads at +0x08 and +0x10. Returns this.
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_allocator_init {

inline constexpr std::uint32_t allocator_vtable_addr = 0x4212f4u;
inline constexpr std::uint32_t allocator_singleton_global = 0x3911ecu;
inline constexpr std::uint32_t initial_refcount = 1u;

struct SoundAllocatorLayout {
    std::uint32_t vtable;       // +0x00
    std::uint32_t refcount;     // +0x04
    std::uint32_t list_a_flink; // +0x08
    std::uint32_t list_a_blink; // +0x0C
    std::uint32_t list_b_flink; // +0x10
    std::uint32_t list_b_blink; // +0x14
};
static_assert(offsetof(SoundAllocatorLayout, vtable) == 0x00u);
static_assert(offsetof(SoundAllocatorLayout, refcount) == 0x04u);
static_assert(offsetof(SoundAllocatorLayout, list_a_flink) == 0x08u);
static_assert(offsetof(SoundAllocatorLayout, list_a_blink) == 0x0cu);
static_assert(offsetof(SoundAllocatorLayout, list_b_flink) == 0x10u);
static_assert(offsetof(SoundAllocatorLayout, list_b_blink) == 0x14u);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct sound_allocator_init {
    enum class Access : unsigned {
        refcount_write,
        vtable_write,
        singleton_write,
        list_a_blink_write,
        list_a_flink_write,
        list_b_blink_write,
        list_b_flink_write,
    };

    enum class Outcome : unsigned {
        constructed,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame, std::uint32_t self) {
        using enum Access;

        const std::uint32_t list_a = frame.setup_list_a(self);
        memory.store32(refcount_write, at(self, offsetof(SoundAllocatorLayout, refcount)), initial_refcount);
        memory.store32(vtable_write, at(self, offsetof(SoundAllocatorLayout, vtable)), allocator_vtable_addr);
        memory.store32(singleton_write, allocator_singleton_global, self);
        memory.store32(list_a_blink_write, at(self, offsetof(SoundAllocatorLayout, list_a_blink)), list_a);
        memory.store32(list_a_flink_write, list_a, list_a);

        const std::uint32_t list_b = frame.setup_list_b(self);
        memory.store32(list_b_blink_write, at(self, offsetof(SoundAllocatorLayout, list_b_blink)), list_b);
        memory.store32(list_b_flink_write, list_b, list_b);

        frame.finish();
        return Outcome::constructed;
    }
};

} // namespace halo2::native_sound_allocator_init
