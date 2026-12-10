#include "halo2/source_runtime_sound_configuration.hpp"
#include <stdexcept>

namespace halo2 {

bool SourceRuntimeSoundConfiguration::owns_call(const SourcePhysicsContactRuntimeCall& call) {
    return call.instruction==0x38eca3u || call.target==0x38e8c9u;
}

void SourceRuntimeSoundConfiguration::require_call(SourceRuntimeMemory& memory,SourcePhysicsContactMemory& source,
    const SourcePhysicsContactRuntimeCall& call,const SourcePhysicsWorldRuntimeAbi& abi,
    const SourceRuntimeSoundResetResources::ControlLease& control) {
    control.require_passive_context(memory,abi.fs_base);
    if(&source!=&memory || call.tail || call.instruction!=0x38eca3u || call.target!=0x38e8c9u ||
        !control.generation() || abi.gp[1]!=control.source_apu()+8u)
        throw std::invalid_argument("Native audio configuration lacks its original cold caller and APU");
    const auto frame=memory.view(abi.gp[4],4);
    if(frame[0]!=std::byte{0xa8} || frame[1]!=std::byte{0xec} || frame[2]!=std::byte{0x38} || frame[3]!=std::byte{})
        throw std::invalid_argument("Native audio configuration lost its original return frame");
}

SourceRuntimeSoundConfiguration::SourceRuntimeSoundConfiguration(SourceRuntimeMemory& memory,
    SourceRuntimeSoundResetResources& reset,std::shared_ptr<SourceRuntimeSoundDmaResources> dma,
    std::shared_ptr<SdlSoundPlatform> output)
    :ep_(std::make_shared<SourceRuntimeSoundEpOutputResources>(memory,dma,output)),
     tables_(memory,dma,ep_,reset.control_lease()),
     frontend_(memory,reset,*dma,64),
     port_(memory,reset,frontend_,std::move(output)),
     policy_(memory,port_,reset.control_lease()) {}

void SourceRuntimeSoundConfiguration::configure(SourcePhysicsWorldRuntimeAbi& abi,
    SourcePhysicsFactoryFloatingPoint fp,const SourcePhysicsWorldRuntimeServices& services,
    const SourcePhysicsContactRecordObserver& observe) {
    SourceRuntimeSoundEpOutputResources::CallScope ep_scope(ep_.get());
    SourceRuntimeSoundTableLimits::CallScope table_scope(&tables_);
    SourceRuntimeSoundEventPort::CallScope event_scope(&port_);
    stopped_instruction_=policy_.run_initial_prefix(abi,fp,services,observe);
    if(services.instruction)services.instruction(stopped_instruction_);
    // The original next MOV requests method halt together with FECTL bit 3.
    // Halt alone cannot account for the behavior of the complete register write.
    throw std::runtime_error("Original audio configuration requires FECTL bit 3 at 38E8D3 / FE801100 = 88");
}

SourceRuntimeSoundConfiguration::State SourceRuntimeSoundConfiguration::diagnostics()const {
    return {policy_.diagnostics(),port_.state(),stopped_instruction_};
}

}
