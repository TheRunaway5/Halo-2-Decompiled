#pragma once

#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_projectile_direct_damage_gate {

enum class Mode { material, direct_damage, attached_session };

namespace detail {
using physics_world_runtime_detail::WorldState;
using namespace physics_step_detail;

class Frame {
    WorldState &state;
    decltype(WorldState::gp) &gp = state.gp;
    decltype(WorldState::flags) &flags = state.flags;

    void at(unsigned pc) { state.instruction_literal(pc); }
    std::uint32_t load(unsigned pc, std::uint32_t address, unsigned bytes = 4) {
        at(pc);
        return r(state.memory, address, bytes);
    }
    void save(unsigned pc, std::uint32_t address, std::uint32_t value, unsigned bytes = 4) {
        at(pc);
        w(state.memory, state.observe, pc, address, bytes, value);
    }

    void test_bit(unsigned shift, unsigned shr_pc, unsigned test_pc) {
        at(shr_pc); gp[2] = flags.right(gp[2], shift, 4, false);
        at(test_pc); flags.logic(gp[2] & 1u, 1);
    }

public:
    explicit Frame(WorldState &state) : state(state) {}

    // Some network sessions retain an attached object's datum and node on
    // a qualifying projectile contact before proceeding to the damage gate.
    bool skip_to_material() {
        gp[0] = load(0xffc29u, 0x4f3218u);
        gp[0] = std::uint32_t(std::bit_cast<std::int8_t>(std::uint8_t(load(0xffc2eu, gp[0] + 0xcu, 1))));
        at(0xffc32u); flags.minus(gp[0], 4u, 4);
        at(0xffc35u);
        if (flags.sf != flags.of) return false;
        at(0xffc37u); flags.minus(gp[0], 5u, 4);
        at(0xffc3au);
        if (!flags.zf && flags.sf == flags.of) return false;
        flags.minus(load(0xffc3cu, gp[4] + 0x23cu), 1u, 4);
        at(0xffc44u);
        if (!flags.zf) return false;
        flags.minus(load(0xffc46u, gp[5]), 4u, 4);
        at(0xffc4au);
        if (!flags.zf) return true;
        test_bit(5u, 0xffc50u, 0xffc53u);
        at(0xffc56u);
        if (flags.zf) return false;
        gp[2] = load(0xffc58u, gp[3] + 0x12cu);
        test_bit(13u, 0xffc5eu, 0xffc61u);
        at(0xffc64u);
        if (!flags.zf) return false;
        gp[2] = load(0xffc66u, gp[5] + 0x40u);
        at(0xffc69u); flags.minus(gp[2], 0xffffffffu, 4);
        at(0xffc6cu);
        if (flags.zf) return false;
        at(0xffc6eu); gp[0] = gp[2];
        at(0xffc70u); gp[0] = flags.logic(gp[0] & 0xffffu, 4);
        at(0xffc75u); gp[0] *= 3u;
        gp[1] = load(0xffc78u, gp[1] + gp[0] * 4u + 8u);
        flags.minus(load(0xffc7cu, gp[1] + 0xd4u), 0xffffffffu, 4);
        at(0xffc83u);
        if (flags.zf) return false;
        save(0xffc85u, gp[3] + 0x150u, gp[2]);
        state.set(2, load(0xffc8bu, gp[5] + 0x46u, 2), 2, 0);
        save(0xffc8fu, gp[3] + 0x154u, state.reg(2, 2, 0), 2);
        at(0xffc96u);
        const auto address = gp[3] + 0x12cu;
        const auto value = flags.logic(r(state.memory, address, 4) | 0x2000u, 4);
        w(state.memory, state.observe, 0xffc96u, address, 4, value);
        return false;
    }

    Mode damage_mode() {
        flags.minus(load(0xffca0u, gp[5]), 4u, 4);
        at(0xffca4u);
        if (!flags.zf) return Mode::material;
        gp[0] = load(0xffcaau, gp[7] + 0x14cu);
        at(0xffcb0u); flags.minus(gp[0], 0xffffffffu, 4);
        at(0xffcb3u);
        if (flags.zf) return Mode::material;
        gp[1] = load(0xffcb9u, 0x4f3218u);
        flags.minus(load(0xffcbfu, gp[1] + 0xcu, 1), 4u, 1);
        at(0xffcc3u);
        return flags.zf ? Mode::attached_session : Mode::direct_damage;
    }
};
} // namespace detail

inline bool skip_to_material(physics_world_runtime_detail::WorldState &state) {
    return detail::Frame(state).skip_to_material();
}
inline Mode damage_mode(physics_world_runtime_detail::WorldState &state) {
    return detail::Frame(state).damage_mode();
}

} // namespace halo2::native_projectile_direct_damage_gate
