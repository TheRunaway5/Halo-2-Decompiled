#pragma once

#include "physics/runtime/native_crt_stack_store.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_tu15_world_small_array {

// Initialize the array descriptor and reserve aligned bytes from the small
// allocation cursor, using the backing allocator when the cursor is full.
// The original thread registration surrounds both allocation paths.
template<class State, class Allocate>
void reserve(State &state, Allocate allocate) {
    using namespace native_object_tick_detail::boundary;
    using physics_step_detail::r;
    using physics_step_detail::w;
    auto &g = state.gp;
    auto &flags = state.flags;
    auto &stack = g[esp];
    auto &result = g[eax];
    auto &allocator = g[ecx];
    auto &available = g[edx];
    auto &size = g[ebx];
    auto &array = g[esi];
    const bool title = state.image == SourcePhysicsContactImage::TitleUpdate15;
    const auto shift = title && state.selected_observation_pcs ? 0x3b50u : 0u;
    const auto at = [&](std::uint32_t pc) {
        if (state.services.instruction) state.services.instruction(pc + shift);
    };
    const auto read = [&](std::uint32_t pc, std::uint32_t address) {
        at(pc);
        return r(state.memory, address, 4u);
    };
    const auto store = [&](std::uint32_t pc, std::uint32_t address, std::uint32_t value) {
        at(pc);
        w(state.memory, state.observe, pc + shift, address, 4u, value);
    };
    const auto push = [&](std::uint32_t pc, std::uint32_t value) {
        at(pc);
        native_crt_stack::push(state, pc + shift, value);
    };
    const auto pop = [&](std::uint32_t pc) {
        at(pc);
        return state.pop();
    };

    push(0x313c90u, 0xffffffffu);
    push(0x313c92u, title ? 0x37f3e8u : 0x37b938u);
    result = read(0x313c97u, state.fs_base);
    push(0x313c9du, result);
    store(0x313c9eu, state.fs_base, stack);
    push(0x313ca5u, allocator);
    push(0x313ca6u, size);
    push(0x313ca7u, array);
    at(0x313ca8u); array = allocator;
    at(0x313caau); result = flags.logic(0u, 4u);
    store(0x313cacu, stack + 8u, array);
    store(0x313cb0u, array, result);
    store(0x313cb2u, array + 4u, result);
    store(0x313cb5u, array + 8u, 0x80000000u);
    size = read(0x313cbcu, stack + 0x1cu);
    allocator = read(0x313cc0u, title ? 0x48c938u : 0x487638u);
    available = read(0x313cc6u, allocator + 0xcu);
    store(0x313cc9u, stack + 0x14u, result);
    at(0x313ccdu); result = 8u * size + 15u;
    at(0x313cd4u); result = flags.logic(result & 0xfffffff0u, 4u);
    at(0x313cd7u); flags.minus(result, available, 4u);
    at(0x313cd9u);
    if (!flags.zf && flags.sf == flags.of) {
        available = read(0x313cdbu, allocator);
        push(0x313cddu, result);
        const auto target = read(0x313cdeu, available + 0x24u);
        native_crt_stack::push(state, 0x313cdeu + shift, title ? 0x317831u : 0x313ce1u);
        allocate(state, target);
        at(0x313ce1u);
    } else {
        push(0x313ce3u, g[ebp]);
        push(0x313ce4u, g[edi]);
        g[edi] = read(0x313ce5u, allocator + 8u);
        at(0x313ce8u); g[ebp] = g[edi] + result;
        at(0x313cebu); available = flags.minus(available, result, 4u);
        at(0x313cedu); result = g[edi];
        g[edi] = pop(0x313cefu);
        store(0x313cf0u, allocator + 8u, g[ebp]);
        store(0x313cf3u, allocator + 0xcu, available);
        g[ebp] = pop(0x313cf6u);
    }
    at(0x313cf7u); allocator = size;
    store(0x313cf9u, array, result);
    at(0x313cfbu); allocator = flags.logic(allocator | 0x80000000u, 4u);
    store(0x313d01u, array + 0xcu, result);
    store(0x313d04u, array + 8u, allocator);
    allocator = read(0x313d07u, stack + 0xcu);
    store(0x313d0bu, array + 0x10u, size);
    at(0x313d0eu); result = array;
    array = pop(0x313d10u);
    size = pop(0x313d11u);
    store(0x313d12u, state.fs_base, allocator);
    at(0x313d19u); stack = flags.plus(stack, 0x10u, 4u);
    pop(0x313d1cu);
    stack += 4u;
}

} // namespace halo2::native_tu15_world_small_array
