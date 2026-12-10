#pragma once

#include "halo2/native_tu15_sound_ep_input.hpp"
#include "halo2/native_tu15_sound_ep_stereo_numeric.hpp"
#include "halo2/source_runtime_sound_ep_output_resources.hpp"
#include <optional>
#include <thread>

namespace halo2 {
// Native stereo output for an already prepared EP. The caller supplies each
// encoder invocation and its source controls. The owner advances the original
// half selection only after the full interleaved S16 block is accepted by EP0.
class SourceRuntimeSoundEpStereoOutput final {
public:
    struct Frame {
        std::uint32_t half_word_offset;
        tu15_ep_stereo_numeric::Result numeric;
    };
    SourceRuntimeSoundEpStereoOutput(SourceRuntimeSoundEpOutputResources&,
        SourceRuntimeSoundResetResources::ControlLease,std::uint32_t initial_half_word_offset);
    SourceRuntimeSoundEpStereoOutput(const SourceRuntimeSoundEpStereoOutput&)=delete;
    SourceRuntimeSoundEpStereoOutput& operator=(const SourceRuntimeSoundEpStereoOutput&)=delete;

    std::optional<Frame> try_submit(const tu15_gp_output::LogicalCopyReceipt&,
        const tu15_ep_stereo_numeric::Controls&,const tu15_ep_stereo_numeric::Parameters&);
    std::uint32_t next_half_word_offset() const;

private:
    const std::thread::id thread_=std::this_thread::get_id();
    SourceRuntimeSoundResetResources::ControlLease control_;
    const std::uint64_t generation_;
    std::uint32_t half_;
    std::shared_ptr<SourceRuntimeSoundEpOutputResources::CallbackLease> transport_;
};
}
