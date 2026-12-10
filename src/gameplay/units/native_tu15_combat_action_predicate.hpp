#pragma once

#include "physics/runtime/native_tu15_world_leaves.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <bit>
#include <cstdlib>

namespace halo2::native_combat_action_predicate {
using physics_world_runtime_detail::WorldState;
using native_tu15_leaves::ordered_difference_ss;
using native_tu15_leaves::ordered_mul_ss;
using native_world_leaves_detail::ordered_add_ss;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ecx;
using native_world_leaves_detail::edx;

class Predicate {
    WorldState &state;
    decltype(WorldState::xmm) &xmm = state.xmm;
    decltype(WorldState::flags) &flags = state.flags;

    void at(std::uint32_t site) { state.instruction_literal(site); }

    __m128 read_scalar(std::uint32_t site, std::uint32_t address) {
        at(site);
        const auto bits = physics_step_detail::r(state.memory, address, 4);
        return _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<std::int32_t>(bits)));
    }

    bool above() const { return !flags.cf && !flags.zf; }

    bool matches(std::uint32_t comparison, std::uint32_t load_flags, std::uint32_t test,
                 std::uint32_t branch, std::uint32_t address) {
        flags.scalar_compare(xmm[0], read_scalar(comparison, address), true);
        at(load_flags);
        state.set(eax, flags.bits() | 2u, 1, 8);
        at(test);
        flags.logic(state.reg(eax, 1, 8) & 0x44u, 1);
        at(branch);
        return !flags.pf;
    }

    bool select_range() {
        at(0xe8900u);
        xmm[2] = _mm_setzero_ps();
        flags.scalar_compare(xmm[2], read_scalar(0xe8903u, state.gp[ecx] + 8u), false);
        at(0xe8907u);
        xmm[1] = xmm[2];
        at(0xe890au);
        if (!above())
            xmm[1] = read_scalar(0xe890cu, state.gp[ecx] + 8u);

        xmm[0] = read_scalar(0xe8911u, 0x46a11cu);
        at(0xe8919u);
        state.set(eax, flags.logic(0, 1), 1, 0);
        at(0xe891bu);
        flags.logic(state.reg(edx, 1, 0), 1);
        at(0xe891du);
        if (flags.zf)
            xmm[0] = read_scalar(0xe891fu, 0x46a1f8u);
        at(0xe8927u);
        flags.scalar_compare(xmm[0], xmm[1], false);
        at(0xe892au);
        return above();
    }

    bool horizontal() {
        xmm[1] = ordered_mul_ss(xmm[1], read_scalar(0xe892cu, 0x46a1f4u));
        xmm[0] = read_scalar(0xe8934u, 0x46a0d0u);
        at(0xe893cu);
        xmm[0] = ordered_difference_ss(xmm[0], xmm[1]);
        xmm[0] = ordered_mul_ss(xmm[0], read_scalar(0xe8940u, 0x46a1f0u));
        xmm[1] = ordered_mul_ss(xmm[1], read_scalar(0xe8948u, 0x46a1ecu));
        at(0xe8950u);
        xmm[0] = ordered_add_ss(xmm[0], xmm[1]);
        at(0xe8954u);
        xmm[2] = ordered_difference_ss(xmm[2], xmm[0]);
        flags.scalar_compare(xmm[2], read_scalar(0xe8958u, state.gp[ecx]), false);
        at(0xe895bu);
        if (above()) {
            at(0xe895du);
            xmm[0] = xmm[2];
            at(0xe8960u);
        } else {
            xmm[1] = read_scalar(0xe8962u, state.gp[ecx]);
            at(0xe8966u);
            flags.scalar_compare(xmm[1], xmm[0], false);
            at(0xe8969u);
            if (!above()) {
                at(0xe896bu);
                xmm[0] = xmm[1];
            }
        }
        return matches(0xe896eu, 0xe8971u, 0xe8972u, 0xe8975u, state.gp[ecx]);
    }

    bool vertical() {
        xmm[0] = read_scalar(0xe8977u, 0x46a1e8u);
        flags.scalar_compare(xmm[0], read_scalar(0xe897fu, state.gp[ecx] + 4u), false);
        at(0xe8983u);
        if (!above()) {
            xmm[1] = read_scalar(0xe8985u, state.gp[ecx] + 4u);
            xmm[0] = read_scalar(0xe898au, 0x46a1e4u);
            at(0xe8992u);
            flags.scalar_compare(xmm[1], xmm[0], false);
            at(0xe8995u);
            if (!above()) {
                at(0xe8997u);
                xmm[0] = xmm[1];
            }
        }
        return matches(0xe899au, 0xe899eu, 0xe899fu, 0xe89a2u, state.gp[ecx] + 4u);
    }

public:
    explicit Predicate(WorldState &s) : state(s) {}

    void run() {
        if (select_range()) {
            if (horizontal() && vertical()) {
                at(0xe89a4u);
                state.set(eax, 1, 1, 0);
                at(0xe89a6u);
                (void)state.pop();
                return;
            }
            at(0xe89a7u);
            state.set(eax, flags.logic(0, 1), 1, 0);
        }
        at(0xe89a9u);
        (void)state.pop();
    }
};

inline bool run(WorldState &state) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_COMBAT_ACTION_PREDICATE_E8900");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15 || state.active_mmx ||
        (_mm_getcsr() & 0x1f80u) != 0x1f80u)
        return false;
    Predicate(state).run();
    return true;
}
} // namespace halo2::native_combat_action_predicate
