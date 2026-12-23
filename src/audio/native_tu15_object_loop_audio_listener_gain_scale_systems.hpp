#pragma once
// Pure native domain logic for object loop audio listener gain scale (1904D0).
#include <cstdint>

namespace halo2::native_object_loop_audio_listener_gain_scale {

namespace globals {
inline constexpr std::uint32_t kBspGlobalsPtr = 0x4ecc1cu;
inline constexpr std::uint32_t kDefaultGainScale = 0x46a120u;
inline constexpr std::uint32_t kTagInstancesPtr = 0x4f0414u;
} // namespace globals

inline constexpr std::uint32_t kSoundEnvCountOff = 0xc0u;
inline constexpr std::uint32_t kSoundEnvTableOff = 0xc4u;
inline constexpr std::uint32_t kSoundEnvTagOff = 0x14u;
inline constexpr std::uint32_t kTagDataPtrOff = 0x8u;
inline constexpr std::uint32_t kEnvGainScaleOff = 0x54u;

struct object_loop_audio_listener_gain_scale {
    enum class Outcome : unsigned {
        empty_env_table_none_tag,
        empty_env_table_loaded_tag,
        populated_env_none_tag,
        populated_env_loaded_tag,
    };

    template<class Boundary>
    static Outcome run(Boundary &b) {
        const bool has_table = b.select_env_table();
        const bool loaded_tag = b.resolve_env_gain();
        b.finish();
        if (!has_table) return loaded_tag ? Outcome::empty_env_table_loaded_tag : Outcome::empty_env_table_none_tag;
        return loaded_tag ? Outcome::populated_env_loaded_tag : Outcome::populated_env_none_tag;
    }
};

} // namespace halo2::native_object_loop_audio_listener_gain_scale
