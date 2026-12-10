// Complete authenticated TU1.5 power DPC; no production decoder.
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "halo2/native_tu15_startup_timer.hpp"
#include "halo2/detail/native_process_startup.hpp"
namespace halo2 {
void source_run_tu15_power_dpc(SourcePhysicsContactMemory &memory,SourcePhysicsContactRuntimeAbi &abi,
    SourcePhysicsFactoryFloatingPoint fp,const SourcePhysicsContactRuntimeServices &services,
    const SourcePhysicsContactRecordObserver &observe) {
    using namespace physics_world_runtime_detail;
    FpScope scope(fp);WorldState s{memory,observe,services,SourcePhysicsContactImage::TitleUpdate15};s.load(abi);
    native_process_startup::Frame<WorldState> frame{s};
    try {
        const auto automatic_power_down=frame.read(0x2e009du,0x56ee08u);
        frame.flags().minus(automatic_power_down,0,4);
        frame.at(0x2e00a4u);
        if(automatic_power_down) {
            frame.push(0x2e00a6u,0x2e00acu);
            const auto shutdown=r(memory,0x41b704u,4);
            s.required(0x2e00a6u,shutdown,false);
        }
        (void)frame.pop(0x2e00acu);
        frame.stack+=16u;
    }catch(...) {abi=s.save();throw;}
    abi=s.save();
}
}
