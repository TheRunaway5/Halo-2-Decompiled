#pragma once

#include "halo2/native_tu15_sound_combined_dry.hpp"
#include "halo2/source_runtime_sound_pio_resources.hpp"

namespace halo2 {
// Transfer a complete frame from the voice-processor boundary to the title's
// dry DSP records. Resolve the current source route on every frame, before
// publishing any data. The producer supplies the four already mixed blocks.
inline void source_runtime_sound_process_hrtf_dry(
    const SourceRuntimeSoundPioResources& pio,const tu15_sound_combined_dry::Controls& controls,
    const std::array<std::array<tu15_sound::Word24,32>,4>& submixes,
    tu15_sound_graph_storage::GraphStorage& graph,tu15_sound_combined_dry::Trace& trace) {
    graph.publish_hrtf_submixes(pio.hrtf_submixes(),submixes);
    tu15_sound_combined_dry::process(controls,graph,trace);
}
}
