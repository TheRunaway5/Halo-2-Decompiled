#pragma once
// Native TU1.5 sound COM/reference-counted release helper (383E0A).
// Loads refcount at [obj+4]; if nonzero, decrements it and stores it back.
// When the decremented count reaches zero, invokes vtable[3](obj) (+0x0C) and
// returns 0; otherwise reloads and returns [obj+4] (stdcall RET 4).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_com_ref_release {

inline constexpr std::uint32_t stack_cleanup_bytes = 4u;

struct RefCountedLayout {
    std::uint32_t vtable;    // +0x00
    std::uint32_t ref_count; // +0x04
};
static_assert(offsetof(RefCountedLayout, vtable) == 0x00u);
static_assert(offsetof(RefCountedLayout, ref_count) == 0x04u);

struct RefVtableLayout {
    std::byte pad_00[0x0cu];
    std::uint32_t destroy_fn; // +0x0C
};
static_assert(offsetof(RefVtableLayout, destroy_fn) == 0x0cu);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct sound_com_ref_release {
    enum class Access : unsigned {
        obj_arg_read,
        ref_count_read,
        ref_count_write,
        vtable_read,
        destroy_fn_read,
        remaining_ref_read,
    };

    enum class Outcome : unsigned {
        already_zero,
        decremented_alive,
        destroyed_at_zero,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        const std::uint32_t obj = memory.load32(obj_arg_read, frame.esp_off(4u));
        const std::uint32_t count = memory.load32(ref_count_read, at(obj, offsetof(RefCountedLayout, ref_count)));
        if (!frame.test_nonzero_count(count)) {
            (void)memory.load32(remaining_ref_read, at(obj, offsetof(RefCountedLayout, ref_count)));
            frame.finish(stack_cleanup_bytes);
            return Outcome::already_zero;
        }

        const std::uint32_t dec = frame.dec_count(count);
        memory.store32(ref_count_write, at(obj, offsetof(RefCountedLayout, ref_count)), dec);
        if (frame.is_zero_flag()) {
            const std::uint32_t vtbl = memory.load32(vtable_read, at(obj, offsetof(RefCountedLayout, vtable)));
            frame.push_obj_arg(obj);
            const std::uint32_t fn = memory.load32(
                destroy_fn_read, at(vtbl, offsetof(RefVtableLayout, destroy_fn)));
            frame.call_destroy_and_zero(fn);
            frame.finish(stack_cleanup_bytes);
            return Outcome::destroyed_at_zero;
        }

        (void)memory.load32(remaining_ref_read, at(obj, offsetof(RefCountedLayout, ref_count)));
        frame.finish(stack_cleanup_bytes);
        return Outcome::decremented_alive;
    }
};

} // namespace halo2::native_sound_com_ref_release
