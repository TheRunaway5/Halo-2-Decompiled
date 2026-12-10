#pragma once

#include "physics/runtime/physics_step_internal.hpp"

namespace halo2::native_tu15_biped_attached_impulse {

template<class State>
class AttachedImpulse {
public:
    explicit AttachedImpulse(State &state) : state_(state) {}

    bool root_has_no_dependency() {
        auto &gp = state_.gp;
        const auto stack = gp[esp];
        mark(0x1cd833u);
        gp[ebx] = gp[eax];
        mark(0x1cd835u);
        gp[eax] = state_.flags.logic(gp[eax] & 0xffffu, 4);
        mark(0x1cd83au);
        gp[edx] = gp[eax] * 3u;
        mark(0x1cd83du);
        gp[eax] = read(stack + 0x144u);
        mark(0x1cd844u);
        state_.flags.logic(gp[eax], 4);
        mark(0x1cd846u);
        gp[edx] = read(gp[esi] + gp[edx] * 4u + 8u);
        mark(0x1cd84au);
        if (!state_.flags.zf) copy_vector(0x1cd84cu, stack + 0x18u);

        mark(0x1cd860u);
        gp[eax] = read(stack + 0x148u);
        mark(0x1cd867u);
        state_.flags.logic(gp[eax], 4);
        mark(0x1cd869u);
        if (!state_.flags.zf) copy_vector(0x1cd86bu, stack + 0x24u);

        mark(0x1cd87fu);
        gp[eax] = read(gp[edx] + 0xb4u);
        mark(0x1cd885u);
        state_.flags.minus(gp[eax], 0xffffffffu, 4);
        mark(0x1cd888u);
        return state_.flags.zf;
    }

private:
    enum Register { eax, ecx, edx, ebx, esp, esi = 6 };
    State &state_;

    std::uint32_t mark(std::uint32_t update) {
        const auto pc = state_.image == SourcePhysicsContactImage::TitleUpdate15 ? update : update - 0x5270u;
        if (state_.services.instruction) state_.services.instruction(pc);
        return pc;
    }
    std::uint32_t read(std::uint32_t address) { return physics_step_detail::r(state_.memory, address, 4); }
    void write(std::uint32_t pc, std::uint32_t address, std::uint32_t value) {
        physics_step_detail::w(state_.memory, state_.observe, mark(pc), address, 4, value);
    }

    void copy_vector(std::uint32_t first, std::uint32_t destination) {
        auto &gp = state_.gp;
        const auto source = gp[eax];
        mark(first);
        gp[ecx] = read(source);
        write(first + 2u, destination, gp[ecx]);
        mark(first + 6u);
        gp[ecx] = read(source + 4u);
        mark(first + 9u);
        gp[eax] = read(source + 8u);
        write(first + 12u, destination + 4u, gp[ecx]);
        write(first + 16u, destination + 8u, gp[eax]);
    }
};

} // namespace halo2::native_tu15_biped_attached_impulse
