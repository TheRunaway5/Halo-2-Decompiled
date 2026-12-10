#pragma once

#include "halo2/source_runtime_sound_interrupt_policy.hpp"
#include "halo2/source_runtime_sound_table_limits.hpp"

namespace halo2 {

// Retains the cold frontend, interrupt dispatcher and DMA ranges for the
// actual SDK configuration call. Destruction retires the interrupt policy
// and port before releasing their frontend, DMA and output backings.
class SourceRuntimeSoundConfiguration final {
public:
    struct State {
        SourceRuntimeSoundInterruptPolicy::State interrupt;
        SourceRuntimeSoundEventPort::State events;
        std::uint32_t stopped_instruction{};
    };

    static bool owns_call(const SourcePhysicsContactRuntimeCall&);
    static void require_call(SourceRuntimeMemory&,SourcePhysicsContactMemory&,
        const SourcePhysicsContactRuntimeCall&,const SourcePhysicsWorldRuntimeAbi&,
        const SourceRuntimeSoundResetResources::ControlLease&);
    SourceRuntimeSoundConfiguration(SourceRuntimeMemory&,SourceRuntimeSoundResetResources&,
        std::shared_ptr<SourceRuntimeSoundDmaResources>,std::shared_ptr<SdlSoundPlatform>);
    SourceRuntimeSoundConfiguration(const SourceRuntimeSoundConfiguration&)=delete;

    void configure(SourcePhysicsWorldRuntimeAbi&,SourcePhysicsFactoryFloatingPoint,
        const SourcePhysicsWorldRuntimeServices&,const SourcePhysicsContactRecordObserver& = {});
    State diagnostics()const;

private:
    std::shared_ptr<SourceRuntimeSoundEpOutputResources> ep_;
    SourceRuntimeSoundTableLimits tables_;
    SourceRuntimeSoundFrontendEvents frontend_;
    SourceRuntimeSoundEventPort port_;
    SourceRuntimeSoundInterruptPolicy policy_;
    std::uint32_t stopped_instruction_{};
};

}
