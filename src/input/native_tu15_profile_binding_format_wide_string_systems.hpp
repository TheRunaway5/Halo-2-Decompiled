#pragma once
// Native TU1.5 profile binding bounded wide-string formatter (142650).
// Invokes routed _vsnwprintf (0x32BFF9) into dst=EDI with max_chars=ESI-1 and
// varargs starting at [esp+8], then writes a wide NUL terminator at dst[ESI-1].
#include <cstdint>

namespace halo2::native_profile_binding_format_wide_string {

struct profile_binding_format_wide_string {
    static constexpr std::uint32_t vsnwprintf_target = 0x32bff9u;

    enum class Access : unsigned {
        arg_format_read,
        nul_terminator_write,
    };

    enum class Outcome : unsigned {
        formatted,
    };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        const std::uint32_t sp = port.esp_val();
        const std::uint32_t dst = port.edi_val();
        const std::uint32_t cap = port.esi_val();
        const std::uint32_t fmt = memory.load32(arg_format_read, sp + 4u);
        port.call_vsnwprintf(sp + 8u, fmt, cap, dst, vsnwprintf_target);
        memory.store16(nul_terminator_write, dst + cap * 2u - 2u, 0u);
        port.finish();
        return Outcome::formatted;
    }
};
} // namespace halo2::native_profile_binding_format_wide_string
