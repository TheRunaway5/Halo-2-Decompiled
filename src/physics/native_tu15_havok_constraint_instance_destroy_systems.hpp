#pragma once
// Native TU1.5 Havok constraint instance destroyer (2FBB10).
// Checks the instance's uint16 slot/reference handle (+0x0C): if not 0xFFFF,
// notifies owner ([this+8])->vtable[2](handle). Then invokes this->vtable[0](1)
// (scalar deleting destructor).
#include <cstddef>
#include <cstdint>

namespace halo2::native_havok_constraint_instance_destroy {

inline constexpr std::uint32_t invalid_handle_u16 = 0xffffu;
inline constexpr std::uint32_t delete_flag_scalar = 1u;

struct ConstraintInstanceLayout {
    std::uint32_t vtable;       // +0x00
    std::byte pad_04[0x04u];
    std::uint32_t owner_ptr;    // +0x08
    std::uint16_t handle_index; // +0x0C
};
static_assert(offsetof(ConstraintInstanceLayout, vtable) == 0x00u);
static_assert(offsetof(ConstraintInstanceLayout, owner_ptr) == 0x08u);
static_assert(offsetof(ConstraintInstanceLayout, handle_index) == 0x0cu);

struct OwnerVtableLayout {
    std::byte pad_00[0x08u];
    std::uint32_t release_handle_fn; // +0x08
};
static_assert(offsetof(OwnerVtableLayout, release_handle_fn) == 0x08u);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct havok_constraint_instance_destroy {
    enum class Access : unsigned {
        handle_read,
        owner_ptr_read,
        owner_vtable_read,
        owner_release_fn_read,
        self_vtable_read,
        self_dtor_fn_read,
    };

    enum class Outcome : unsigned {
        destroyed_without_release,
        released_and_destroyed,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame, std::uint32_t self) {
        using enum Access;

        frame.prologue_save_self(self);
        const std::uint32_t handle = memory.load16(
            handle_read, at(self, offsetof(ConstraintInstanceLayout, handle_index)));

        Outcome outcome = Outcome::destroyed_without_release;
        if (frame.handle_is_valid(handle, invalid_handle_u16)) {
            const std::uint32_t owner = memory.load32(
                owner_ptr_read, at(self, offsetof(ConstraintInstanceLayout, owner_ptr)));
            const std::uint32_t owner_vtbl = memory.load32(owner_vtable_read, owner);
            frame.push_handle_arg(handle);
            const std::uint32_t release_fn = memory.load32(
                owner_release_fn_read, at(owner_vtbl, offsetof(OwnerVtableLayout, release_handle_fn)));
            frame.call_owner_release(release_fn);
            outcome = Outcome::released_and_destroyed;
        }

        const std::uint32_t self_vtbl = memory.load32(
            self_vtable_read, at(self, offsetof(ConstraintInstanceLayout, vtable)));
        frame.prepare_dtor_call(self, delete_flag_scalar);
        const std::uint32_t dtor_fn = memory.load32(self_dtor_fn_read, self_vtbl);
        frame.call_self_dtor(dtor_fn);
        frame.finish();
        return outcome;
    }
};

} // namespace halo2::native_havok_constraint_instance_destroy
