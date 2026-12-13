#pragma once

#include "halo2/detail/native_crt_image.hpp"
#include "physics/runtime/native_tu15_crt_descriptor_mode.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_tu15_crt_stdio {

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State>
void descriptor_device_flag(State &state) {
    using Address = native_crt_image::Addresses<Image>;
    using namespace native_object_tick_detail::boundary;
    constexpr auto pc = Address::crt;
    constexpr auto descriptor_count = Address::data(0x573724u, 0x56b804u);
    constexpr auto descriptor_table = Address::data(0x573740u, 0x56b820u);
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto &g = port.gp;
    auto &flags = port.flags;
    const auto read = [&](std::uint32_t address, unsigned width = 4) {
        return physics_step_detail::r(state.memory, address, width);
    };
    port.at(pc(0x332274u)); g[eax] = read(g[esp] + 4u);
    port.at(pc(0x332278u)); flags.minus(g[eax], read(descriptor_count), 4);
    port.at(pc(0x33227eu));
    if (!flags.cf) {
        port.at(pc(0x332280u)); g[eax] = flags.logic(0, 4);
        port.ret(pc(0x332282u), 0);
        return;
    }
    port.at(pc(0x332283u)); g[ecx] = g[eax];
    port.at(pc(0x332285u)); g[eax] = flags.logic(g[eax] & 0x1fu, 4);
    port.at(pc(0x332288u));
    g[ecx] = native_tu15_crt_descriptor::descriptor_mode_detail::index_shift<true>(flags, g[ecx]);
    port.at(pc(0x33228bu)); g[ecx] = read(descriptor_table + g[ecx] * 4u);
    port.at(pc(0x332292u)); g[eax] *= 5u;
    port.at(pc(0x332295u));
    const auto byte = static_cast<std::uint8_t>(read(g[ecx] + g[eax] * 8u + 4u, 1));
    g[eax] = std::uint32_t(std::int32_t(std::bit_cast<std::int8_t>(byte)));
    port.at(pc(0x33229au)); g[eax] = flags.logic(g[eax] & 0x40u, 4);
    port.ret(pc(0x33229du), 0);
}

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class Device, class Allocate, class Write, class Seek>
void flush_character(State &state, Device device, Allocate allocate, Write write, Seek seek) {
    using Address = native_crt_image::Addresses<Image>;
    using namespace native_object_tick_detail::boundary;
    constexpr auto pc = Address::crt;
    constexpr auto stdout_stream = Address::data(0x46e680u, 0x4695c0u);
    constexpr auto stderr_stream = Address::data(0x46e6a0u, 0x4695e0u);
    constexpr auto descriptor_table = Address::data(0x573740u, 0x56b820u);
    constexpr auto invalid_descriptor = Address::data(0x46ea60u, 0x4699a0u);
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto &g = port.gp;
    auto &flags = port.flags;

    const auto read = [&](std::uint32_t address, unsigned width = 4) {
        return physics_step_detail::r(state.memory, address, width);
    };
    const auto store = [&](std::uint32_t site, std::uint32_t address, std::uint32_t value, unsigned width = 4) {
        physics_step_detail::w(state.memory, state.observe, site, address, width, value);
    };
    const auto load_register = [&](std::uint32_t site, unsigned reg, unsigned base, unsigned offset) {
        port.at(pc(site)); g[reg] = read(g[base] + offset);
    };
    const auto store_register = [&](std::uint32_t site, unsigned base, unsigned offset, unsigned reg) {
        port.at(pc(site)); store(pc(site), g[base] + offset, g[reg]);
    };
    const auto push_register = [&](std::uint32_t site, unsigned reg) {
        port.at(pc(site)); state.push(pc(site), g[reg]);
    };
    const auto clear_cell = [&](std::uint32_t site, unsigned base, unsigned offset) {
        port.at(pc(site));
        const auto address = g[base] + offset;
        (void)read(address);
        store(pc(site), address, flags.logic(0, 4));
    };
    const auto restore = [&] {
        g[esi] = port.pop(pc(0x32d1c6u));
        g[ebx] = port.pop(pc(0x32d1c7u));
        g[ebp] = port.pop(pc(0x32d1c8u));
        port.ret(pc(0x32d1c9u), 0);
    };

    push_register(0x32d0b1u, ebp);
    port.at(pc(0x32d0b2u)); g[ebp] = g[esp];
    push_register(0x32d0b4u, ebx);
    push_register(0x32d0b5u, esi);
    load_register(0x32d0b6u, esi, ebp, 0xcu);
    load_register(0x32d0b9u, eax, esi, 0xcu);
    port.at(pc(0x32d0bcu)); flags.logic(g[eax] & 0x82u, 1);
    load_register(0x32d0beu, ebx, esi, 0x10u);
    port.at(pc(0x32d0c1u));
    bool reject = flags.zf;
    if (!reject) {
        port.at(pc(0x32d0c7u)); flags.logic(g[eax] & 0x40u, 1);
        port.at(pc(0x32d0c9u)); reject = !flags.zf;
    }
    if (!reject) {
        port.at(pc(0x32d0cfu)); flags.logic(g[eax] & 1u, 1);
        port.at(pc(0x32d0d1u));
        if (!flags.zf) {
            clear_cell(0x32d0d3u, esi, 4u);
            port.at(pc(0x32d0d7u)); flags.logic(g[eax] & 0x10u, 1);
            port.at(pc(0x32d0d9u)); reject = flags.zf;
            if (!reject) {
                load_register(0x32d0dfu, ecx, esi, 8u);
                port.at(pc(0x32d0e2u)); g[eax] = flags.logic(g[eax] & ~1u, 4);
                store_register(0x32d0e5u, esi, 0u, ecx);
                store_register(0x32d0e7u, esi, 0xcu, eax);
            }
        }
    }
    if (reject) {
        port.at(pc(0x32d1bdu)); g[eax] = flags.logic(g[eax] | 0x20u, 4);
        store_register(0x32d1c0u, esi, 0xcu, eax);
        port.at(pc(0x32d1c3u)); g[eax] = flags.logic(0xffffffffu, 4);
        restore();
        return;
    }

    load_register(0x32d0eau, eax, esi, 0xcu);
    clear_cell(0x32d0edu, esi, 4u);
    clear_cell(0x32d0f1u, ebp, 0xcu);
    port.at(pc(0x32d0f5u)); g[eax] = flags.logic(g[eax] & ~0x10u, 4);
    port.at(pc(0x32d0f8u)); g[eax] = flags.logic(g[eax] | 2u, 4);
    port.at(pc(0x32d0fbu)); flags.logic(g[eax] & 0x10cu, 2);
    store_register(0x32d0ffu, esi, 0xcu, eax);
    port.at(pc(0x32d102u));
    if (flags.zf) {
        port.at(pc(0x32d104u)); flags.minus(g[esi], stdout_stream, 4);
        port.at(pc(0x32d10au));
        bool standard_stream = flags.zf;
        if (!standard_stream) {
            port.at(pc(0x32d10cu)); flags.minus(g[esi], stderr_stream, 4);
            port.at(pc(0x32d112u)); standard_stream = flags.zf;
        }
        bool need_buffer = true;
        if (standard_stream) {
            push_register(0x32d114u, ebx);
            port.call(pc(0x32d115u), pc(0x32d11au), pc(0x332274u), device);
            port.at(pc(0x32d11au)); flags.logic(g[eax], 4);
            g[ecx] = port.pop(pc(0x32d11cu));
            port.at(pc(0x32d11du)); need_buffer = flags.zf;
        }
        if (need_buffer) {
            push_register(0x32d11fu, esi);
            port.call(pc(0x32d120u), pc(0x32d125u), pc(0x3305e4u), allocate);
            g[ecx] = port.pop(pc(0x32d125u));
        }
    }

    port.at(pc(0x32d126u)); flags.logic(read(g[esi] + 0xcu, 2) & 0x108u, 2);
    push_register(0x32d12cu, edi);
    port.at(pc(0x32d12du));
    if (flags.zf) {
        port.at(pc(0x32d193u)); g[edi] = flags.logic(0, 4);
        port.at(pc(0x32d195u)); g[edi] = flags.increment(g[edi], 4, false);
        push_register(0x32d196u, edi);
        port.at(pc(0x32d197u)); g[eax] = g[ebp] + 8u;
        push_register(0x32d19au, eax);
        push_register(0x32d19bu, ebx);
        port.call(pc(0x32d19cu), pc(0x32d1a1u), pc(0x330ac1u), write);
        port.at(pc(0x32d1a1u)); g[esp] = flags.plus(g[esp], 0xcu, 4);
        store_register(0x32d1a4u, ebp, 0xcu, eax);
    } else {
        load_register(0x32d12fu, eax, esi, 8u);
        load_register(0x32d132u, edi, esi, 0u);
        port.at(pc(0x32d134u)); g[ecx] = g[eax] + 1u;
        store_register(0x32d137u, esi, 0u, ecx);
        load_register(0x32d139u, ecx, esi, 0x18u);
        port.at(pc(0x32d13cu)); g[edi] = flags.minus(g[edi], g[eax], 4);
        port.at(pc(0x32d13eu)); g[ecx] = flags.increment(g[ecx], 4, true);
        port.at(pc(0x32d13fu)); flags.logic(g[edi], 4);
        store_register(0x32d141u, esi, 4u, ecx);
        port.at(pc(0x32d144u));
        bool clear_arguments = false;
        if (!flags.zf && flags.sf == flags.of) {
            push_register(0x32d146u, edi);
            push_register(0x32d147u, eax);
            push_register(0x32d148u, ebx);
            port.call(pc(0x32d149u), pc(0x32d14eu), pc(0x330ac1u), write);
            store_register(0x32d14eu, ebp, 0xcu, eax);
            port.at(pc(0x32d151u)); clear_arguments = true;
        } else {
            port.at(pc(0x32d153u)); flags.minus(g[ebx], 0xffffffffu, 4);
            port.at(pc(0x32d156u));
            if (flags.zf) {
                port.at(pc(0x32d171u)); g[eax] = invalid_descriptor;
            } else {
                port.at(pc(0x32d158u)); g[ecx] = g[ebx];
                port.at(pc(0x32d15au));
                g[ecx] = native_tu15_crt_descriptor::descriptor_mode_detail::index_shift<true>(flags, g[ecx]);
                port.at(pc(0x32d15du)); g[ecx] = read(descriptor_table + g[ecx] * 4u);
                port.at(pc(0x32d164u)); g[eax] = g[ebx];
                port.at(pc(0x32d166u)); g[eax] = flags.logic(g[eax] & 0x1fu, 4);
                port.at(pc(0x32d169u)); g[eax] *= 5u;
                port.at(pc(0x32d16cu)); g[eax] = g[ecx] + g[eax] * 8u;
                port.at(pc(0x32d16fu));
            }
            port.at(pc(0x32d176u)); flags.logic(read(g[eax] + 4u, 1) & 0x20u, 1);
            port.at(pc(0x32d17au));
            if (!flags.zf) {
                port.push(pc(0x32d17cu), 2u);
                port.push(pc(0x32d17eu), 0u);
                push_register(0x32d180u, ebx);
                port.call(pc(0x32d181u), pc(0x32d186u), pc(0x331900u), seek);
                clear_arguments = true;
            }
        }
        if (clear_arguments) {
            port.at(pc(0x32d186u)); g[esp] = flags.plus(g[esp], 0xcu, 4);
        }
        load_register(0x32d189u, eax, esi, 8u);
        port.at(pc(0x32d18cu)); state.set(ecx, read(g[ebp] + 8u, 1), 1, 0);
        port.at(pc(0x32d18fu)); store(pc(0x32d18fu), g[eax], g[ecx] & 0xffu, 1);
        port.at(pc(0x32d191u));
    }

    port.at(pc(0x32d1a7u)); flags.minus(read(g[ebp] + 0xcu), g[edi], 4);
    g[edi] = port.pop(pc(0x32d1aau));
    port.at(pc(0x32d1abu));
    if (flags.zf) {
        load_register(0x32d1b3u, eax, ebp, 8u);
        port.at(pc(0x32d1b6u)); g[eax] = flags.logic(g[eax] & 0xffu, 4);
        port.at(pc(0x32d1bbu));
    } else {
        port.at(pc(0x32d1adu));
        const auto stream_flags = g[esi] + 0xcu;
        store(pc(0x32d1adu), stream_flags, flags.logic(read(stream_flags) | 0x20u, 4));
        port.at(pc(0x32d1b1u));
        port.at(pc(0x32d1c3u)); g[eax] = flags.logic(0xffffffffu, 4);
    }
    restore();
}

} // namespace halo2::native_tu15_crt_stdio
