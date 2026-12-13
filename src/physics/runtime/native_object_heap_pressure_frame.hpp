#pragma once

#include "physics/runtime/native_tu15_world_pressure_2335b0.hpp"

namespace halo2::native_object_heap_pressure_frame {

using namespace native_world_pressure_2335b0;

struct Limits {
    Word second_overflow, first_overflow, main_pool;
    Word usage_scale, top, high, medium, low;
    Word statistics_return;
};

inline constexpr Limits map_pack{
    0x480da8u, 0x480da4u, 0x480da0u, 0x4650a4u, 0x451ff8u,
    0x4650a0u, 0x46509cu, 0x465098u, 0x1487a1u
};
inline constexpr Limits title_update{
    0x486074u, 0x486070u, 0x48606cu, 0x46a144u, 0x456910u,
    0x46a140u, 0x46a13cu, 0x46a138u, 0x149b31u
};

template<bool Literal, class State, class Return>
void classify(State &state, Observations<Literal> observe, const Return &finish) {
    using physics_step_detail::r;
    constexpr Word relocation = 0x1390u;
    const auto &limits = state.image == SourcePhysicsContactImage::TitleUpdate15 ? title_update : map_pack;
    const auto at = [&](Word canonical) { observe.publish(state, observe.pc(canonical, relocation)); };
    auto &g = state.gp;
    auto &flags = state.flags;
    const auto at_most = [&] { return flags.zf || flags.sf != flags.of; };
    const auto push = [&](Word site, unsigned reg) {
        at(site);
        native_crt_stack::push(state, observe.pc(site, relocation), g[reg]);
    };
    const auto pop = [&](Word site, unsigned reg) {
        at(site);
        g[reg] = state.pop();
    };
    const auto exceeds = [&](Word load, Word compare, Word limit) {
        at(load);
        state.xmm[1] = _mm_set_ss(std::bit_cast<float>(r(state.memory, limit)));
        at(compare);
        flags.scalar_compare(state.xmm[1], state.xmm[0], false);
    };

    at(0x148740u);
    g[eax] = r(state.memory, limits.second_overflow);
    push(0x148745u, ebx);
    push(0x148746u, edi);
    at(0x148747u);
    g[edi] = flags.logic(0u, 4);
    at(0x148749u);
    flags.logic(g[eax], 4);
    at(0x14874bu);
    if (!flags.zf) {
        at(0x14874du);
        g[ecx] = r(state.memory, g[eax] + 0x20u);
        at(0x148750u);
        flags.logic(g[ecx], 4);
        at(0x148752u);
        if (!at_most()) {
            at(0x148754u);
            g[edi] = 3u;
        }
    }

    at(0x148759u);
    g[eax] = r(state.memory, limits.first_overflow);
    at(0x14875eu);
    g[ebx] = flags.logic(0u, 4);
    at(0x148760u);
    flags.logic(g[eax], 4);
    at(0x148762u);
    if (!flags.zf) {
        at(0x148764u);
        g[ecx] = r(state.memory, g[eax] + 0x20u);
        at(0x148767u);
        flags.logic(g[ecx], 4);
        at(0x148769u);
        if (!at_most()) {
            at(0x14876bu);
            g[ebx] = 3u;
        }
    }

    at(0x148770u);
    g[eax] = r(state.memory, limits.main_pool);
    at(0x148775u);
    flags.logic(g[eax], 4);
    at(0x148777u);
    if (flags.zf) {
        at(0x1487d9u);
        g[eax] = flags.logic(0u, 4);
    } else {
        at(0x148779u);
        state.xmm[0] = metric::convert(state.xmm[0], r(state.memory, g[eax] + 0xf0340u));
        at(0x148781u);
        state.xmm[0] = metric::scale(state.xmm[0], r(state.memory, limits.usage_scale));
        exceeds(0x148789u, 0x148791u, limits.top);
        push(0x148794u, esi);
        at(0x148795u);
        g[esi] = 3u;
        at(0x14879au);
        if (!flags.cf && !flags.zf) {
            at(0x14879cu);
            native_crt_stack::push(state, observe.pc(0x14879cu, relocation), limits.statistics_return);
            native_world_pressure_2335b0::run(state, observe);
            exceeds(0x1487a1u, 0x1487a9u, limits.high);
            at(0x1487acu);
            if (!flags.cf && !flags.zf) {
                exceeds(0x1487aeu, 0x1487b6u, limits.medium);
                at(0x1487b9u);
                g[esi] = 2u;
                at(0x1487beu);
                if (!flags.cf && !flags.zf) {
                    exceeds(0x1487c0u, 0x1487c8u, limits.low);
                    at(0x1487cbu);
                    g[esi] = 1u;
                    at(0x1487d0u);
                    if (!flags.cf && !flags.zf) {
                        at(0x1487d2u);
                        g[esi] = flags.logic(0u, 4);
                    }
                }
            }
        }
        at(0x1487d4u);
        g[eax] = g[esi];
        pop(0x1487d6u, esi);
        at(0x1487d7u);
    }

    at(0x1487dbu);
    flags.minus(g[eax], g[edi], 4);
    at(0x1487ddu);
    g[ecx] = g[eax];
    at(0x1487dfu);
    if (at_most()) g[ecx] = g[edi];
    at(0x1487e2u);
    flags.minus(g[ebx], g[ecx], 4);
    at(0x1487e4u);
    if (!at_most()) {
        pop(0x1487e6u, edi);
        at(0x1487e7u);
        g[eax] = g[ebx];
        pop(0x1487e9u, ebx);
        finish(observe.pc(0x1487eau, relocation));
        return;
    }
    at(0x1487ebu);
    flags.minus(g[eax], g[edi], 4);
    at(0x1487edu);
    if (at_most()) {
        at(0x1487efu);
        g[eax] = g[edi];
    }
    pop(0x1487f1u, edi);
    pop(0x1487f2u, ebx);
    finish(observe.pc(0x1487f3u, relocation));
}

template<bool Literal, class State>
void run(State &state, Observations<Literal> observe) {
    classify(state, observe, [&](Word pc) {
        observe.publish(state, pc);
        state.pop();
    });
}

} // namespace halo2::native_object_heap_pressure_frame
