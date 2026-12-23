#pragma once
#include "halo2/physics_world_runtime.hpp"
#include <exception>
#include <map>
#include <stdexcept>
namespace halo2 {
// D91D0 receives one radial damage request before enumerating any affected
// objects. A scoped gameplay listener can consume that request independently
// of full diagnostic tracing, without enabling observations on other roots.
class SourceAreaDamageBindingTu15 {
    using Listener = std::function<void(const SourcePhysicsWorldRuntimeAbi &)>;
    const SourcePhysicsContactMemory &memory_;
    Listener listener_;
    SourceAreaDamageBindingTu15 *previous_;
    static SourceAreaDamageBindingTu15 *&current() {
        static thread_local SourceAreaDamageBindingTu15 *value{};
        return value;
    }
public:
    SourceAreaDamageBindingTu15(const SourcePhysicsContactMemory &memory, Listener listener)
        : memory_(memory), listener_(std::move(listener)), previous_(current()) { current() = this; }
    ~SourceAreaDamageBindingTu15() { current() = previous_; }
    SourceAreaDamageBindingTu15(const SourceAreaDamageBindingTu15 &) = delete;
    static void observe(const SourcePhysicsContactMemory &memory, const auto &state) {
        if (auto *active = current(); active && &active->memory_ == &memory)
            active->listener_(state());
    }
};

// Read-only host diagnostics at a complete source entry/return boundary.
using SourcePhysicsEntryObserver=std::function<void(bool,std::uint32_t,const SourcePhysicsWorldRuntimeAbi &)>;
// Function-local TLS preserves one registry per thread across translation
// units without MinGW namespace-scope TLS initializer aliases.
inline std::map<const SourcePhysicsContactMemory *,SourcePhysicsEntryObserver>& source_physics_entry_observers() {
    static thread_local std::map<const SourcePhysicsContactMemory *,SourcePhysicsEntryObserver> value;
    return value;
}
class SourcePhysicsEntryObserverBinding {
 const SourcePhysicsContactMemory &memory_;
public:
 SourcePhysicsEntryObserverBinding(const SourcePhysicsContactMemory &memory,SourcePhysicsEntryObserver observer):memory_(memory) {
  if(!source_physics_entry_observers().emplace(&memory,std::move(observer)).second)
   throw std::runtime_error("Original physics entry diagnostics already bound");
 }
 ~SourcePhysicsEntryObserverBinding(){source_physics_entry_observers().erase(&memory_);}
 SourcePhysicsEntryObserverBinding(const SourcePhysicsEntryObserverBinding &)=delete;
};
class SourcePhysicsEntryObservation {
 SourcePhysicsEntryObserver observer_;
 std::function<SourcePhysicsWorldRuntimeAbi()> state_;
 std::uint32_t entry_{};int exceptions_=std::uncaught_exceptions();
public:
 SourcePhysicsEntryObservation(const SourcePhysicsContactMemory &memory,std::uint32_t entry,std::function<SourcePhysicsWorldRuntimeAbi()> state):entry_(entry) {
  if(entry==0xd91d0u)SourceAreaDamageBindingTu15::observe(memory,state);
  const auto found=source_physics_entry_observers().find(&memory);if(found==source_physics_entry_observers().end())return;
  observer_=found->second;state_=std::move(state);observer_(true,entry_,state_());
 }
 ~SourcePhysicsEntryObservation() noexcept(false) {
  if(observer_ && exceptions_==std::uncaught_exceptions())observer_(false,entry_,state_());
 }
 SourcePhysicsEntryObservation(const SourcePhysicsEntryObservation &)=delete;
};
}
