#pragma once
#include "halo2/detail/physics_scalar_memory.hpp"

namespace halo2::native_committed_store {
// A guard or pre-write observer sees the instruction's incoming registers.
// The record observer runs after the store and sees its committed registers.
template<class State,class Commit>
void store_and_commit(State &s,std::uint32_t pc,std::uint32_t address,std::uint32_t value,Commit commit) {
    if(s.observe) {
        const SourcePhysicsContactRecordObserver observe=[&](const SourcePhysicsContactRecordStore &event) {
            commit();
            s.observe(event);
        };
        physics_step_detail::w(s.memory,observe,pc,address,4,value);
    } else {
        physics_step_detail::w(s.memory,{},pc,address,4,value);
        commit();
    }
}
template<class State>
void push_word(State &s,std::uint32_t pc,std::uint32_t value) {
    const auto address=s.gp[4]-4u;
    store_and_commit(s,pc,address,value,[&]{s.gp[4]=address;});
}
} // namespace halo2::native_committed_store
