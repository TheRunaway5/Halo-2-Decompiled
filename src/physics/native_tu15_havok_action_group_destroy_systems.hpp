#pragma once
// Native TU1.5 Havok action-group destructor (31F660).
// Installs an SEH frame (0x37FCDE), frees three optional heap-owned hkArray
// buffers (at +0x90/+0x98 stride 0x1C, +0x34/+0x3C stride 0x20, and
// +0x20/+0x28 stride 1) via the Havok allocator at 0x48C938 vtable[5] (+0x14)
// whenever their capacity-and-flags sign bit (DONT_DEALLOCATE_FLAG) is clear,
// destroys the binary action base via 0x325AF0, and unwinds SEH.
#include <cstddef>
#include <cstdint>

namespace halo2::native_havok_action_group_destroy {

inline constexpr std::uint32_t seh_handler_addr = 0x37fcdeu;
inline constexpr std::uint32_t havok_allocator_global = 0x48c938u;
inline constexpr std::uint32_t base_dtor_target = 0x325af0u;

inline constexpr std::uint32_t capacity_mask = 0x7fffffffu;
inline constexpr std::uint32_t dealloc_tag = 0x12u;
inline constexpr std::uint32_t array_c_elem_stride = 0x1cu;
inline constexpr std::uint32_t array_b_elem_shift = 5u;
inline constexpr std::uint32_t epilogue_pop_bytes = 0x10u;

struct AllocatorVtableLayout {
    std::byte pad_00[0x14u];
    std::uint32_t free_fn; // +0x14
};
static_assert(offsetof(AllocatorVtableLayout, free_fn) == 0x14u);

struct ActionGroupLayout {
    std::byte pad_00[0x20u];
    std::uint32_t array_a_data;  // +0x20
    std::byte pad_24[0x04u];
    std::uint32_t array_a_cap;   // +0x28
    std::byte pad_2c[0x08u];
    std::uint32_t array_b_data;  // +0x34
    std::byte pad_38[0x04u];
    std::uint32_t array_b_cap;   // +0x3C
    std::byte pad_40[0x50u];
    std::uint32_t array_c_data;  // +0x90
    std::byte pad_94[0x04u];
    std::uint32_t array_c_cap;   // +0x98
};
static_assert(offsetof(ActionGroupLayout, array_a_data) == 0x20u);
static_assert(offsetof(ActionGroupLayout, array_a_cap) == 0x28u);
static_assert(offsetof(ActionGroupLayout, array_b_data) == 0x34u);
static_assert(offsetof(ActionGroupLayout, array_b_cap) == 0x3cu);
static_assert(offsetof(ActionGroupLayout, array_c_data) == 0x90u);
static_assert(offsetof(ActionGroupLayout, array_c_cap) == 0x98u);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct havok_action_group_destroy {
    enum class Access : unsigned {
        fs_prev_read,
        fs_install_write,
        self_spill_write,
        arr_c_cap_read,
        seh_state2_write,
        arr_c_data_read,
        arr_c_alloc_read,
        arr_c_vtbl_read,
        arr_c_free_fn_read,
        arr_b_cap_read,
        seh_state1_write,
        arr_b_data_read,
        arr_b_alloc_read,
        arr_b_vtbl_read,
        arr_b_free_fn_read,
        arr_a_cap_read,
        seh_state0_write,
        arr_a_data_read,
        arr_a_alloc_read,
        arr_a_vtbl_read,
        arr_a_free_fn_read,
        seh_state_done_write,
        saved_seh_read,
        fs_restore_write,
    };

    enum class Outcome : unsigned {
        freed_none,
        freed_partial,
        freed_all_three,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame, std::uint32_t self) {
        using enum Access;

        frame.push_seh_prologue(seh_handler_addr);
        const std::uint32_t prev_seh = memory.load32(fs_prev_read, frame.fs_base());
        const std::uint32_t new_seh = frame.push_prev_seh(prev_seh);
        memory.store32(fs_install_write, frame.fs_base(), new_seh);
        frame.save_self_and_regs(self);
        memory.store32(self_spill_write, frame.esp_off(0x08u), self);

        unsigned freed = 0u;

        // Array C (+0x90 / +0x98, stride 0x1C)
        const std::uint32_t cap_c = memory.load32(
            arr_c_cap_read, at(self, offsetof(ActionGroupLayout, array_c_cap)));
        const bool own_c = frame.test_owned_cap(cap_c);
        memory.store32(seh_state2_write, frame.esp_off(0x14u), 2u);
        if (own_c) {
            const std::uint32_t data_c = memory.load32(
                arr_c_data_read, at(self, offsetof(ActionGroupLayout, array_c_data)));
            const std::uint32_t alloc_c = memory.load32(arr_c_alloc_read, havok_allocator_global);
            const std::uint32_t vtbl_c = memory.load32(arr_c_vtbl_read, alloc_c);
            frame.prepare_free_c(cap_c, capacity_mask, array_c_elem_stride, dealloc_tag, data_c);
            const std::uint32_t free_c = memory.load32(
                arr_c_free_fn_read, at(vtbl_c, offsetof(AllocatorVtableLayout, free_fn)));
            frame.call_free_c(free_c);
            ++freed;
        }

        // Array B (+0x34 / +0x3C, stride 32)
        const std::uint32_t cap_b = memory.load32(
            arr_b_cap_read, at(self, offsetof(ActionGroupLayout, array_b_cap)));
        const bool own_b = frame.test_owned_cap(cap_b);
        memory.store8(seh_state1_write, frame.esp_off(0x14u), 1u);
        if (own_b) {
            const std::uint32_t data_b = memory.load32(
                arr_b_data_read, at(self, offsetof(ActionGroupLayout, array_b_data)));
            const std::uint32_t alloc_b = memory.load32(arr_b_alloc_read, havok_allocator_global);
            const std::uint32_t vtbl_b = memory.load32(arr_b_vtbl_read, alloc_b);
            frame.prepare_free_b(cap_b, capacity_mask, array_b_elem_shift, dealloc_tag, data_b);
            const std::uint32_t free_b = memory.load32(
                arr_b_free_fn_read, at(vtbl_b, offsetof(AllocatorVtableLayout, free_fn)));
            frame.call_free_b(free_b);
            ++freed;
        }

        // Array A (+0x20 / +0x28, stride 1)
        const std::uint32_t cap_a = memory.load32(
            arr_a_cap_read, at(self, offsetof(ActionGroupLayout, array_a_cap)));
        const bool own_a = frame.test_owned_cap(cap_a);
        memory.store8(seh_state0_write, frame.esp_off(0x14u), 0u);
        if (own_a) {
            const std::uint32_t data_a = memory.load32(
                arr_a_data_read, at(self, offsetof(ActionGroupLayout, array_a_data)));
            const std::uint32_t alloc_a = memory.load32(arr_a_alloc_read, havok_allocator_global);
            const std::uint32_t vtbl_a = memory.load32(arr_a_vtbl_read, alloc_a);
            frame.prepare_free_a(cap_a, capacity_mask, dealloc_tag, data_a);
            const std::uint32_t free_a = memory.load32(
                arr_a_free_fn_read, at(vtbl_a, offsetof(AllocatorVtableLayout, free_fn)));
            frame.call_free_a(free_a);
            ++freed;
        }

        frame.set_ecx_self(self);
        memory.store32(seh_state_done_write, frame.esp_off(0x14u), 0xffffffffu);
        frame.call_base_dtor(base_dtor_target);

        const std::uint32_t saved_seh = memory.load32(saved_seh_read, frame.esp_off(0x0cu));
        frame.pop_edi_esi();
        memory.store32(fs_restore_write, frame.fs_base(), saved_seh);
        frame.finish(epilogue_pop_bytes);

        if (freed == 0u) return Outcome::freed_none;
        if (freed == 3u) return Outcome::freed_all_three;
        return Outcome::freed_partial;
    }
};

} // namespace halo2::native_havok_action_group_destroy
