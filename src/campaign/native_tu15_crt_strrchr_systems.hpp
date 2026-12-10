#pragma once
// Native TU1.5 CRT strrchr implementation (32C0A0).
// Scans C string for terminating NUL byte (entry DF), then sets DF=1 and scans
// backward for the last occurrence of target byte, returning pointer or nullptr
// and clearing DF before exit.
#include <cstdint>

namespace halo2::native_crt_strrchr {

struct crt_strrchr {
    enum class Access : unsigned {
        arg_str_read,
        scan_nul_byte_read,
        arg_char_read,
        scan_target_byte_read,
        verify_match_byte_read,
    };

    enum class Outcome : unsigned {
        char_found,
        char_not_found,
    };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        port.prolog();
        std::uint32_t cur = memory.load32(arg_str_read, port.ebp() + 8u);
        port.init_nul_scan();
        const std::uint32_t fwd_step = port.df_set() ? 0xffffffffu : 1u;
        for (;;) {
            const std::uint8_t b = std::uint8_t(memory.load8(scan_nul_byte_read, cur));
            if (port.step_nul_scan(b, cur, fwd_step)) break;
        }
        cur = port.prepare_reverse_scan();
        const std::uint8_t target = std::uint8_t(memory.load8(arg_char_read, port.ebp() + 0xcu));
        port.set_df();
        for (;;) {
            const std::uint8_t b = std::uint8_t(memory.load8(scan_target_byte_read, cur));
            if (port.step_reverse_scan(target, b, cur)) break;
        }
        cur = port.advance_after_reverse();
        const std::uint8_t check_b = std::uint8_t(memory.load8(verify_match_byte_read, cur));
        const bool found = port.check_match(check_b, target);
        port.finish(found, cur);
        return found ? Outcome::char_found : Outcome::char_not_found;
    }
};

} // namespace halo2::native_crt_strrchr
