#pragma once
// Native TU1.5 object loop audio DSP block commit (226370).
#include <cstdint>

namespace halo2::native_object_loop_audio_commit_dsp_blocks {

namespace globals {
inline constexpr std::uint32_t kDspStatePtr = 0x51df90u;
inline constexpr std::uint32_t kDspDeviceTablePtr = 0x52d674u;
} // namespace globals

inline constexpr std::uint32_t kDirtyMaskOff = 0x22u;
inline constexpr std::uint32_t kDeviceContextOff = 0x2ab0u;

inline constexpr std::uint32_t kUploadRawTarget = 0x385b4fu;
inline constexpr std::uint32_t kUploadDeltaTarget = 0x3856edu;

struct object_loop_audio_commit_dsp_blocks {
    enum class Outcome : unsigned {
        empty_or_null = 0u,
        skipped_records = 1u,
        immediate_upload = 2u,
        shadow_out_of_range = 3u,
        shadow_unchanged = 4u,
        shadow_delta_uploaded = 5u,
    };

    template<class Boundary>
    static Outcome run(Boundary &b) {
        return b.commit_blocks();
    }
};

} // namespace halo2::native_object_loop_audio_commit_dsp_blocks
