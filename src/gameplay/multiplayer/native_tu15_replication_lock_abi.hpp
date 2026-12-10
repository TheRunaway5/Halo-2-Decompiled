#pragma once

#include "halo2/native_tu15_retained_counter_update.hpp"
#include "physics/runtime/native_tu15_two_bone_solve.hpp"

namespace halo2::native_replication_lock_detail {

using namespace native_object_tick_detail::boundary;

// 2DC124 reads the current game thread ID through the original TLS record.
template<class State>
void read_thread_id(State &state, std::uint32_t site, std::uint32_t resume) {
    state.instruction_literal(site);
    native_two_bone_solve::push_word(state, site, resume);
    state.instruction_literal(0x2dc124u);
    const auto thread = physics_step_detail::r(state.memory, state.fs_base + 0x28u);
    state.gp[eax] = thread;
    state.instruction_literal(0x2dc12au);
    state.gp[eax] = physics_step_detail::r(state.memory, thread + 0x12cu);
    state.instruction_literal(0x2dc130u);
    (void)state.pop();
}

// The retained storage admits and commits the whole locked operand once.
// Publish the exchange result and flags before reporting the completed write.
template<class State>
void exchange_add(State &state, std::uint32_t site) {
    state.instruction_literal(site);
    const auto address = state.gp[ecx];
    const auto adjustment = state.gp[eax];
    auto *storage = dynamic_cast<NativeTu15RetainedCounterStorage *>(&state.memory);
    if (!storage)
        throw std::runtime_error("Replication counter exchange requires checked read-modify-write storage");
    if (const auto *domain = dynamic_cast<const NativeTu15RetainedStoreObservationDomain *>(&state.memory))
        domain->require_retained_extent(address, 4u);
    const auto &observer = native_tu15_effective_store_observer(state.memory, state.observe);
    const bool observe = native_tu15_observes_retained_store(state.memory, observer, site, address, 4u);
    const auto result = storage->adjust_counter(address, 4u, adjustment);
    std::uint32_t previous{};
    for (unsigned index = 0; index < 4; ++index)
        previous |= std::to_integer<std::uint32_t>(result.before[index]) << (index * 8u);
    state.flags.plus(previous, adjustment, 4);
    state.gp[eax] = previous;
    if (observe)
        observer({site, address, {result.before.begin(), result.before.end()},
                  {result.written.begin(), result.written.end()}});
}

// The allocator lock uses EDX as the desired CAS word and EAX as the
// comparison register. XCHG uses EAX and leaves the incoming flags intact.
template<bool Compare, class State>
void exchange_lock_word(State &state, std::uint32_t site) {
    state.instruction_literal(site);
    const auto address = state.gp[ecx];
    const auto accumulator = state.gp[eax];
    auto *storage = dynamic_cast<NativeTu15RetainedCounterStorage *>(&state.memory);
    if (!storage)
        throw std::runtime_error("Replication lock exchange requires checked retained storage");
    if (const auto *domain = dynamic_cast<const NativeTu15RetainedStoreObservationDomain *>(&state.memory))
        domain->require_retained_extent(address, 4u);
    const auto &observer = native_tu15_effective_store_observer(state.memory, state.observe);
    const bool observe = native_tu15_observes_retained_store(state.memory, observer, site, address, 4u);
    const auto result = storage->exchange_word(
        address, Compare ? state.gp[edx] : accumulator,
        Compare ? std::optional<std::uint32_t>{accumulator} : std::nullopt);
    state.gp[eax] = native_tu15_retained_word(result.before);
    if constexpr (Compare)
        state.flags.minus(accumulator, state.gp[eax], 4u);
    if (observe)
        observer({site, address, {result.before.begin(), result.before.end()},
                  {result.written.begin(), result.written.end()}});
}

} // namespace halo2::native_replication_lock_detail
