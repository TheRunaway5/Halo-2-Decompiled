#pragma once

#include "gameplay/weapons/native_tu15_projectile_normalize_vector.hpp"
#include "physics/runtime/native_tu15_two_bone_solve.hpp"

namespace halo2::native_projectile_contact_damage {
namespace detail {
using physics_world_runtime_detail::WorldState;
using namespace physics_step_detail;

class Frame {
    WorldState &state;
    decltype(WorldState::gp) &gp = state.gp;
    decltype(WorldState::flags) &flags = state.flags;

    std::uint32_t slot(unsigned offset) const { return gp[4] + offset; }
    void at(std::uint32_t pc) { state.instruction_literal(pc); }
    std::uint32_t load(std::uint32_t pc, std::uint32_t address, unsigned width = 4) {
        at(pc);
        return r(state.memory, address, width);
    }
    void store(std::uint32_t pc, unsigned offset, std::uint32_t value, unsigned width = 4) {
        at(pc);
        w(state.memory, state.observe, pc, slot(offset), width, value);
    }
    void push(std::uint32_t pc, std::uint32_t value) {
        at(pc);
        native_two_bone_solve::push_word(state, pc, value);
    }

public:
    explicit Frame(WorldState &state) : state(state) {}

    void prepare_damage_record() {
        push(0xffd65u, gp[0]);
        at(0xffd66u); gp[2] = slot(0x64u);
        store(0xffd6au, 0xe0u, 0xffffu, 2);
    }

    void set_damage_record_fields() {
        gp[0] = load(0xffd79u, slot(0x64u));
        state.set(1, load(0xffd7du, gp[7] + 0x128u, 1), 1, 0);
        state.set(2, load(0xffd83u, gp[3] + 0x1a8u, 2), 2, 0);
        state.xmm[0] = _mm_set_ss(f(load(0xffd8au, slot(0x28u))));
        at(0xffd90u); gp[0] = flags.logic(gp[0] | 8u, 4);
        at(0xffd93u); state.set(1, flags.logic(state.reg(1, 1, 0) & 0x3fu, 1), 1, 0);
        store(0xffd96u, 0x64u, gp[0]);
        gp[0] = load(0xffd9au, slot(0x22cu));
        store(0xffda1u, 0xe4u, state.reg(1, 1, 0), 1);
        at(0xffda8u); gp[1] = slot(0x68u);
        store(0xffdacu, 0xb4u, u(_mm_cvtss_f32(state.xmm[0])));
        store(0xffdb5u, 0xdeu, state.reg(2, 2, 0), 2);
    }

    // The original records carry the contact point twice. The incident
    // movement vector is staged separately for the next normalization call.
    void stage_contact() {
        at(0xffdc2u); gp[0] = gp[5] + 8u;
        at(0xffdc5u); gp[1] = gp[0];
        gp[2] = load(0xffdc7u, gp[1]);
        store(0xffdc9u, 0x90u, gp[2]);
        gp[2] = load(0xffdd0u, gp[1] + 4u);
        gp[1] = load(0xffdd3u, gp[1] + 8u);
        store(0xffdd6u, 0x94u, gp[2]);
        gp[2] = load(0xffdddu, gp[0]);
        store(0xffddfu, 0x98u, gp[1]);
        gp[1] = load(0xffde6u, gp[0] + 4u);
        store(0xffde9u, 0x84u, gp[2]);
        gp[2] = load(0xffdf0u, gp[0] + 8u);
        store(0xffdf3u, 0x88u, gp[1]);
        at(0xffdfau); gp[0] = gp[6];
        gp[1] = load(0xffdfcu, gp[0]);
        store(0xffdfeu, 0x8cu, gp[2]);
        gp[2] = load(0xffe05u, gp[0] + 4u);
        gp[0] = load(0xffe08u, gp[0] + 8u);
        store(0xffe0bu, 0xa4u, gp[0]);
        at(0xffe12u); gp[0] = slot(0x9cu);
        store(0xffe19u, 0x9cu, gp[1]);
        store(0xffe20u, 0xa0u, gp[2]);
    }

    void normalize_damage_direction() {
        push(0xffe27u, 0xffe2cu);
        native_tu15_projectile_normalize_vector::normalize(state);
    }

    void prepare_direct_damage_arguments() {
        at(0xffe2cu); gp[2] = flags.logic(0u, 4);
        state.set(2, load(0xffe2eu, gp[5] + 0x5au, 2), 2, 0);
        at(0xffe32u); gp[0] = flags.logic(0u, 4);
        state.set(0, load(0xffe34u, gp[5] + 0x44u, 2), 2, 0);
        at(0xffe38u); gp[1] = gp[5] + 0x28u;
        push(0xffe3bu, gp[1]);
        at(0xffe3cu); gp[1] = flags.logic(0u, 4);
        state.set(1, load(0xffe3eu, gp[5] + 0x46u, 2), 2, 0);
        push(0xffe42u, gp[2]);
        gp[2] = load(0xffe43u, gp[5] + 0x40u);
        push(0xffe46u, gp[0]);
        at(0xffe47u); gp[0] = slot(0x6cu);
        push(0xffe4bu, gp[1]);
        push(0xffe4cu, gp[2]);
        push(0xffe4du, gp[0]);
    }

    void prepare_material_validation() {
        gp[1] = load(0xffe53u, slot(0xdcu));
        push(0xffe5au, gp[1]);
    }

    void apply_validated_material() {
        at(0xffe60u); flags.logic(gp[0], 4);
        at(0xffe62u);
        if (flags.zf) return;
        state.set(2, load(0xffe64u, slot(0xdcu), 2), 2, 0);
        store(0xffe6cu, 0x44u, state.reg(2, 2, 0), 2);
    }
};
} // namespace detail

inline void prepare_damage_record(physics_world_runtime_detail::WorldState &state) { detail::Frame(state).prepare_damage_record(); }
inline void set_damage_record_fields(physics_world_runtime_detail::WorldState &state) { detail::Frame(state).set_damage_record_fields(); }
inline void stage_contact(physics_world_runtime_detail::WorldState &state) { detail::Frame(state).stage_contact(); }
inline void normalize_damage_direction(physics_world_runtime_detail::WorldState &state) {
    detail::Frame(state).normalize_damage_direction();
}
inline void prepare_direct_damage_arguments(physics_world_runtime_detail::WorldState &state) {
    detail::Frame(state).prepare_direct_damage_arguments();
}
inline void prepare_material_validation(physics_world_runtime_detail::WorldState &state) { detail::Frame(state).prepare_material_validation(); }
inline void apply_validated_material(physics_world_runtime_detail::WorldState &state) { detail::Frame(state).apply_validated_material(); }

} // namespace halo2::native_projectile_contact_damage
