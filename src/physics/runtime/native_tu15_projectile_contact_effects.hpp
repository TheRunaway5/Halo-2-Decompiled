#pragma once

#include "halo2/native_tu15_bsp_surface_2d_kernel.hpp"
#include "physics/runtime/native_crt_stack_store.hpp"
#include "physics/runtime/native_tu15_frame_packed_color.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_tu15_projectile_contact_effects {

// Resolve the projectile definition and impact intensity, then publish its
// contact effect and optional secondary effect through their existing owners.
template<bool Literal, class State, class Invoke>
void publish(State &state, Invoke invoke) {
    using namespace native_object_tick_detail::boundary;
    using namespace native_bsp_surface_2d_detail;
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto &g = state.gp;
    auto &x = state.xmm;
    auto &flags = state.flags;
    auto &stack = g[esp];
    auto &value = g[eax];
    auto &point = g[ecx];
    auto &definition = g[edx];
    auto &object = g[ebx];
    auto &tags = g[ebp];
    auto &impact = g[esi];
    auto &objects = g[edi];
    const auto at = [&](std::uint32_t pc) { port.at(pc); };
    const auto read = [&](std::uint32_t pc, std::uint32_t address, unsigned width = 4u) {
        return port.read(pc, address, width);
    };
    const auto sample = [&](std::uint32_t pc, std::uint32_t address) { return scalar(read(pc, address)); };
    const auto save = [&](std::uint32_t pc, std::uint32_t address, unsigned lane) {
        port.store(pc, address, 4u, std::bit_cast<std::uint32_t>(_mm_cvtss_f32(x[lane])));
    };
    const auto push = [&](std::uint32_t pc, std::uint32_t value) {
        at(pc);
        native_crt_stack::push(state, pc, value);
    };
    const auto call = [&](std::uint32_t pc, std::uint32_t resume, std::uint32_t target) {
        push(pc, resume);
        invoke(state, target, pc);
    };

    at(0xfbe40u); stack = flags.minus(stack, 0x3cu, 4u);
    value = read(0xfbe43u, 0x4ecbd0u);
    push(0xfbe48u, object);
    push(0xfbe49u, tags);
    tags = read(0xfbe4au, 0x4f0414u);
    push(0xfbe50u, objects);
    objects = read(0xfbe51u, value + 0x44u);
    value = read(0xfbe54u, stack + 0x4cu);
    at(0xfbe58u); value = flags.logic(value & 0xffffu, 4u);
    at(0xfbe5du); definition = 3u * value;
    object = read(0xfbe60u, objects + 4u * definition + 8u);
    value = read(0xfbe64u, object);
    at(0xfbe66u); value = flags.logic(value & 0xffffu, 4u);
    at(0xfbe6bu); value = flags.shift(value, 4u, 4u);
    definition = read(0xfbe6eu, tags + value + 8u);
    value = read(0xfbe72u, point);
    port.store(0xfbe74u, stack + 0x18u, 4u, value);
    value = read(0xfbe78u, point + 8u);
    port.store(0xfbe7bu, stack + 0x10u, 4u, definition);
    definition = read(0xfbe7fu, point + 4u);
    point = read(0xfbe82u, 0x474d1cu);
    port.store(0xfbe88u, stack + 0x20u, 4u, value);
    at(0xfbe8cu); value = stack + 0x18u;
    port.store(0xfbe90u, stack + 0x1cu, 4u, definition);
    call(0xfbe94u, 0xfbe99u, 0x122b60u);

    at(0xfbe99u); x[5] = x[0];
    x[5] = multiply(x[5], sample(0xfbe9cu, 0x46a174u));
    at(0xfbea4u); x[0] = _mm_setzero_ps();
    at(0xfbea7u); flags.scalar_compare(x[0], x[5], false);
    save(0xfbeaau, stack + 0xcu, 5u);
    at(0xfbeb0u);
    bool clamp = !flags.cf && !flags.zf;
    if (!clamp) {
        x[0] = sample(0xfbeb2u, 0x46a0d0u);
        at(0xfbebau); flags.scalar_compare(x[5], x[0], false);
        at(0xfbebdu);
        clamp = !flags.cf && !flags.zf;
    }
    if (clamp) {
        save(0xfbebfu, stack + 0xcu, 0u);
        at(0xfbec5u); x[5] = x[0];
    }

    definition = read(0xfbec8u, stack + 0x10u);
    value = read(0xfbeccu, definition + 0x58u);
    at(0xfbecfu); flags.minus(value, 0xffffffffu, 4u);
    port.store(0xfbed2u, stack + 0x14u, 4u, value);
    at(0xfbed6u);
    if (!flags.zf) {
        flags.minus(read(0xfbed8u, impact), 4u, 4u);
        state.set(ecx, read(0xfbedbu, definition + 0x1au, 1u), 1u);
        at(0xfbedeu); definition = point & 0xffu;
        at(0xfbee1u);
        if (flags.zf) {
            value = read(0xfbee3u, impact + 0x40u);
            at(0xfbee6u); value = flags.logic(value & 0xffffu, 4u);
            at(0xfbeebu); definition = 3u * value;
            value = read(0xfbeeeu, objects + definition * 4u + 8u);
            definition = read(0xfbef2u, value);
            at(0xfbef4u); definition = flags.logic(definition & 0xffffu, 4u);
            at(0xfbefau); definition = flags.shift(definition, 4u, 4u);
            value = read(0xfbefdu, tags + definition + 8u);
            state.set(eax, read(0xfbf01u, value + 0x1au, 1u), 1u);
            at(0xfbf04u); flags.minus(point & 0xffu, value & 0xffu, 1u);
            at(0xfbf06u);
            if (flags.cf || flags.zf) {
                at(0xfbf08u); state.set(eax, point, 1u);
            }
            at(0xfbf0au); definition = value & 0xffu;
        }
        value = read(0xfbf0du, stack + 0xcu);
        push(0xfbf11u, value);
        at(0xfbf12u); objects = flags.logic(0u, 4u);
        state.set(edi, read(0xfbf14u, impact + 0x24u, 2u), 2u);
        at(0xfbf18u); point = impact + 0x1cu;
        push(0xfbf1bu, point);
        at(0xfbf1cu); value = stack + 0x20u;
        push(0xfbf20u, value);
        at(0xfbf21u); point = impact + 0x28u;
        at(0xfbf24u); value = impact + 8u;
        push(0xfbf27u, objects);
        push(0xfbf28u, definition);
        at(0xfbf29u); definition = flags.plus(definition, 0xau, 4u);
        push(0xfbf2cu, definition);
        definition = read(0xfbf2du, stack + 0x64u);
        push(0xfbf31u, definition);
        definition = read(0xfbf32u, stack + 0x30u);
        push(0xfbf36u, definition);
        call(0xfbf37u, 0xfbf3cu, 0x18af70u);
        x[5] = sample(0xfbf3cu, stack + 0xcu);
        definition = read(0xfbf42u, stack + 0x10u);
    }

    flags.minus(read(0xfbf46u, definition + 0x100u), 0xffffffffu, 4u);
    at(0xfbf4du);
    if (!flags.zf) {
        value = read(0xfbf4fu, stack + 0x50u);
        point = read(0xfbf53u, value);
        port.store(0xfbf55u, stack + 0x24u, 4u, point);
        point = read(0xfbf59u, value + 4u);
        value = read(0xfbf5cu, value + 8u);
        port.store(0xfbf5fu, stack + 0x2cu, 4u, value);
        at(0xfbf63u); value = impact + 0x28u;
        port.store(0xfbf66u, stack + 0x28u, 4u, point);
        if (!native_frame_packed_color::transfer_port(port, 0xfbf6au, 0xfbf6fu))
            call(0xfbf6au, 0xfbf6fu, 0x18bbc0u);
        point = read(0xfbf6fu, 0x474d04u);
        definition = read(0xfbf75u, definition + 0x100u);
        port.store(0xfbf7bu, stack + 0x30u, 4u, value);
        value = read(0xfbf7fu, point);
        port.store(0xfbf81u, stack + 0x34u, 4u, value);
        value = read(0xfbf85u, point + 4u);
        point = read(0xfbf88u, point + 8u);
        port.store(0xfbf8bu, stack + 0x38u, 4u, value);
        value = read(0xfbf8fu, object + 0x28u);
        port.store(0xfbf92u, stack + 0x3cu, 4u, point);
        point = read(0xfbf96u, object + 0x2cu);
        push(0xfbf99u, definition);
        at(0xfbf9au); definition = stack + 0x28u;
        port.store(0xfbf9eu, stack + 0x44u, 4u, value);
        port.store(0xfbfa2u, stack + 0x48u, 4u, point);
        at(0xfbfa6u); x[0] = x[5];
        call(0xfbfa9u, 0xfbfaeu, 0x18c3e0u);
    }
    objects = port.pop(0xfbfaeu);
    tags = port.pop(0xfbfafu);
    object = port.pop(0xfbfb0u);
    at(0xfbfb1u); stack = flags.plus(stack, 0x3cu, 4u);
    port.ret(0xfbfb4u, 8u);
}

} // namespace halo2::native_tu15_projectile_contact_effects
