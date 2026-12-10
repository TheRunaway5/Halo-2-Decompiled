#pragma once
// Native TU1.5 active profile user remover (21DCB0).
// Linearly searches the active-user array at 0x56B004 (count at 0x56B000,
// stride 0x44 bytes) for target_id (EAX, ignoring -1 entries); if found and
// not the final slot, swaps the last entry into place (0x11 dwords, DF aware),
// and decrements the count at 0x56B000.
#include <cstddef>
#include <cstdint>

namespace halo2::native_profile_binding_remove_active_user {

struct ActiveUserEntry {
    std::uint32_t user_id;
    std::uint32_t words[0x10];
};
static_assert(offsetof(ActiveUserEntry, user_id) == 0x0u);
static_assert(sizeof(ActiveUserEntry) == 0x44u);

struct profile_binding_remove_active_user {
    static constexpr std::uint32_t count_global = 0x56b000u;
    static constexpr std::uint32_t array_base = 0x56b004u;
    static constexpr std::uint32_t entry_dwords = 0x11u;
    static constexpr std::uint32_t invalid_id = 0xffffffffu;

    enum class Access : unsigned {
        count_init_read,
        entry_id_read,
        entry_copy_read,
        entry_copy_write,
        count_reload_read,
        count_dec_write,
    };

    enum class Outcome : unsigned {
        empty_list,
        not_found,
        removed_last,
        removed_and_compacted,
    };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        std::uint32_t count = memory.load32(count_init_read, count_global);
        std::uint32_t target_id = 0u;
        if (!port.push_prolog_and_is_positive(count, target_id)) {
            port.finish_tail();
            return Outcome::empty_list;
        }

        std::uint32_t cursor = port.init_scan_ptr(array_base);
        std::uint32_t idx = 0u;
        bool found = false;
        for (;;) {
            const std::uint32_t cur_id = memory.load32(entry_id_read, cursor);
            if (!port.is_equal32(cur_id, invalid_id, 0x21dcc7u, 0x21dccau) && port.is_equal32(cur_id, target_id, 0x21dcccu, 0x21dcceu)) {
                found = true;
                break;
            }
            if (!port.advance_scan(idx, cursor, std::uint32_t(sizeof(ActiveUserEntry)), count)) break;
        }

        if (!found) {
            port.finish_not_found();
            return Outcome::not_found;
        }

        Outcome outcome = Outcome::removed_last;
        const std::uint32_t last = port.compute_last(count);
        if (!port.is_equal32(idx, last, 0x21dcdeu, 0x21dce0u)) {
            outcome = Outcome::removed_and_compacted;
            std::uint32_t src = 0u;
            std::uint32_t dst = 0u;
            port.setup_movsd(last, idx, std::uint32_t(sizeof(ActiveUserEntry)), array_base, entry_dwords, src, dst);
            const std::uint32_t step = port.df_set() ? 0xfffffffcu : 4u;
            for (std::uint32_t i = 0u; i < entry_dwords; ++i) {
                const std::uint32_t w = memory.load32(entry_copy_read, src);
                memory.store32(entry_copy_write, dst, w);
                port.step_movsd(src, dst, step);
            }
            count = memory.load32(count_reload_read, count_global);
        }

        const std::uint32_t next_count = port.dec_count(count);
        memory.store32(count_dec_write, count_global, next_count);
        port.finish_tail();
        return outcome;
    }
};
} // namespace halo2::native_profile_binding_remove_active_user
