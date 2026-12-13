#pragma once

#include "halo2/detail/native_crt_image.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_tu15_crt_double_category {

// Return the CRT's binary64 category: ordinary value (0), positive or
// negative infinity (1 or 2), quiet or signaling NaN (3 or 4). Inspect the
// retained words directly so classification leaves the x87 state alone.
template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State>
void classify(State &state) {
    using namespace native_object_tick_detail::boundary;
    constexpr auto pc = native_crt_image::Addresses<Image>::crt;
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto &g = port.gp;
    auto &flags = port.flags;
    const auto word = [&](unsigned offset) {
        return physics_step_detail::r(state.memory, g[ebp] + offset);
    };
    const auto return_category = [&] {
        g[eax] = port.pop(pc(0x32ec17u));
        g[ebp] = port.pop(pc(0x32ec18u));
        port.ret(pc(0x32ec19u), 0);
    };

    port.at(pc(0x32ebc3u)); state.push(pc(0x32ebc3u), g[ebp]);
    port.at(pc(0x32ebc4u)); g[ebp] = g[esp];
    port.at(pc(0x32ebc6u)); g[edx] = flags.logic(0, 4);
    port.at(pc(0x32ebc8u)); flags.minus(word(0xcu), 0x7ff00000u, 4);
    port.at(pc(0x32ebcfu));
    if (flags.zf) {
        port.at(pc(0x32ebd1u)); flags.minus(word(8u), g[edx], 4);
        port.at(pc(0x32ebd4u));
        if (flags.zf) {
            port.at(pc(0x32ebd6u)); g[eax] = flags.logic(0, 4);
            port.at(pc(0x32ebd8u)); g[eax] = flags.increment(g[eax], 4, false);
            g[ebp] = port.pop(pc(0x32ebd9u));
            port.ret(pc(0x32ebdau), 0);
            return;
        }
    } else {
        port.at(pc(0x32ebdbu)); flags.minus(word(0xcu), 0xfff00000u, 4);
        port.at(pc(0x32ebe2u));
        if (flags.zf) {
            port.at(pc(0x32ebe4u)); flags.minus(word(8u), g[edx], 4);
            port.at(pc(0x32ebe7u));
            if (flags.zf) {
                port.push(pc(0x32ebe9u), 2u);
                port.at(pc(0x32ebebu));
                return_category();
                return;
            }
        }
    }

    // The four-byte read straddles the binary64 high word and the next
    // stack word. Retain that access width and timing even though only
    // the exponent and quiet bit affect the classification.
    port.at(pc(0x32ebedu)); g[ecx] = word(0xeu);
    port.at(pc(0x32ebf0u)); g[eax] = 0x7ff8u;
    port.at(pc(0x32ebf5u)); g[ecx] = flags.logic(g[ecx] & g[eax], 4);
    port.at(pc(0x32ebf7u)); flags.minus(g[ecx], g[eax], 2);
    port.at(pc(0x32ebfau));
    if (flags.zf) {
        port.push(pc(0x32ebfcu), 3u);
        port.at(pc(0x32ebfeu));
        return_category();
        return;
    }

    port.at(pc(0x32ec00u)); flags.minus(g[ecx], 0x7ff0u, 2);
    port.at(pc(0x32ec05u));
    if (flags.zf) {
        port.at(pc(0x32ec07u)); flags.logic(word(0xcu) & 0x7ffffu, 4);
        port.at(pc(0x32ec0eu));
        bool has_payload = !flags.zf;
        if (!has_payload) {
            port.at(pc(0x32ec10u)); flags.minus(word(8u), g[edx], 4);
            port.at(pc(0x32ec13u)); has_payload = !flags.zf;
        }
        if (has_payload) {
            port.push(pc(0x32ec15u), 4u);
            return_category();
            return;
        }
    }
    port.at(pc(0x32ec1au)); g[eax] = flags.logic(0, 4);
    g[ebp] = port.pop(pc(0x32ec1cu));
    port.ret(pc(0x32ec1du), 0);
}

} // namespace halo2::native_tu15_crt_double_category
