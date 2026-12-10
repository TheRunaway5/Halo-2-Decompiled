#pragma once
// Native TU1.5 campaign completion profile loader (192A41).
// Queries active user profile record (19236A); if bound (flags & 0x10), copies
// 0x78 dwords of campaign progress into dest (EAX) and stores profile handle
// into *EBX; otherwise zero-fills dest and sets *EBX = -1.
#include <cstddef>
#include <cstdint>

namespace halo2::native_campaign_completion_load_profile {

struct UserProfileSlotLayout {
    std::uint8_t flags;
    std::uint8_t pad0[0x17];
    std::uint32_t progress_words[0x78];
    std::uint32_t profile_handle;
};
static_assert(offsetof(UserProfileSlotLayout, flags) == 0x0u);
static_assert(offsetof(UserProfileSlotLayout, progress_words) == 0x18u);
static_assert(offsetof(UserProfileSlotLayout, profile_handle) == 0x1f8u);

inline constexpr std::uint32_t kLookupProfileTarget = 0x19236au;

struct campaign_completion_load_profile {
    enum class Access : unsigned {
        profile_flags_read,
        progress_copy_read,
        progress_copy_write,
        profile_handle_read,
        out_handle_write,
        progress_zero_write,
        out_handle_invalid_read,
        out_handle_invalid_write,
    };

    enum class Outcome : unsigned {
        profile_loaded,
        profile_missing_or_unbound,
    };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        std::uint32_t dest = port.prolog_and_dest();
        const std::uint32_t profile = port.call_lookup_profile();
        bool valid = false;
        if (port.test_profile_ptr(profile)) {
            const std::uint8_t flags = std::uint8_t(memory.load8(profile_flags_read, profile + offsetof(UserProfileSlotLayout, flags)));
            if (port.test_profile_bound(flags)) {
                valid = true;
            }
        }
        const std::uint32_t step4 = port.df_set() ? 0xfffffffcu : 4u;
        if (valid) {
            std::uint32_t src = 0u, dst = dest;
            port.begin_copy(profile, src);
            for (std::uint32_t i = 0u; i < 0x78u; ++i) {
                const std::uint32_t w = memory.load32(progress_copy_read, src);
                memory.store32(progress_copy_write, dst, w);
                port.step_movsd(src, dst, step4);
            }
            const std::uint32_t handle = memory.load32(profile_handle_read, profile + offsetof(UserProfileSlotLayout, profile_handle));
            port.restore_esi();
            memory.store32(out_handle_write, port.out_handle_ptr(), handle);
            port.finish_loaded();
            return Outcome::profile_loaded;
        }
        std::uint32_t dst = dest;
        port.begin_zero();
        for (std::uint32_t i = 0u; i < 0x78u; ++i) {
            memory.store32(progress_zero_write, dst, 0u);
            port.step_stosd(dst, step4);
        }
        const std::uint32_t cur = memory.load32(out_handle_invalid_read, port.out_handle_ptr());
        const std::uint32_t invalid = port.or_neg1(cur);
        memory.store32(out_handle_invalid_write, port.out_handle_ptr(), invalid);
        port.finish_empty();
        return Outcome::profile_missing_or_unbound;
    }
};

} // namespace halo2::native_campaign_completion_load_profile
