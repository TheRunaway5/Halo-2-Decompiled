#pragma once
// Pure native logic for CTF player round flag reset (0x0015A500).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ctf_activation_reset_player_round_flags {

inline constexpr std::uint32_t kPlayersDataArrayAddr = 0x4f54f4u;
inline constexpr std::uint32_t kDataIteratorNextTarget = 0x1a8e50u;
inline constexpr std::uint32_t kInvalidIndex = 0xffffffffu;

struct DataIteratorFrame {
    std::uint32_t current_ptr;
    std::uint32_t array_ptr;
    std::uint32_t datum_index;
    std::uint32_t next_index;
};
static_assert(offsetof(DataIteratorFrame, current_ptr) == 0x0u);
static_assert(offsetof(DataIteratorFrame, array_ptr) == 0x4u);
static_assert(offsetof(DataIteratorFrame, datum_index) == 0x8u);
static_assert(offsetof(DataIteratorFrame, next_index) == 0xcu);
static_assert(sizeof(DataIteratorFrame) == 0x10u);

struct PlayerRoundState {
    std::uint8_t pad0[0x1a7];
    std::uint8_t round_flag_zero;
    std::uint8_t round_flag_invalid;
};
static_assert(offsetof(PlayerRoundState, round_flag_zero) == 0x1a7u);
static_assert(offsetof(PlayerRoundState, round_flag_invalid) == 0x1a8u);

namespace ctf_activation_reset_player_round_flags {

enum class Access : unsigned {
    players_array_r,
    iter_array_w,
    iter_next_w,
    iter_datum_w,
    iter_current_r,
    player_flag0_w,
    player_flag1_w,
};

enum class Outcome : unsigned {
    empty_players,
    reset_players,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    control.alloc_frame();
    const std::uint32_t players_array = memory.load32(Access::players_array_r, kPlayersDataArrayAddr);
    const std::uint32_t iter = control.prolog_and_init_iter();
    memory.store32(Access::iter_array_w, iter + std::uint32_t(offsetof(DataIteratorFrame, array_ptr)), players_array);
    memory.store32(Access::iter_next_w, iter + std::uint32_t(offsetof(DataIteratorFrame, next_index)), kInvalidIndex);
    memory.store32(Access::iter_datum_w, iter + std::uint32_t(offsetof(DataIteratorFrame, datum_index)), kInvalidIndex);
    if (!control.advance_initial()) {
        control.finish();
        return Outcome::empty_players;
    }
    for (;;) {
        const std::uint32_t player = memory.load32(Access::iter_current_r, control.esp() + 8u);
        memory.store8(Access::player_flag0_w, player + std::uint32_t(offsetof(PlayerRoundState, round_flag_zero)), 0u);
        control.reload_iter_ptr();
        memory.store8(Access::player_flag1_w, player + std::uint32_t(offsetof(PlayerRoundState, round_flag_invalid)), 0xffu);
        if (!control.advance_loop()) break;
    }
    control.finish();
    return Outcome::reset_players;
}

} // namespace ctf_activation_reset_player_round_flags
} // namespace halo2::native_ctf_activation_reset_player_round_flags
