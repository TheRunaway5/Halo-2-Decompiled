#pragma once

#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_projectile_effect_packet {

namespace detail {
using physics_world_runtime_detail::WorldState;
using namespace physics_step_detail;

class Packet {
    struct ClampSites {
        unsigned load, compare_lower, check_lower, write_lower, join;
        unsigned compare_upper, check_upper, write_upper;
    };

    WorldState &state;
    decltype(WorldState::gp) &gp = state.gp;
    decltype(WorldState::xmm) &x = state.xmm;
    decltype(WorldState::flags) &flags = state.flags;

    void at(unsigned pc) { state.instruction_literal(pc); }
    std::uint32_t local(unsigned offset) const { return gp[4] + offset; }
    std::uint32_t load(unsigned pc, std::uint32_t address, unsigned bytes = 4) {
        at(pc);
        return r(state.memory, address, bytes);
    }
    void save(unsigned pc, unsigned offset, std::uint32_t value, unsigned bytes = 4) {
        at(pc);
        w(state.memory, state.observe, pc, local(offset), bytes, value);
    }
    __m128 scalar(unsigned pc, unsigned offset) {
        return _mm_set_ss(f(load(pc, local(offset))));
    }

    void clamp(unsigned offset, const ClampSites &sites) {
        x[0] = scalar(sites.load, offset);
        at(sites.compare_lower); flags.scalar_compare(x[3], x[0], false);
        at(sites.check_lower);
        if (!flags.cf && !flags.zf) {
            save(sites.write_lower, offset, u(_mm_cvtss_f32(x[3])));
            at(sites.join);
            return;
        }
        at(sites.compare_upper); flags.scalar_compare(x[0], x[4], false);
        at(sites.check_upper);
        if (!flags.cf && !flags.zf) save(sites.write_upper, offset, u(_mm_cvtss_f32(x[4])));
    }

    void clear_packet() {
        constexpr auto pc = 0x100850u;
        at(pc);
        const auto direction = state.other_flags & 0x400u ? -4u : 4u;
        while (gp[1]) {
            w(state.memory, state.observe, pc, gp[7], 4, gp[0]);
            gp[7] += direction;
            --gp[1];
            at(pc);
        }
    }

public:
    explicit Packet(WorldState &state) : state(state) {}

    void clamp_scales() {
        clamp(0x1cu, {0x100803u, 0x100809u, 0x10080cu, 0x10080eu, 0x100814u,
                      0x100816u, 0x100819u, 0x10081bu});
        clamp(0x34u, {0x100821u, 0x100827u, 0x10082au, 0x10082cu, 0x100832u,
                      0x100834u, 0x100837u, 0x100839u});
    }

    bool needs_session_checks() {
        x[0] = scalar(0x10083fu, 0x1cu);
        at(0x100845u); gp[0] = flags.logic(0u, 4);
        at(0x100847u); gp[1] = 0x18u;
        at(0x10084cu); gp[7] = local(0x60u);
        clear_packet();
        at(0x100852u); gp[0] = flags.logic(0xffffffffu, 4);
        at(0x100855u); gp[1] = flags.logic(0u, 4);
        save(0x100857u, 0x64u, gp[0]);
        save(0x10085bu, 0x78u, gp[0], 2);
        save(0x100860u, 0x68u, gp[0]);
        save(0x100864u, 0x70u, gp[0]);
        save(0x100868u, 0x6cu, gp[0]);
        save(0x10086cu, 0x74u, gp[0], 2);
        at(0x100871u); gp[0] = 0xff808080u;
        save(0x100876u, 0xb4u, gp[0]);
        save(0x10087du, 0xb8u, gp[0]);
        at(0x100884u); gp[0] = local(0x180u);
        save(0x10088bu, 0x94u, gp[1]);
        save(0x100892u, 0x98u, gp[1]);
        save(0x100899u, 0x9cu, gp[1], 2);
        save(0x1008a1u, 0x90u, gp[1]);
        gp[1] = load(0x1008a8u, 0x4f3218u);
        save(0x1008aeu, 0x7cu, gp[0]);
        flags.minus(load(0x1008b2u, gp[1] + 0xcu, 1), 4u, 1);
        save(0x1008b6u, 0xa0u, u(_mm_cvtss_f32(x[0])));
        x[0] = scalar(0x1008bfu, 0x34u);
        save(0x1008c5u, 0xa4u, u(_mm_cvtss_f32(x[0])));
        save(0x1008ceu, 0x80u, 6u);
        save(0x1008d9u, 0xbcu, gp[5]);
        at(0x1008e0u);
        return flags.zf;
    }
};
} // namespace detail

inline void clamp_scales(physics_world_runtime_detail::WorldState &state) {
    detail::Packet(state).clamp_scales();
}
inline bool needs_session_checks(physics_world_runtime_detail::WorldState &state) {
    return detail::Packet(state).needs_session_checks();
}

} // namespace halo2::native_projectile_effect_packet
