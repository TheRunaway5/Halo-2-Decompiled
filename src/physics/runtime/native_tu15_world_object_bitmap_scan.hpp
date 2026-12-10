#pragma once

#include "physics/runtime/native_tu15_collision_ray_object_bounds_shift.hpp"
#include "physics/runtime/native_tu15_two_bone_solve.hpp"

#include <cstdlib>

namespace halo2::native_world_object_bitmap_scan {
using namespace native_world_leaves_detail;
using physics_step_detail::f;
using physics_step_detail::r;

template<class State>
struct Frame {
    State &state;
    decltype(State::gp) &gp = state.gp;
    decltype(State::flags) &flags = state.flags;

    void at(std::uint32_t pc) {
        if (state.services.instruction) state.services.instruction(pc);
    }
    void push(std::uint32_t pc, unsigned reg) {
        at(pc);
        native_two_bone_solve::push_word(state,pc,gp[reg]);
    }
    void pop(std::uint32_t pc, unsigned reg) {
        at(pc);
        gp[reg] = state.pop();
    }
};

template<class State>
bool enabled(const State &state) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_WORLD_OBJECT_BITMAP_SCAN");
        return value && *value && *value != '0';
    }();
    return !reference && state.selected_observation_pcs && state.image == SourcePhysicsContactImage::TitleUpdate15;
}

template<class Flags>
std::uint32_t bitmap_word_index(Flags &flags, std::uint32_t index) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    const auto previous = flags.bits();
    auto seed = ((previous & 0xd5u) << 8u) | ((previous >> 11u) & 1u);
    unsigned overflow{};
    asm volatile("addb $127,%%al;sahf;sarl $5,%2;seto %%dl;lahf;movzbl %%ah,%%eax"
                 : "+&a"(seed), "=&d"(overflow), "+&r"(index) :: "cc");
    flags.load((seed & 0xd5u) | ((overflow & 1u) << 11u));
    return index;
#else
    return flags.right(index,5u,4u,true);
#endif
}

template<class State>
void finish(State &state) {
    Frame frame{state};
    frame.pop(0x230f9cu,edi);
    frame.pop(0x230f9du,esi);
    frame.pop(0x230f9eu,ebp);
    frame.at(0x230f9fu);
    state.pop();
    frame.gp[esp] += 4u;
}

template<bool Begin, class State>
bool find_next(State &state) {
    Frame frame{state};
    auto &g = frame.gp;
    auto &flags = frame.flags;
    if constexpr (Begin) {
        frame.at(0x230f60u);
        state.xmm[0] = _mm_set_ss(f(r(state.memory,0x455dc4u,4)));
        frame.push(0x230f68u,ebp);
        frame.push(0x230f69u,esi);
        frame.push(0x230f6au,edi);
        frame.at(0x230f6bu);
        g[edi] = r(state.memory,0x4f54f4u,4);
        frame.at(0x230f71u);
        g[eax] = flags.logic(0xffffffffu,4u);
    }

    frame.at(0x230f74u);
    g[eax] = flags.increment(g[eax],4u,false);
    frame.at(0x230f75u);
    if (flags.sf) return false;
    frame.at(0x230f77u);
    g[esi] = r(state.memory,g[edi]+0x38u,4);
    frame.at(0x230f7au);
    flags.minus(g[eax],g[esi],4u);
    frame.at(0x230f7cu);
    if (flags.sf == flags.of) return false;
    frame.at(0x230f7eu);
    g[edx] = r(state.memory,g[edi]+0x48u,4);

    do {
        frame.at(0x230f81u);
        g[ecx] = g[eax];
        frame.at(0x230f83u);
        g[ecx] = flags.logic(g[ecx]&0x1fu,4u);
        frame.at(0x230f86u);
        g[ebp] = 1u;
        frame.at(0x230f8bu);
        g[ebp] = native_tu15_observed_collision_ray_entry::shift_object_category(flags,g[ebp],g[ecx]&0xffu);
        frame.at(0x230f8du);
        g[ecx] = g[eax];
        frame.at(0x230f8fu);
        g[ecx] = bitmap_word_index(flags,g[ecx]);
        frame.at(0x230f92u);
        flags.logic(r(state.memory,g[edx]+g[ecx]*4u,4)&g[ebp],4u);
        frame.at(0x230f95u);
        if (!flags.zf) {
            frame.at(0x230fa2u);
            flags.minus(g[eax],0xffffffffu,4u);
            frame.at(0x230fa5u);
            return !flags.zf;
        }
        frame.at(0x230f97u);
        g[eax] = flags.increment(g[eax],4u,false);
        frame.at(0x230f98u);
        flags.minus(g[eax],g[esi],4u);
        frame.at(0x230f9au);
    } while (flags.sf != flags.of);
    return false;
}
} // namespace halo2::native_world_object_bitmap_scan
