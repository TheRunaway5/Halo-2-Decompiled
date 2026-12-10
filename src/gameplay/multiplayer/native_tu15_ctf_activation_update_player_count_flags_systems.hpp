#pragma once
// Pure native logic for CTF active player count threshold flags (0x0015B840).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ctf_activation_update_player_count_flags {

inline constexpr std::uint32_t kPlayersDataArrayAddr = 0x4f54f4u;
inline constexpr std::uint32_t kGameEngineGlobalsAddr = 0x4f63b8u;
inline constexpr std::uint32_t kDataIteratorNextTarget = 0x1a8e50u;
inline constexpr std::uint32_t kInvalidIndex = 0xffffffffu;

struct PlayerCountFlags {
    std::uint32_t threshold_bits;
};
static_assert(offsetof(PlayerCountFlags, threshold_bits) == 0x0u);

namespace ctf_activation_update_player_count_flags {

enum class Access : unsigned {
    players_array_r,
    iter_array_w,
    iter_next_w,
    iter_datum_w,
    globals_r,
    flags_r0,
    flags_w0,
    flags_r1,
    flags_w1,
    flags_r2,
    flags_w2,
};

enum class Outcome : unsigned {
    empty_players,
    counted_players,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    control.alloc_frame();
    const std::uint32_t players = memory.load32(Access::players_array_r, kPlayersDataArrayAddr);
    control.push_esi();
    memory.store32(Access::iter_array_w, control.esp() + 8u, players);
    const std::uint32_t iter = control.init_iter();
    memory.store32(Access::iter_next_w, iter + 0xcu, kInvalidIndex);
    memory.store32(Access::iter_datum_w, iter + 8u, kInvalidIndex);
    if (!control.advance_initial()) {
        control.finish();
        return Outcome::empty_players;
    }
    std::uint32_t count = 0u;
    do {
        count = control.step_count(count);
    } while (control.advance_loop());
    const bool gt6 = control.cmp_gt6(count);
    const std::uint32_t globals = memory.load32(Access::globals_r, kGameEngineGlobalsAddr);
    if (gt6) {
        const std::uint32_t f = memory.load32(Access::flags_r0, globals);
        memory.store32(Access::flags_w0, globals, control.or_flag(f, 2u));
    }
    if (control.cmp_ge5(count)) {
        const std::uint32_t f = memory.load32(Access::flags_r1, globals);
        memory.store32(Access::flags_w1, globals, control.or_flag(f, 4u));
    }
    if (control.cmp_ge9(count)) {
        const std::uint32_t f = memory.load32(Access::flags_r2, globals);
        memory.store32(Access::flags_w2, globals, control.or_flag(f, 8u));
    }
    control.finish();
    return Outcome::counted_players;
}

} // namespace ctf_activation_update_player_count_flags
} // namespace halo2::native_ctf_activation_update_player_count_flags
