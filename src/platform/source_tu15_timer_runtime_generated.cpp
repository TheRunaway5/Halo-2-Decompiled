// Native bindings for the authenticated modified Complex4627 timer procedures.
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "halo2/source_tu15_timer.hpp"
#include "halo2/detail/native_tu15_kernel_timer.hpp"
namespace halo2 { namespace {
using namespace physics_world_runtime_detail;
struct TimerState:WorldState {
 const SourceTu15TimerDataOwner &data_owner;
 TimerState(M &m,const O &o,const SourcePhysicsContactRuntimeServices &v,const SourceTu15TimerDataOwner &d)
  :WorldState(m,o,v,SourcePhysicsContactImage::TitleUpdate15),data_owner(d) {}
};
}
void source_run_tu15_timer_runtime(SourcePhysicsContactMemory &m,std::uint32_t entry,
 SourcePhysicsContactRuntimeAbi &abi,SourcePhysicsFactoryFloatingPoint fp,
 const SourcePhysicsContactRuntimeServices &services,const SourcePhysicsContactRecordObserver &observe,
 const SourceTu15TimerDataOwner &data_owner) {
 FpScope scope(fp);TimerState s{m,observe,services,data_owner};s.load(abi);
 native_tu15_kernel_timer::TimerProcedures<TimerState> timer{{s}};
 try {switch(entry) {
case 0x800195d6u:timer.set_one_shot();break;
case 0x8001951cu:timer.set_timer();break;
case 0x80014348u:timer.raise_dispatch_level();break;
case 0x8001cd34u:timer.initialize_timer_tables();break;
case 0x8001a384u:timer.initialize_dpc();break;
case 0x800194c0u:timer.initialize_timer();break;
case 0x8001c4cfu:timer.queue_timer_interval();break;
case 0x8001c3cfu:timer.insert_timer();break;
case 0x8001ccacu:timer.select_bucket();break;
default:throw std::runtime_error("Unverified original timer entry");}}
 catch(...) {abi=s.save();throw;}abi=s.save();
}
} // namespace halo2
