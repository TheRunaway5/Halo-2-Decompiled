#pragma once
// Pure native logic for CTF spawn descriptor initialization (0x001A87C0).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ctf_activation_init_spawn_descriptor {

inline constexpr std::uint32_t kInvalidDatum = 0xffffffffu;

struct SpawnDescriptor {
    std::uint32_t primary_tag;
    std::uint32_t variant_id;
    std::uint32_t owner_datum;
    std::uint32_t parent_datum;
    std::uint32_t bsp_datum;
    std::uint32_t team_datum;
    std::uint32_t extra_datum;
    std::uint32_t flags;
    std::uint16_t placement_index;
    std::uint16_t reserved;
};
static_assert(offsetof(SpawnDescriptor, primary_tag) == 0x0u);
static_assert(offsetof(SpawnDescriptor, variant_id) == 0x4u);
static_assert(offsetof(SpawnDescriptor, owner_datum) == 0x8u);
static_assert(offsetof(SpawnDescriptor, parent_datum) == 0xcu);
static_assert(offsetof(SpawnDescriptor, bsp_datum) == 0x10u);
static_assert(offsetof(SpawnDescriptor, team_datum) == 0x14u);
static_assert(offsetof(SpawnDescriptor, extra_datum) == 0x18u);
static_assert(offsetof(SpawnDescriptor, flags) == 0x1cu);
static_assert(offsetof(SpawnDescriptor, placement_index) == 0x20u);

namespace ctf_activation_init_spawn_descriptor {

enum class Access : unsigned {
    primary_tag_w,
    variant_id_w,
    owner_datum_w,
    parent_datum_w,
    bsp_datum_w,
    team_datum_w,
    extra_datum_w,
    flags_w,
    placement_index_w,
};

enum class Outcome : unsigned { initialized };

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control,
            std::uint32_t desc_addr, std::uint32_t primary_tag, std::uint32_t variant_id) {
    memory.store32(Access::primary_tag_w, desc_addr + std::uint32_t(offsetof(SpawnDescriptor, primary_tag)), primary_tag);
    const std::uint32_t inv = control.set_ecx_invalid();
    memory.store32(Access::variant_id_w, desc_addr + std::uint32_t(offsetof(SpawnDescriptor, variant_id)), variant_id);
    memory.store32(Access::owner_datum_w, desc_addr + std::uint32_t(offsetof(SpawnDescriptor, owner_datum)), inv);
    memory.store32(Access::parent_datum_w, desc_addr + std::uint32_t(offsetof(SpawnDescriptor, parent_datum)), inv);
    memory.store32(Access::bsp_datum_w, desc_addr + std::uint32_t(offsetof(SpawnDescriptor, bsp_datum)), inv);
    memory.store32(Access::team_datum_w, desc_addr + std::uint32_t(offsetof(SpawnDescriptor, team_datum)), inv);
    memory.store32(Access::extra_datum_w, desc_addr + std::uint32_t(offsetof(SpawnDescriptor, extra_datum)), inv);
    memory.store32(Access::flags_w, desc_addr + std::uint32_t(offsetof(SpawnDescriptor, flags)), 0u);
    memory.store16(Access::placement_index_w, desc_addr + std::uint32_t(offsetof(SpawnDescriptor, placement_index)),
                   std::uint16_t(inv & 0xffffu));
    control.finish();
    return Outcome::initialized;
}

} // namespace ctf_activation_init_spawn_descriptor
} // namespace halo2::native_ctf_activation_init_spawn_descriptor
