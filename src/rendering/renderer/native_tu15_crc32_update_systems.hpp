#pragma once
// Native TU1.5 CRC32 buffer checksum updater (166A80).
// Lazily initializes the 256-entry CRC32 lookup table at 0x56E258 (guarded by
// byte flag 0x56E225) via 0x166AE0, then updates *crc_ptr over EDI signed bytes
// starting at EAX using standard reflected table lookup.
#include <cstdint>

namespace halo2::native_crc32_update {

inline constexpr std::uint32_t crc_table_init_flag_global = 0x56e225u;
inline constexpr std::uint32_t crc_table_global = 0x56e258u;
inline constexpr std::uint32_t crc_table_init_target = 0x166ae0u;
inline constexpr std::uint32_t stack_cleanup_bytes = 4u;

struct crc32_update {
    enum class Access : unsigned {
        crc_ptr_arg,
        init_flag_read,
        init_flag_write,
        crc_in_read,
        data_byte_read,
        table_entry_read,
        crc_out_write,
    };

    enum class Outcome : unsigned {
        init_table_and_hash,
        init_table_empty,
        cached_table_and_hash,
        cached_table_empty,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame, std::uint32_t buf_addr, std::uint32_t len) {
        using enum Access;

        frame.push_ebp();
        const std::uint32_t crc_ptr = memory.load32(crc_ptr_arg, frame.crc_ptr_arg_addr());
        frame.save_esi(buf_addr);

        const std::uint32_t init_flag = memory.load8(init_flag_read, crc_table_init_flag_global);
        const bool did_init = frame.needs_table_init(init_flag);
        if (did_init) {
            frame.call_init_table();
            memory.store8(init_flag_write, crc_table_init_flag_global, 1u);
        }

        const bool has_bytes = frame.test_len_positive(len);
        std::uint32_t crc = memory.load32(crc_in_read, crc_ptr);
        if (has_bytes) {
            std::uint32_t cur = buf_addr;
            std::uint32_t rem = frame.begin_loop(len);
            for (;;) {
                frame.zero_ecx();
                const std::uint32_t byte_val = memory.load8(data_byte_read, cur);
                const std::uint32_t tbl_idx = frame.compute_table_index(byte_val, crc);
                const std::uint32_t tbl_val = memory.load32(table_entry_read, crc_table_global + tbl_idx * 4u);
                crc = frame.step_crc(crc, tbl_val, cur, rem);
                if (!frame.loop_more()) {
                    break;
                }
            }
        }

        frame.pop_esi();
        memory.store32(crc_out_write, crc_ptr, crc);
        frame.finish();
        if (did_init) return has_bytes ? Outcome::init_table_and_hash : Outcome::init_table_empty;
        return has_bytes ? Outcome::cached_table_and_hash : Outcome::cached_table_empty;
    }
};

} // namespace halo2::native_crc32_update
