#pragma once
// Native TU1.5 UI globals tag resolver (14AE25).
// Resolves the scenario's UI globals tag definition pointer from 0x4ECC20
// (map header), 0x4ECC1C (scenario metadata), and 0x4F0414 (tag instances),
// dispatching on int16_t map_type (0 -> +0x8C, 1 -> +0x94, 2 -> +0x84).
#include <cstddef>
#include <cstdint>

namespace halo2::native_profile_binding_resolve_ui_globals_tag {

struct MapHeader {
    std::byte pad0[0x10];
    std::int16_t scenario_type;
};
static_assert(offsetof(MapHeader, scenario_type) == 0x10u);

struct ScenarioMetadata {
    std::byte pad0[0x110];
    std::uint32_t ui_block_present;
    std::uint32_t ui_block_ptr;
};
static_assert(offsetof(ScenarioMetadata, ui_block_present) == 0x110u);
static_assert(offsetof(ScenarioMetadata, ui_block_ptr) == 0x114u);

struct ScenarioUiBlock {
    std::byte pad0[0x84];
    std::uint32_t type2_tag_handle;
    std::byte pad1[0x4];
    std::uint32_t type0_tag_handle;
    std::byte pad2[0x4];
    std::uint32_t type1_tag_handle;
};
static_assert(offsetof(ScenarioUiBlock, type2_tag_handle) == 0x84u);
static_assert(offsetof(ScenarioUiBlock, type0_tag_handle) == 0x8cu);
static_assert(offsetof(ScenarioUiBlock, type1_tag_handle) == 0x94u);

struct TagInstanceEntry {
    std::byte pad0[0x8];
    std::uint32_t definition_ptr;
    std::byte pad1[0x4];
};
static_assert(offsetof(TagInstanceEntry, definition_ptr) == 0x8u);
static_assert(sizeof(TagInstanceEntry) == 0x10u);

struct profile_binding_resolve_ui_globals_tag {
    static constexpr std::uint32_t map_header_global = 0x4ecc20u;
    static constexpr std::uint32_t scenario_meta_global = 0x4ecc1cu;
    static constexpr std::uint32_t tag_instances_global = 0x4f0414u;
    static constexpr std::uint32_t invalid_handle = 0xffffffffu;

    enum class Access : unsigned {
        map_header_read,
        scenario_meta_read,
        ui_present_read,
        ui_block_read,
        scenario_type_read,
        type2_handle_read,
        type1_handle_read,
        type0_handle_read,
        tag_instances_read,
        tag_definition_read,
    };

    enum class Outcome : unsigned {
        missing_globals_or_block,
        unsupported_scenario_type,
        resolved_type0_8c,
        resolved_type1_94,
        resolved_type2_84,
    };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        const std::uint32_t mh = memory.load32(map_header_read, map_header_global);
        if (!port.zero_eax_and_cmp_nz(mh)) {
            port.finish();
            return Outcome::missing_globals_or_block;
        }
        const std::uint32_t meta = memory.load32(scenario_meta_read, scenario_meta_global);
        if (!port.cmp_eax_nz(meta, 0x14ae37u, 0x14ae39u)) {
            port.finish();
            return Outcome::missing_globals_or_block;
        }
        const std::uint32_t pres = memory.load32(
            ui_present_read, meta + std::uint32_t(offsetof(ScenarioMetadata, ui_block_present)));
        std::uint32_t block = 0u;
        if (port.cmp_eax_nz(pres, 0, 0x14ae41u)) {
            block = memory.load32(ui_block_read, meta + std::uint32_t(offsetof(ScenarioMetadata, ui_block_ptr)));
            port.at(0x14ae49u);
        } else {
            port.zero_ecx();
        }
        if (!port.cmp_eax_nz(block, 0x14ae4du, 0x14ae4fu)) {
            port.finish();
            return Outcome::missing_globals_or_block;
        }

        const std::uint16_t raw_type = memory.load16(
            scenario_type_read, mh + std::uint32_t(offsetof(MapHeader, scenario_type)));
        std::uint32_t handle = invalid_handle;
        Outcome outcome = Outcome::unsupported_scenario_type;
        if (port.sub_type_is_zero(raw_type)) {
            handle = memory.load32(type0_handle_read, block + std::uint32_t(offsetof(ScenarioUiBlock, type0_tag_handle)));
            outcome = Outcome::resolved_type0_8c;
        } else if (port.dec_type_is_zero(0x14ae59u)) {
            handle = memory.load32(type1_handle_read, block + std::uint32_t(offsetof(ScenarioUiBlock, type1_tag_handle)));
            port.at(0x14ae6du);
            outcome = Outcome::resolved_type1_94;
        } else if (port.dec_type_is_zero(0x14ae5cu)) {
            handle = memory.load32(type2_handle_read, block + std::uint32_t(offsetof(ScenarioUiBlock, type2_tag_handle)));
            port.at(0x14ae65u);
            outcome = Outcome::resolved_type2_84;
        } else {
            port.finish();
            return Outcome::unsupported_scenario_type;
        }

        if (port.is_equal32(handle, invalid_handle)) {
            port.finish();
            return Outcome::missing_globals_or_block;
        }

        const std::uint32_t instances = memory.load32(tag_instances_read, tag_instances_global);
        const std::uint32_t byte_off = port.tag_index_offset(handle);
        (void)memory.load32(
            tag_definition_read,
            instances + byte_off + std::uint32_t(offsetof(TagInstanceEntry, definition_ptr)));
        port.finish();
        return outcome;
    }
};
} // namespace halo2::native_profile_binding_resolve_ui_globals_tag
