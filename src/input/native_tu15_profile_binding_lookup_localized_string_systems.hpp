#pragma once
// Native TU1.5 profile binding localized string lookup (23CBF2).
// Clears the leading UTF-16 code unit at [ESI]; if string_id (EAX) != -1,
// resolves the UI strings tag via 14AE8D, reads its string-list datum at +0x11C,
// and fetches the localized string into ESI via routed 1A9D90.
#include <cstddef>
#include <cstdint>

namespace halo2::native_profile_binding_lookup_localized_string {

struct UiStringsDefinition {
    std::byte pad0[0x11c];
    std::uint32_t string_list_datum;
};
static_assert(offsetof(UiStringsDefinition, string_list_datum) == 0x11cu);

struct profile_binding_lookup_localized_string {
    static constexpr std::uint32_t resolve_strings_target = 0x14ae8du;
    static constexpr std::uint32_t fetch_string_target = 0x1a9d90u;
    static constexpr std::uint32_t invalid_id = 0xffffffffu;

    enum class Access : unsigned {
        out_head_read,
        out_head_write,
        string_list_datum_read,
    };

    enum class Outcome : unsigned {
        invalid_input_id,
        no_strings_tag,
        invalid_list_datum,
        fetched_string,
    };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        const std::uint32_t dst = port.esi_val();
        const std::uint16_t old_ch = memory.load16(out_head_read, dst);
        memory.store16(out_head_write, dst, port.zero_u16(old_ch));
        const std::uint32_t string_id = port.push_edi_and_save_id();
        if (port.is_equal32(string_id, invalid_id, 0x23cbf9u)) {
            port.finish();
            return Outcome::invalid_input_id;
        }
        const std::uint32_t strings_def = port.call_resolve_strings(resolve_strings_target);
        if (!port.is_nonzero32(strings_def)) {
            port.finish();
            return Outcome::no_strings_tag;
        }
        const std::uint32_t list_datum = memory.load32(
            string_list_datum_read,
            strings_def + std::uint32_t(offsetof(UiStringsDefinition, string_list_datum)));
        if (port.is_equal32(list_datum, invalid_id, 0x23cc0du)) {
            port.finish();
            return Outcome::invalid_list_datum;
        }
        port.call_fetch_string(dst, fetch_string_target);
        port.finish();
        return Outcome::fetched_string;
    }
};
} // namespace halo2::native_profile_binding_lookup_localized_string
