// Complete owned modified Complex4627 kernel301, native conversion binding.
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "halo2/source_tu15_status.hpp"
#include "halo2/detail/native_tu15_status.hpp"
namespace halo2 { namespace {
using namespace physics_world_runtime_detail;
}
void source_run_tu15_status_runtime(SourcePhysicsContactMemory &m,
    SourcePhysicsContactRuntimeAbi &abi,SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsContactRuntimeServices &services,const SourcePhysicsContactRecordObserver &observe) {
    FpScope scope(fp);WorldState s{m,observe,services,SourcePhysicsContactImage::TitleUpdate15};s.load(abi);
    try {native_tu15_status::convert(s);} catch(...) {abi=s.save();throw;}abi=s.save();
}
}
