#include "halo2/native_campaign_cinematic_clone_weapon_tu15.hpp"

#include "halo2/detail/physics_scalar_memory.hpp"
#include "halo2/native_campaign_transition_participants_tu15.hpp"

#include <bit>
#include <vector>

namespace halo2 {
namespace {
using Memory = SourcePhysicsContactMemory;
using Word = std::uint32_t;
using physics_step_detail::r;

constexpr Word none = 0xffffffffu;
constexpr Word local_slots = 0x4f54f0u;
constexpr Word player_pool = 0x4f54f4u;
constexpr Word object_pool = 0x4ecbd0u;
constexpr Word tag_rows = 0x4f0414u;
constexpr Word scenario_binding = 0x4ecc20u;

Word object_header(const Memory &memory, Word handle) {
    return r(memory, r(memory, object_pool) + 0x44u) + (handle & 0xffffu) * 12u;
}

Word body(const Memory &memory, Word handle) {
    return r(memory, object_header(memory, handle) + 8u);
}

Word design(const Memory &memory, Word definition) {
    return r(memory, r(memory, tag_rows) + (definition & 0xffffu) * 16u + 8u);
}

bool selectable_unit(const Memory &memory, Word unit) {
    return unit != none && !(r(memory, body(memory, unit) + 0x10au, 1u) & 4u);
}

Word local_unit(const Memory &memory) {
    const auto slots = r(memory, local_slots);
    for (unsigned index = 0; index < 4; ++index) {
        const auto player = r(memory, slots + 0xcu + index * 4u);
        if (player == none)
            continue;
        const auto rows = r(memory, r(memory, player_pool) + 0x44u);
        const auto unit = r(memory, rows + (player & 0xffffu) * 0x21cu + 0x2cu);
        if (selectable_unit(memory, unit))
            return unit;
    }
    return none;
}

Word occupied_player_unit(const Memory &memory) {
    const auto pool = r(memory, player_pool);
    const auto limit = std::bit_cast<std::int32_t>(r(memory, pool + 0x38u));
    if (limit <= 0)
        return none;
    const auto bitmap = r(memory, pool + 0x48u);
    for (std::int32_t index = 0; index < limit; ++index) {
        if (!(r(memory, bitmap + (Word(index) >> 5u) * 4u) & (1u << (index & 31))))
            continue;
        const auto row = r(memory, pool + 0x44u) + r(memory, pool + 0x24u) * Word(index);
        if (!row)
            return none;
        const auto unit = r(memory, row + 0x2cu);
        if (selectable_unit(memory, unit))
            return unit;
    }
    return none;
}

void equipped_definitions(const Memory &memory, Word unit, std::vector<Word> &candidates) {
    if (unit == none)
        return;
    const auto record = body(memory, unit);
    const auto slot_weapon = [&](Word offset) {
        const auto slot = std::bit_cast<std::int8_t>(std::uint8_t(r(memory, record + offset, 1u)));
        return slot == -1 ? none : r(memory, record + 0x218u + Word(slot) * 4u);
    };
    const auto primary = slot_weapon(0x212u);
    const auto secondary = slot_weapon(0x213u);
    const auto spare = native_campaign_transition_spare_equipment_tu15(memory, unit);
    for (const auto weapon : {primary, secondary, spare}) {
        if (weapon != none)
            candidates.push_back(r(memory, body(memory, weapon)));
    }
}

void fallback_definitions(const Memory &memory, Word parent, std::vector<Word> &candidates) {
    const auto scenario = r(memory, scenario_binding);
    if (std::bit_cast<std::int32_t>(r(memory, scenario + 0xf8u)) > 0) {
        const auto profile = r(memory, scenario + 0xfcu);
        for (const auto offset : {0x2cu, 0x38u}) {
            const auto definition = r(memory, profile + offset);
            if (definition != none)
                candidates.push_back(definition);
        }
    }
    if (!candidates.empty())
        return;
    const auto header = object_header(memory, parent);
    if (r(memory, header + 3u, 1u) != 0)
        return;
    const auto definition = design(memory, r(memory, r(memory, header + 8u)));
    const auto count = std::bit_cast<std::int32_t>(r(memory, definition + 0x1c0u));
    if (count <= 0)
        return;
    const auto weapons = r(memory, definition + 0x1c4u);
    for (std::int32_t index = 0; index < count; ++index) {
        const auto weapon = r(memory, weapons + Word(index) * 8u + 4u);
        if (weapon != none)
            candidates.push_back(weapon);
    }
}

unsigned priority(Word classification, NativeCampaignCinematicCloneSource source) {
    const bool mcc = source != NativeCampaignCinematicCloneSource::title_update_15;
    if (classification == (mcc ? 0x0500072fu : 0x05000720u)) // rifle
        return 0;
    if (classification == (mcc ? 0x06000730u : 0x06000721u)) // pistol
        return 1;
    if (classification == (mcc ? 0x05000731u : 0x05000722u) || classification == 0x0500000au) // sword or melee
        return 2;
    if (classification == (mcc ? 0x0700072du : 0x0700071eu) || // missile or support
        classification == (mcc ? 0x0700072eu : 0x0700071fu))
        return 3;
    return 4;
}
} // namespace

std::optional<NativeCampaignCinematicCloneWeaponRequest> native_campaign_cinematic_clone_weapon_request_tu15(
    const SourcePhysicsContactMemory &memory, NativeCampaignCinematicCloneSource source,
    Word parent, Word parent_marker, Word child_marker) {
    if (parent == none)
        return std::nullopt;
    const auto unit = source == NativeCampaignCinematicCloneSource::mcc_pc ? occupied_player_unit(memory) : local_unit(memory);
    std::vector<Word> candidates;
    equipped_definitions(memory, unit, candidates);
    if (candidates.empty())
        fallback_definitions(memory, parent, candidates);

    Word selected = none;
    unsigned best = 5;
    for (const auto definition : candidates) {
        const auto rank = priority(r(memory, design(memory, definition) + 0x288u), source);
        if (!rank)
            return NativeCampaignCinematicCloneWeaponRequest{definition, parent, parent_marker, child_marker};
        if (rank < best) {
            best = rank;
            selected = definition;
        }
    }
    if (selected == none)
        return std::nullopt;
    return NativeCampaignCinematicCloneWeaponRequest{selected, parent, parent_marker, child_marker};
}

} // namespace halo2
