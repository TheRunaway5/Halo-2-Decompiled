#pragma once
// Pure native logic for CTF next active team cyclic search (0x00164930).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ctf_activation_next_active_team {

inline constexpr std::uint32_t kGameEngineGlobalsAddr = 0x4f63b8u;
inline constexpr std::uint32_t kTeamCount = 8u;
inline constexpr std::uint32_t kMaxSteps = 7u;

struct EngineTeamMaskHeader {
    std::uint8_t pad0[0xc];
    std::uint16_t active_team_mask;
};
static_assert(offsetof(EngineTeamMaskHeader, active_team_mask) == 0xcu);

namespace ctf_activation_next_active_team {

enum class Access : unsigned {
    globals_r,
    team_mask_r,
};

enum class Outcome : unsigned {
    not_found,
    found_team,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control, std::uint32_t start_team) {
    control.push_esi();
    const std::uint32_t eg = memory.load32(Access::globals_r, kGameEngineGlobalsAddr);
    const std::uint16_t team_mask = std::uint16_t(memory.load16(
        Access::team_mask_r, eg + std::uint32_t(offsetof(EngineTeamMaskHeader, active_team_mask))));
    control.init_search();
    std::uint32_t cur = start_team;
    std::uint32_t step = 0u;
    while (true) {
        cur = control.advance_team(cur);
        if (control.test_team_bit(team_mask, cur)) {
            control.finish_found(cur);
            return Outcome::found_team;
        }
        if (!control.step_counter(step)) break;
    }
    control.finish_not_found();
    return Outcome::not_found;
}

} // namespace ctf_activation_next_active_team
} // namespace halo2::native_ctf_activation_next_active_team
