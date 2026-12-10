#pragma once
// Pure native logic for CTF objective sound notification (0x000B1A10).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ctf_activation_notify_objective_sound {

inline constexpr std::uint32_t kGameEngineGlobalsAddr = 0x4f63b8u;
inline constexpr std::uint32_t kGameEngineVtableTable = 0x56dfa0u;
inline constexpr std::uint32_t kNotifySoundDatumTarget = 0xb7e50u;
inline constexpr std::uint32_t kInvalidDatum = 0xffffffffu;

struct GameEngineSoundState {
    std::uint8_t pad0[0x24];
    std::uint32_t objective_sound_datum;
    std::uint8_t pad1[0xbec];
    std::uint32_t engine_type;
};
static_assert(offsetof(GameEngineSoundState, objective_sound_datum) == 0x24u);
static_assert(offsetof(GameEngineSoundState, engine_type) == 0xc14u);

namespace ctf_activation_notify_objective_sound {

enum class Access : unsigned {
    globals_ptr_r,
    engine_type_r,
    engine_ptr_r,
    sound_datum_r,
    flags_arg_r,
};

enum class Outcome : unsigned {
    no_active_engine,
    invalid_sound_datum,
    notified,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t globals = memory.load32(Access::globals_ptr_r, kGameEngineGlobalsAddr);
    const std::uint32_t engine_type = memory.load32(
        Access::engine_type_r, globals + std::uint32_t(offsetof(GameEngineSoundState, engine_type)));
    const std::uint32_t engine = memory.load32(
        Access::engine_ptr_r, kGameEngineVtableTable + engine_type * 4u);
    if (!control.is_engine_active(engine)) {
        control.finish();
        return Outcome::no_active_engine;
    }
    const std::uint32_t sound_datum = memory.load32(
        Access::sound_datum_r, globals + std::uint32_t(offsetof(GameEngineSoundState, objective_sound_datum)));
    if (!control.has_valid_sound(sound_datum)) {
        control.finish();
        return Outcome::invalid_sound_datum;
    }
    const std::uint32_t event_flags = memory.load32(Access::flags_arg_r, control.esp() + 4u);
    control.call_notify_sound(sound_datum, event_flags);
    control.finish();
    return Outcome::notified;
}

} // namespace ctf_activation_notify_objective_sound
} // namespace halo2::native_ctf_activation_notify_objective_sound
