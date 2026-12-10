#pragma once
// Native TU1.5 Havok binary-action base destructor (325AF0).
// Installs an SEH frame (0x37FF2F), sets vtables (+0 = 0x41F410, +8 = 0x41F400),
// detaches and releases both referenced rigid bodies (+0x0C and +0x10) via
// run_315d10, decrements their uint16 refcount (+6) and when 0 either restores
// refcount=1 if run_283450 returns nonzero or invokes their vtable[0](1)
// deleting destructor, then sets +8 = 0x41F3F0, calls base 0xB4150, and unwinds.
#include <cstddef>
#include <cstdint>

namespace halo2::native_havok_binary_action_destroy {

inline constexpr std::uint32_t seh_handler_addr = 0x37ff2fu;
inline constexpr std::uint32_t vtable_primary_addr = 0x41f410u;
inline constexpr std::uint32_t vtable_secondary_addr = 0x41f400u;
inline constexpr std::uint32_t vtable_base_addr = 0x41f3f0u;

inline constexpr std::uint32_t body_detach_target = 0x315d10u;
inline constexpr std::uint32_t body_keepalive_target = 0x283450u;
inline constexpr std::uint32_t action_base_dtor_target = 0xb4150u;

inline constexpr std::uint32_t local_alloc_bytes = 8u;
inline constexpr std::uint32_t epilogue_pop_bytes = 0x14u;

struct BinaryActionLayout {
    std::uint32_t vtable_primary;   // +0x00
    std::byte pad_04[0x04u];
    std::uint32_t vtable_secondary; // +0x08
    std::uint32_t body_a;           // +0x0C
    std::uint32_t body_b;           // +0x10
};
static_assert(offsetof(BinaryActionLayout, vtable_primary) == 0x00u);
static_assert(offsetof(BinaryActionLayout, vtable_secondary) == 0x08u);
static_assert(offsetof(BinaryActionLayout, body_a) == 0x0cu);
static_assert(offsetof(BinaryActionLayout, body_b) == 0x10u);

struct ReferencedBodyLayout {
    std::uint32_t vtable;    // +0x00
    std::byte pad_04[0x02u];
    std::uint16_t ref_count; // +0x06
};
static_assert(offsetof(ReferencedBodyLayout, vtable) == 0x00u);
static_assert(offsetof(ReferencedBodyLayout, ref_count) == 0x06u);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct havok_binary_action_destroy {
    enum class Access : unsigned {
        fs_prev_read,
        fs_install_write,
        self_spill_write,
        vtable_primary_write,
        vtable_secondary_write,
        body_a_ptr_read,
        seh_state1_write,
        body_a_reload_read,
        body_a_ref_dec_read,
        body_a_ref_dec_write,
        body_a_ref_zero_read,
        body_a_ref_restore_write,
        body_a_vtbl_read,
        body_a_dtor_fn_read,
        body_b_ptr_read,
        body_b_reload_read,
        body_b_ref_dec_read,
        body_b_ref_dec_write,
        body_b_ref_zero_read,
        body_b_ref_restore_write,
        body_b_vtbl_read,
        body_b_dtor_fn_read,
        vtable_base_write,
        seh_state_done_write,
        saved_seh_read,
        fs_restore_write,
    };

    enum class Outcome : unsigned {
        both_null,
        released_alive,
        kept_alive,
        deleted_body,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame, std::uint32_t self) {
        using enum Access;

        frame.push_seh_prologue(seh_handler_addr);
        const std::uint32_t prev_seh = memory.load32(fs_prev_read, frame.fs_base());
        const std::uint32_t new_seh = frame.push_prev_seh(prev_seh);
        memory.store32(fs_install_write, frame.fs_base(), new_seh);
        frame.alloc_and_save_regs(local_alloc_bytes, self);

        memory.store32(self_spill_write, frame.esp_off(0x0cu), self);
        memory.store32(vtable_primary_write, at(self, offsetof(BinaryActionLayout, vtable_primary)), vtable_primary_addr);
        memory.store32(vtable_secondary_write, at(self, offsetof(BinaryActionLayout, vtable_secondary)), vtable_secondary_addr);

        bool any_body = false;
        bool any_kept = false;
        bool any_deleted = false;

        // Body A (+0x0C)
        const std::uint32_t body_a0 = memory.load32(
            body_a_ptr_read, at(self, offsetof(BinaryActionLayout, body_a)));
        const bool has_a = frame.test_body_ptr(body_a0);
        memory.store32(seh_state1_write, frame.esp_off(0x18u), 1u);
        if (has_a) {
            any_body = true;
            frame.call_detach_a(self);
            const std::uint32_t body_a = memory.load32(
                body_a_reload_read, at(self, offsetof(BinaryActionLayout, body_a)));
            const std::uint32_t ref_a = memory.load16(
                body_a_ref_dec_read, at(body_a, offsetof(ReferencedBodyLayout, ref_count)));
            const std::uint32_t dec_a = frame.dec_refcount16(ref_a);
            memory.store16(body_a_ref_dec_write, at(body_a, offsetof(ReferencedBodyLayout, ref_count)), dec_a);
            const std::uint32_t cur_a = memory.load16(
                body_a_ref_zero_read, at(body_a, offsetof(ReferencedBodyLayout, ref_count)));
            if (frame.is_zero_u16(cur_a)) {
                if (frame.call_keepalive_a(body_a)) {
                    any_kept = true;
                    memory.store16(body_a_ref_restore_write, at(body_a, offsetof(ReferencedBodyLayout, ref_count)), 1u);
                } else {
                    any_deleted = true;
                    const std::uint32_t vtbl_a = memory.load32(
                        body_a_vtbl_read, at(body_a, offsetof(ReferencedBodyLayout, vtable)));
                    frame.prepare_delete_a(body_a);
                    const std::uint32_t fn_a = memory.load32(body_a_dtor_fn_read, vtbl_a);
                    frame.call_delete_a(fn_a);
                }
            }
        }

        // Body B (+0x10)
        const std::uint32_t body_b0 = memory.load32(
            body_b_ptr_read, at(self, offsetof(BinaryActionLayout, body_b)));
        if (frame.test_body_ptr(body_b0)) {
            any_body = true;
            frame.call_detach_b(self);
            const std::uint32_t body_b = memory.load32(
                body_b_reload_read, at(self, offsetof(BinaryActionLayout, body_b)));
            const std::uint32_t ref_b = memory.load16(
                body_b_ref_dec_read, at(body_b, offsetof(ReferencedBodyLayout, ref_count)));
            const std::uint32_t dec_b = frame.dec_refcount16(ref_b);
            memory.store16(body_b_ref_dec_write, at(body_b, offsetof(ReferencedBodyLayout, ref_count)), dec_b);
            const std::uint32_t cur_b = memory.load16(
                body_b_ref_zero_read, at(body_b, offsetof(ReferencedBodyLayout, ref_count)));
            if (frame.is_zero_u16(cur_b)) {
                if (frame.call_keepalive_b(body_b)) {
                    any_kept = true;
                    memory.store16(body_b_ref_restore_write, at(body_b, offsetof(ReferencedBodyLayout, ref_count)), 1u);
                } else {
                    any_deleted = true;
                    const std::uint32_t vtbl_b = memory.load32(
                        body_b_vtbl_read, at(body_b, offsetof(ReferencedBodyLayout, vtable)));
                    frame.prepare_delete_b(body_b);
                    const std::uint32_t fn_b = memory.load32(body_b_dtor_fn_read, vtbl_b);
                    frame.call_delete_b(fn_b);
                }
            }
        }

        frame.set_ecx_self(self);
        memory.store32(vtable_base_write, at(self, offsetof(BinaryActionLayout, vtable_secondary)), vtable_base_addr);
        memory.store32(seh_state_done_write, frame.esp_off(0x18u), 0xffffffffu);
        frame.call_action_base_dtor(action_base_dtor_target);

        const std::uint32_t saved_seh = memory.load32(saved_seh_read, frame.esp_off(0x10u));
        frame.pop_edi_esi();
        memory.store32(fs_restore_write, frame.fs_base(), saved_seh);
        frame.finish(epilogue_pop_bytes);

        if (!any_body) return Outcome::both_null;
        if (any_deleted) return Outcome::deleted_body;
        if (any_kept) return Outcome::kept_alive;
        return Outcome::released_alive;
    }
};

} // namespace halo2::native_havok_binary_action_destroy
