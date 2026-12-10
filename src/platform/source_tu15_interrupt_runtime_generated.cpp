// Native bindings for the authenticated modified Complex4627 interrupt entries.
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "halo2/source_tu15_interrupt.hpp"
#include "halo2/detail/native_tu15_interrupt.hpp"
namespace halo2 { namespace {
using namespace physics_world_runtime_detail;
struct InterruptState:WorldState {
 const SourceTu15TimerDataOwner &data;
 const SourceTu15InterruptPortOwner &ports;
 InterruptState(M &m,const O &o,const SourcePhysicsContactRuntimeServices &v,
  const SourceTu15TimerDataOwner &d,const SourceTu15InterruptPortOwner &p)
  :WorldState(m,o,v,SourcePhysicsContactImage::TitleUpdate15),data(d),ports(p) {}
};
}
void source_run_tu15_interrupt_runtime(SourcePhysicsContactMemory &m,std::uint32_t entry,
 SourcePhysicsContactRuntimeAbi &abi,SourcePhysicsFactoryFloatingPoint fp,
 const SourcePhysicsContactRuntimeServices &services,const SourcePhysicsContactRecordObserver &observe,
 const SourceTu15TimerDataOwner &data,const SourceTu15InterruptPortOwner &ports) {
 FpScope scope(fp);InterruptState s{m,observe,services,data,ports};s.load(abi);
 try {switch(entry) {
 case 0x80018ba0:native_tu15_interrupt::finish_dispatch(s);break;
 case 0x80014368:native_tu15_interrupt::lower_irql(s);break;
 default:throw std::runtime_error("Unverified original interrupt entry");}}
 catch(...) {abi=s.save();throw;}abi=s.save();
}
} // namespace halo2
