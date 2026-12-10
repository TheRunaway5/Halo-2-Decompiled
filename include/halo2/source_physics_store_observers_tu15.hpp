#pragma once
#include "halo2/physics_contact_record.hpp"
#include <utility>
namespace halo2 {
// The public read-only registration promises a collector that does not
// change the active backing or callback policy. Carry that promise with the
// callback so an unrelated observer cannot inherit it from the World.
struct SourceReadOnlyPhysicsStoreObserverTu15 {
    SourcePhysicsContactRecordObserver callback;

    void operator()(const SourcePhysicsContactRecordStore &store) const { callback(store); }
};

inline bool source_physics_store_observer_is_read_only_tu15(const SourcePhysicsContactRecordObserver &observer) {
    return !observer || observer.target<SourceReadOnlyPhysicsStoreObserverTu15>() != nullptr;
}

// Each listener receives the same real store exactly once. Hold owning copies
// for this call so replacing a registration cannot invalidate an active tee.
inline SourcePhysicsContactRecordObserver source_physics_store_observers_tu15(
    SourcePhysicsContactRecordObserver caller,SourcePhysicsContactRecordObserver registered) {
    if(!caller)return registered;
    if(!registered)return caller;
    return [caller=std::move(caller),registered=std::move(registered)](const auto &store){
        caller(store);registered(store);
    };
}
}
