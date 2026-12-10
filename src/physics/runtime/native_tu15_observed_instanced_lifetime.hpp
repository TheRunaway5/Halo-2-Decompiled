#pragma once

#include "gameplay/weapons/native_tu15_weapon_reload.hpp"

namespace halo2::native_tu15_observed_instanced_lifetime {
using namespace native_tu15_weapon_reload;

inline constexpr std::uint32_t exception_handler = 0x37e088u;
inline constexpr std::uint32_t shape_class = 0x461e24u;
inline constexpr std::uint32_t base_shape_class = 0x461d68u;
inline constexpr unsigned code_reference_count = 0x24u;

template<class State, class Invoke>
void call_virtual(Frame<State> &frame, std::uint32_t pc, std::uint32_t continuation,
                  std::uint32_t slot, Invoke invoke) {
    frame.at(pc);
    const auto target = r(frame.state.memory, slot, 4u);
    native_two_bone_solve::push_word(frame.state, pc, continuation);
    invoke(frame.state, target, pc);
}

template<class State>
void initialize_cache(State &state) {
    Frame frame{state};
    frame.at(0x2e96a0u);
    const auto cache = frame.gp[eax] = frame.gp[ecx];
    frame.store(0x2e96a2u, cache + 0x44u, 4u, 0u);
    frame.finish(0x2e96a9u, 0u);
}

template<class State>
void add_code_reference(State &state) {
    Frame frame{state};
    constexpr auto pc = 0x30aa40u;
    frame.at(pc);
    const auto count = frame.gp[ecx] + code_reference_count;
    const auto bumped = frame.flags.increment(r(state.memory, count, 4u), 4u, false);
    w(state.memory, state.observe, pc, count, 4u, bumped);
    frame.finish(0x30aa43u, 0u);
}

template<class State, class Free>
void release_code_reference(State &state, Free free_code) {
    Frame frame{state};
    auto &allocator = frame.gp[eax], &code = frame.gp[ecx], &methods = frame.gp[edx];
    constexpr auto release = 0x30aa50u;
    frame.at(release);
    const auto count = code + code_reference_count;
    const auto decremented = frame.flags.increment(r(state.memory, count, 4u), 4u, true);
    w(state.memory, state.observe, release, count, 4u, decremented);
    frame.at(0x30aa53u);
    if (frame.flags.zf) {
        allocator = frame.read(0x30aa55u, 0x48c938u);
        methods = frame.read(0x30aa5au, allocator);
        frame.push(0x30aa5cu, code);
        frame.at(0x30aa5du);
        code = allocator;
        call_virtual(frame, 0x30aa5fu, 0x30aa62u, methods + 4u, free_code);
    }
    frame.finish(0x30aa62u, 0u);
}

template<class State, class AddReference>
void initialize_shape(State &state, AddReference add_reference) {
    Frame frame{state};
    auto &result = frame.gp[eax], &argument = frame.gp[ecx], &stack = frame.gp[esp], &shape = frame.gp[esi];
    frame.push(0x2e9790u, 0xffffffffu);
    frame.push(0x2e9792u, exception_handler);
    result = frame.read(0x2e9797u, state.fs_base);
    frame.push(0x2e979du, result);
    frame.store(0x2e979eu, state.fs_base, 4u, stack);
    frame.push(0x2e97a5u, argument);
    result = frame.read(0x2e97a6u, stack + 0x14u);
    frame.push(0x2e97aau, shape);
    frame.at(0x2e97abu);
    shape = argument;
    frame.at(0x2e97adu);
    argument = frame.flags.logic(0u, 4u);
    frame.store(0x2e97afu, shape + 6u, 2u, 1u);
    frame.store(0x2e97b5u, shape + 8u, 4u, argument);
    frame.store(0x2e97b8u, shape, 4u, base_shape_class);
    frame.store(0x2e97beu, shape + 12u, 4u, result);
    frame.at(0x2e97c1u);
    const auto collection_references = result + 6u;
    const auto incremented = frame.flags.increment(r(state.memory, collection_references, 2u), 2u, false);
    w(state.memory, state.observe, 0x2e97c1u, collection_references, 2u, incremented);
    frame.store(0x2e97c5u, stack + 4u, 4u, shape);
    frame.store(0x2e97c9u, stack + 0x10u, 4u, argument);
    argument = frame.read(0x2e97cdu, stack + 0x1cu);
    frame.store(0x2e97d1u, shape, 4u, shape_class);
    frame.store(0x2e97d7u, shape + 0x10u, 4u, argument);
    frame.child(0x2e97dau, 0x2e97dfu, add_reference);
    argument = frame.read(0x2e97dfu, stack + 8u);
    frame.at(0x2e97e3u);
    result = shape;
    frame.pop(0x2e97e5u, esi);
    frame.store(0x2e97e6u, state.fs_base, 4u, argument);
    frame.at(0x2e97edu);
    stack = frame.flags.plus(stack, 0x10u, 4u);
    frame.finish(0x2e97f0u, 8u);
}

template<class State, class ReleaseCode, class DestroyCollection>
void destroy_shape(State &state, ReleaseCode release_code, DestroyCollection destroy_collection) {
    Frame frame{state};
    auto &result = frame.gp[eax], &argument = frame.gp[ecx], &stack = frame.gp[esp], &shape = frame.gp[esi];
    frame.push(0x2e96b0u, 0xffffffffu);
    frame.push(0x2e96b2u, exception_handler);
    result = frame.read(0x2e96b7u, state.fs_base);
    frame.push(0x2e96bdu, result);
    frame.store(0x2e96beu, state.fs_base, 4u, stack);
    frame.push(0x2e96c5u, argument);
    frame.push(0x2e96c6u, shape);
    frame.at(0x2e96c7u);
    shape = argument;
    frame.store(0x2e96c9u, stack + 4u, 4u, shape);
    frame.store(0x2e96cdu, shape, 4u, shape_class);
    argument = frame.read(0x2e96d3u, shape + 0x10u);
    frame.store(0x2e96d6u, stack + 0x10u, 4u, 0u);
    frame.child(0x2e96deu, 0x2e96e3u, release_code);
    frame.at(0x2e96e3u);
    argument = shape;
    frame.store(0x2e96e5u, stack + 0x10u, 4u, 0xffffffffu);
    frame.child(0x2e96edu, 0x2e96f2u, destroy_collection);
    argument = frame.read(0x2e96f2u, stack + 8u);
    frame.pop(0x2e96f6u, esi);
    frame.store(0x2e96f7u, state.fs_base, 4u, argument);
    frame.at(0x2e96feu);
    stack = frame.flags.plus(stack, 0x10u, 4u);
    frame.finish(0x2e9701u, 0u);
}

template<class State, class Reserved, class Destroy, class Dispose>
void release_collection(State &state, Reserved is_reserved, Destroy destroy, Dispose dispose) {
    Frame frame{state};
    auto &flags = frame.flags;
    auto &value = frame.gp[eax], &receiver = frame.gp[ecx], &stack = frame.gp[esp];
    auto &shape = frame.gp[esi], &collection = frame.gp[edi];
    constexpr unsigned collection_refs = 6u;

    frame.push(0x1f3600u, shape);
    frame.at(0x1f3601u);
    shape = receiver;
    frame.push(0x1f3603u, collection);
    collection = frame.read(0x1f3604u, shape + 0xcu);
    frame.store(0x1f3607u, shape, 4u, base_shape_class);
    frame.at(0x1f360du);
    const auto count = collection + collection_refs;
    const auto remaining = flags.increment(r(state.memory, count, 2u), 2u, true);
    w(state.memory, state.observe, 0x1f360du, count, 2u, remaining);
    state.set(eax, frame.read(0x1f3611u, collection + collection_refs, 2u), 2u);
    frame.at(0x1f3615u);
    if (flags.zf) {
        frame.push(0x1f3617u, collection);
        frame.child(0x1f3618u, 0x1f361du, is_reserved);
        frame.at(0x1f361du);
        stack = flags.plus(stack, 4u, 4u);
        frame.at(0x1f3620u);
        flags.logic(value & 0xffu, 1u);
        frame.at(0x1f3622u);
        if (flags.zf) {
            value = frame.read(0x1f362cu, collection);
            frame.push(0x1f362eu, 1u);
            frame.at(0x1f3630u);
            receiver = collection;
            call_virtual(frame, 0x1f3632u, 0x1f3634u, value, destroy);
        } else {
            frame.store(0x1f3624u, collection + collection_refs, 2u, 1u);
            frame.at(0x1f362au);
        }
    }

    frame.at(0x1f3634u);
    value = flags.logic(0u, 4u);
    state.set(eax, frame.read(0x1f3636u, shape + 4u, 2u), 2u);
    frame.at(0x1f363au);
    flags.logic((value >> 8u) & 0xffu, 1u);
    frame.store(0x1f363cu, shape, 4u, 0x45eddcu);
    frame.at(0x1f3642u);
    if (flags.sf) {
        frame.at(0x1f3644u);
        value = flags.logic(value & 0x7fffu, 4u);
        frame.push(0x1f3649u, 0u);
        frame.at(0x1f364bu);
        receiver = shape;
        frame.store(0x1f364du, shape + 4u, 2u, value & 0xffffu);
        frame.child(0x1f3651u, 0x1f3656u, dispose);
    }
    frame.pop(0x1f3656u, edi);
    frame.store(0x1f3657u, shape, 4u, 0x45edf0u);
    frame.pop(0x1f365du, esi);
    frame.finish(0x1f365eu, 0u);
}

} // namespace halo2::native_tu15_observed_instanced_lifetime
