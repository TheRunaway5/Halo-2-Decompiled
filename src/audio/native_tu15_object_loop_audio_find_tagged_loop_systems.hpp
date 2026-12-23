#pragma once
// Pure native domain logic for object loop audio find-tagged-loop (18FFB0).
#include <cstdint>

namespace halo2::native_object_loop_audio_find_tagged_loop {

namespace globals {
inline constexpr std::uint32_t kLoopingSoundPoolPtr = 0x4f9b5cu;
} // namespace globals

inline constexpr std::uint32_t kFirstSlotTarget = 0x16ea60u;
inline constexpr std::uint32_t kPoolStrideOff = 0x24u;
inline constexpr std::uint32_t kPoolCountOff = 0x38u;
inline constexpr std::uint32_t kPoolDataOff = 0x44u;
inline constexpr std::uint32_t kPoolBitsetOff = 0x48u;

struct object_loop_audio_find_tagged_loop {
    enum class Outcome : unsigned {
        empty_pool,
        found_on_first_slot,
        found_after_scan,
        not_found_after_scan,
    };

    template<class Boundary>
    static Outcome run(Boundary &b) {
        return b.scan_pool();
    }
};

} // namespace halo2::native_object_loop_audio_find_tagged_loop
