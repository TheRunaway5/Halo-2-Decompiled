#pragma once

#include "gameplay/weapons/native_tu15_projectile_collision_vector.hpp"
#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include <cstdlib>

namespace halo2::native_projectile_deflection_projection {
using physics_world_runtime_detail::WorldState;
using native_tu15_leaves::ordered_difference_ss;
using native_tu15_leaves::ordered_mul_ss;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::esp;

constexpr std::uint32_t fallback_vector = 0xfeba6u;
constexpr std::uint32_t normalized_projection = 0xfeb85u;
struct Resume { std::uint32_t pc; };

class Projection {
    WorldState &state;
    decltype(WorldState::xmm) &x = state.xmm;
    const WorldState::InstructionCursor *cursor = state.live_instruction_cursor();
    std::uint32_t *position = cursor ? cursor->position : nullptr;
    bool provider_returned = false;

    std::uint32_t local(unsigned offset) const { return state.gp[esp] + offset; }

    void at(std::uint32_t pc) {
        if (provider_returned && !quiet())
            throw Resume{pc};
        provider_returned = false;
        if (position)
            *position = pc;
    }

    __m128 scalar(std::uint32_t pc, std::uint32_t address) {
        at(pc);
        const auto value = physics_step_detail::r(state.memory, address, 4);
        provider_returned = true;
        return _mm_set_ss(physics_step_detail::f(value));
    }

    void publish(std::uint32_t pc, unsigned offset, __m128 value) {
        at(pc);
        physics_step_detail::w(state.memory, state.observe, pc, local(offset), 4,
            physics_step_detail::u(_mm_cvtss_f32(value)));
        provider_returned = true;
    }

    void copy(std::uint32_t pc, unsigned target, unsigned source) {
        at(pc);
        x[target] = x[source];
    }

    void multiply(std::uint32_t pc, unsigned target, unsigned source) {
        at(pc);
        x[target] = ordered_mul_ss(x[target], x[source]);
    }

    void difference(std::uint32_t pc, unsigned target, unsigned source) {
        at(pc);
        x[target] = ordered_difference_ss(x[target], x[source]);
    }

public:
    explicit Projection(WorldState &s) : state(s) {}

    bool quiet() const {
        return (_mm_getcsr() & 0x1f80u) == 0x1f80u &&
            native_projectile_collision_vector::Frame::quiet(state, cursor, position);
    }

    template<class Invoke>
    std::uint32_t execute(Invoke &invoke) {
        state.flags.scalar_compare(x[0], scalar(0xfeadfu, 0x46a0e8u), false);
        at(0xfeae6u);
        if (state.flags.cf || state.flags.zf)
            return fallback_vector;
        x[6] = scalar(0xfeaecu, local(0x38u));
        x[2] = scalar(0xfeaf2u, local(0x2cu));
        x[5] = scalar(0xfeaf8u, local(0x34u));
        x[3] = scalar(0xfeafeu, local(0x28u));
        x[4] = scalar(0xfeb04u, local(0x30u));
        x[7] = scalar(0xfeb0au, local(0x24u));

        copy(0xfeb10u, 0, 2);
        multiply(0xfeb13u, 0, 5);
        copy(0xfeb17u, 1, 6);
        multiply(0xfeb1au, 1, 3);
        difference(0xfeb1eu, 1, 0);
        copy(0xfeb22u, 0, 6);
        multiply(0xfeb25u, 0, 7);
        multiply(0xfeb29u, 2, 4);
        difference(0xfeb2du, 2, 0);
        multiply(0xfeb31u, 3, 4);
        copy(0xfeb35u, 0, 5);
        multiply(0xfeb38u, 0, 7);
        difference(0xfeb3cu, 0, 3);

        copy(0xfeb40u, 7, 2);
        copy(0xfeb43u, 3, 0);
        multiply(0xfeb46u, 7, 6);
        multiply(0xfeb4au, 3, 5);
        multiply(0xfeb4eu, 6, 1);
        multiply(0xfeb52u, 0, 4);
        multiply(0xfeb56u, 2, 4);
        multiply(0xfeb5au, 5, 1);
        difference(0xfeb5eu, 3, 7);
        difference(0xfeb62u, 6, 0);
        difference(0xfeb66u, 2, 5);

        at(0xfeb6au);
        state.gp[eax] = local(0x24u);
        publish(0xfeb6eu, 0x24u, x[3]);
        publish(0xfeb74u, 0x28u, x[6]);
        publish(0xfeb7au, 0x2cu, x[2]);
        at(0xfeb80u);
        native_two_bone_solve::push_word(state, 0xfeb80u, normalized_projection);
        invoke();
        return normalized_projection;
    }
};

template<class Invoke>
std::uint32_t run(WorldState &state, Invoke invoke) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_PROJECTILE_DEFLECTION_PROJECTION");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15 || state.active_mmx)
        return 0;
    Projection projection(state);
    if (!projection.quiet())
        return 0;
    try {
        return projection.execute(invoke);
    } catch (Resume next) {
        return next.pc;
    }
}
} // namespace halo2::native_projectile_deflection_projection
