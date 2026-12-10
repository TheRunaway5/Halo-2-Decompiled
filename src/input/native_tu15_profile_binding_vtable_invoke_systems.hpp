#pragma once
// Native TU1.5 profile binding COM vtable dispatcher (33C971).
// Looks up binding entry at [obj + 0x28 + idx*4]; if non-null, selects primary
// target object at [obj + 0x48] or fallback at [obj + 0x44] and invokes its
// vtable method at offset +0x54 with (entry, arg2), else returns E_FAIL (0x80004005).
#include <cstddef>
#include <cstdint>

namespace halo2::native_profile_binding_vtable_invoke {

struct ProfileBindingHost {
    std::byte pad0[0x28];
    std::uint32_t entries[7];
    std::uint32_t fallback_target;
    std::uint32_t primary_target;
};
static_assert(offsetof(ProfileBindingHost, entries) == 0x28u);
static_assert(offsetof(ProfileBindingHost, fallback_target) == 0x44u);
static_assert(offsetof(ProfileBindingHost, primary_target) == 0x48u);

struct ComObject {
    std::uint32_t vtable;
};
static_assert(offsetof(ComObject, vtable) == 0x0u);

struct profile_binding_vtable_invoke {
    static constexpr std::uint32_t vtable_method_offset = 0x54u;
    static constexpr std::uint32_t e_fail = 0x80004005u;
    static constexpr std::uint32_t pop_bytes = 12u;

    enum class Access : unsigned {
        arg_host_read,
        arg_index_read,
        entry_read,
        primary_check_read,
        primary_load_read,
        fallback_check_read,
        fallback_load_read,
        arg_param_read,
        target_vtable_read,
        vtable_method_read,
    };

    enum class Outcome : unsigned {
        entry_null,
        both_targets_null,
        invoked_primary_48,
        invoked_fallback_44,
    };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        const std::uint32_t sp = port.esp_val();
        const std::uint32_t host = memory.load32(arg_host_read, sp + 4u);
        const std::uint32_t idx = memory.load32(arg_index_read, sp + 8u);
        const std::uint32_t entry = memory.load32(
            entry_read, host + std::uint32_t(offsetof(ProfileBindingHost, entries)) + idx * 4u);
        if (!port.is_nonzero32(entry)) {
            port.set_fail_and_finish(e_fail, pop_bytes);
            return Outcome::entry_null;
        }

        const std::uint32_t primary_addr = host + std::uint32_t(offsetof(ProfileBindingHost, primary_target));
        const std::uint32_t primary_chk = memory.load32(primary_check_read, primary_addr);
        std::uint32_t target_obj = 0u;
        Outcome outcome = Outcome::invoked_primary_48;
        if (port.is_nonzero_cmp0(primary_chk, 0x33c985u)) {
            target_obj = memory.load32(primary_load_read, primary_addr);
        } else {
            const std::uint32_t fallback_addr = host + std::uint32_t(offsetof(ProfileBindingHost, fallback_target));
            const std::uint32_t fallback_chk = memory.load32(fallback_check_read, fallback_addr);
            if (!port.is_nonzero_cmp0(fallback_chk, 0x33c99cu)) {
                port.set_fail_and_finish(e_fail, pop_bytes);
                return Outcome::both_targets_null;
            }
            target_obj = memory.load32(fallback_load_read, fallback_addr);
            port.at(0x33c9a1u);
            outcome = Outcome::invoked_fallback_44;
        }

        const std::uint32_t arg2 = memory.load32(arg_param_read, sp + 0xcu);
        port.push_arg2(arg2);
        const std::uint32_t vtable = memory.load32(
            target_vtable_read, target_obj + std::uint32_t(offsetof(ComObject, vtable)));
        port.push_entry_and_set_this(entry, target_obj);
        const std::uint32_t method = memory.load32(vtable_method_read, vtable + vtable_method_offset);
        port.call_method(method);
        port.finish(pop_bytes);
        return outcome;
    }
};
} // namespace halo2::native_profile_binding_vtable_invoke
