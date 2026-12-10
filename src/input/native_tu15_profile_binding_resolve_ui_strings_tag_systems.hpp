#pragma once
// Native TU1.5 UI strings tag resolver (14AE8D).
// Calls 14AE25 to obtain the UI globals tag, reads the nested string-set tag
// handle at +4, and resolves its definition pointer via 0x4F0414.
#include <cstddef>
#include <cstdint>

namespace halo2::native_profile_binding_resolve_ui_strings_tag {

struct UiGlobalsDefinition {
    std::byte pad0[0x4];
    std::uint32_t strings_tag_handle;
};
static_assert(offsetof(UiGlobalsDefinition, strings_tag_handle) == 0x4u);

struct TagInstanceEntry {
    std::byte pad0[0x8];
    std::uint32_t definition_ptr;
    std::byte pad1[0x4];
};
static_assert(offsetof(TagInstanceEntry, definition_ptr) == 0x8u);
static_assert(sizeof(TagInstanceEntry) == 0x10u);

struct profile_binding_resolve_ui_strings_tag {
    static constexpr std::uint32_t resolve_globals_target = 0x14ae25u;
    static constexpr std::uint32_t tag_instances_global = 0x4f0414u;
    static constexpr std::uint32_t invalid_handle = 0xffffffffu;

    enum class Access : unsigned {
        strings_handle_read,
        tag_instances_read,
        strings_definition_read,
    };

    enum class Outcome : unsigned {
        no_globals_tag,
        invalid_string_handle,
        resolved_strings_tag,
    };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        port.push_esi_and_zero();
        const std::uint32_t globals = port.call_resolve_globals(resolve_globals_target);
        if (!port.is_nonzero32(globals)) {
            port.finish(0u);
            return Outcome::no_globals_tag;
        }
        const std::uint32_t handle = memory.load32(
            strings_handle_read, globals + std::uint32_t(offsetof(UiGlobalsDefinition, strings_tag_handle)));
        if (port.is_equal32(handle, invalid_handle)) {
            port.finish(0u);
            return Outcome::invalid_string_handle;
        }
        const std::uint32_t instances = memory.load32(tag_instances_read, tag_instances_global);
        const std::uint32_t off = port.tag_index_offset(handle);
        const std::uint32_t def_ptr = memory.load32(
            strings_definition_read,
            instances + off + std::uint32_t(offsetof(TagInstanceEntry, definition_ptr)));
        port.finish(def_ptr);
        return Outcome::resolved_strings_tag;
    }
};
} // namespace halo2::native_profile_binding_resolve_ui_strings_tag
