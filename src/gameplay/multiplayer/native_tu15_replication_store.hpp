#pragma once

#include "halo2/detail/physics_scalar_memory.hpp"

namespace halo2::native_replication_store_detail {

template<class State, class Commit>
void store_and_commit(State &state, std::uint32_t site, std::uint32_t address,
                      unsigned width, std::uint32_t value, Commit commit) {
    if (state.observe) {
        const SourcePhysicsContactRecordObserver observer = [&](const auto &record) {
            commit();
            state.observe(record);
        };
        physics_step_detail::w(state.memory, observer, site, address, width, value);
    } else {
        physics_step_detail::w(state.memory, {}, site, address, width, value);
        commit();
    }
}

} // namespace halo2::native_replication_store_detail
