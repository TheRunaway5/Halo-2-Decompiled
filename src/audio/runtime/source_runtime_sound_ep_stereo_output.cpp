#include "halo2/source_runtime_sound_ep_stereo_output.hpp"

#include <stdexcept>

namespace halo2 {
SourceRuntimeSoundEpStereoOutput::SourceRuntimeSoundEpStereoOutput(SourceRuntimeSoundEpOutputResources& ep,
    SourceRuntimeSoundResetResources::ControlLease control,std::uint32_t initial_half)
    :control_(std::move(control)),generation_(control_.generation()),half_(initial_half) {
    if(!generation_||(half_!=0u&&half_!=256u))
        throw std::invalid_argument("Native stereo encoder requires a prepared reset and an original EP half");
    transport_=ep.acquire_stereo_transport(control_);
}

std::uint32_t SourceRuntimeSoundEpStereoOutput::next_half_word_offset() const {
    if(std::this_thread::get_id()!=thread_)
        throw std::runtime_error("Native stereo encoder requires its creating executor");
    return half_;
}

std::optional<SourceRuntimeSoundEpStereoOutput::Frame> SourceRuntimeSoundEpStereoOutput::try_submit(
    const tu15_gp_output::LogicalCopyReceipt& gp,const tu15_ep_stereo_numeric::Controls& controls,
    const tu15_ep_stereo_numeric::Parameters& parameters) {
    const auto half=next_half_word_offset();
    if(control_.generation()!=generation_)
        throw std::runtime_error("Native stereo encoder belongs to a retired reset generation");
    const auto input=tu15_ep_input::copy_input_window(gp,half);
    auto numeric=tu15_ep_stereo_numeric::process(controls,parameters,input.values());
    const auto bytes=tu15_ep_stereo_numeric::pack_interleaved_s16(numeric);
    if(!transport_->write(0u,bytes))return std::nullopt;
    half_^=256u;
    return Frame{half,std::move(numeric)};
}
}
