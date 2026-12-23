#pragma once

#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_tu15_contact {
using namespace physics_world_runtime_detail;
using Word = std::uint32_t;

// Only use this for an instruction range whose entire relocation is uniform.
// World may request selected-image observations. Vehicle uses the map-pack
// sites. Return addresses in memory are always for the selected TU1.5 image.
// Child dispatch keys remain canonical even for selected observation PCs.
template<class State, Word Delta> struct Frame {
    State &s;
    auto pc(Word site) const {
        if constexpr (requires { s.selected_observation_pcs; })
            if (s.selected_observation_pcs) return site;
        return site - Delta;
    }
    decltype(WorldState::gp) &gp = s.gp;
    decltype(WorldState::flags) &flags = s.flags;
    void at(Word site) { s.instruction_literal(pc(site)); }
    Word read(Word site, Word address, unsigned width = 4) {
        at(site);
        return r(s.memory, address, width);
    }
    void store(Word site, Word address, unsigned width, Word value) {
        at(site);
        w(s.memory, s.observe, pc(site), address, width, value);
    }
    void push(Word site, Word value) {
        at(site);
        s.push(pc(site), value);
    }
    void pop(Word site, unsigned reg) {
        at(site);
        gp[reg] = s.pop();
    }
    void finish(Word site, unsigned arguments) {
        at(site);
        s.pop();
        gp[4] += arguments;
    }
    template<class Dispatch> void call(Word site, Word next, Word target, Dispatch &dispatch) {
        push(site, next);
        dispatch(s, target, site - Delta, false);
    }
    template<class Dispatch> void indirect(Word site, Word next, Word address, Dispatch &dispatch) {
        const Word target = read(site, address);
        s.push(pc(site), next);
        dispatch(s, target, site - Delta, false);
    }
};
} // namespace halo2::native_tu15_contact
