#pragma once

#include "halo2/native_tu15_activation_services.hpp"
#include "physics/runtime/physics_contact_runtime_internal.hpp"

namespace halo2::native_tu15_biped_impulse_body {

// Only these six motion slots have the immediate MOV/RET getter in
// TU1.5. Other activation services still go through the live dispatch.
inline std::optional<std::uint32_t> exact_motion_getter(std::uint32_t method) {
    switch (method) {
    case 0x31d520u: case 0x31e2f0u: case 0x2e8cf0u:
    case 0x31dd70u: case 0x31edf0u: case 0x31ede0u:
        return native_tu15_activation_type(method);
    default:
        return std::nullopt;
    }
}

template<class State, class Dispatch>
void motion_kind(State &state, std::uint32_t method, Dispatch &&dispatch) {
    if (const auto kind = exact_motion_getter(method)) {
        state.instruction_literal(method);
        state.gp[0] = *kind;
        state.instruction_literal(method + 5u);
        state.pop();
    } else {
        dispatch(state, method, 0x1cd9e5u);
    }
}

template<class State, class Dispatch>
class BodyImpulse {
public:
    BodyImpulse(State &state, Dispatch dispatch) : state_(state), dispatch_(dispatch) {}

    bool admit_row() {
        auto &gp = state_.gp;
        gp[edi] = read(0x1cd9c2u, gp[esp] + 0x34u + gp[ebx] * 4u);
        gp[edx] = read(0x1cd9c6u, gp[esi] + 0x70u);
        at(0x1cd9c9u);
        gp[ebp] = gp[edi] * 3u;
        at(0x1cd9ccu);
        gp[ebp] = state_.flags.shift(gp[ebp], 5, 4);
        gp[eax] = read(0x1cd9cfu, gp[edx] + gp[ebp] + 0x40u);
        state_.set(ecx, read(0x1cd9d3u, gp[eax] + 0x40u, 1), 1);
        if (byte_test(0x1cd9d6u, 0x1cd9d8u, state_.reg(ecx, 1))) return false;

        gp[eax] = read(0x1cd9deu, gp[eax] + 0x3cu);
        gp[edx] = read(0x1cd9e1u, gp[eax]);
        at(0x1cd9e3u);
        gp[ecx] = gp[eax];
        const auto method = read(0x1cd9e5u, gp[edx] + 0x18u);
        state_.push(0x1cd9e5u, 0x1cd9e8u);
        motion_kind(state_, method, dispatch_);
        at(0x1cd9e8u);
        state_.flags.minus(gp[eax], 6u, 4);
        at(0x1cd9ebu);
        return !state_.flags.zf;
    }

    template<class Point, class Secondary>
    void apply_vectors(Point point, Secondary secondary) {
        apply_first_vector(point);

        auto &gp = state_.gp;
        gp[eax] = read(0x1cda38u, gp[esp] + 0x148u);
        if (!dword_test(0x1cda3fu, 0x1cda41u, gp[eax])) return;
        if (separate_vectors(0x1cda43u, edx, 0x1cda46u, 0x1cda48u, 0x1cda4bu)) return;

        at(0x1cda4du);
        gp[eax] = gp[esp] + 0x24u;
        at(0x1cda51u);
        gp[ecx] = gp[edi];
        at(0x1cda53u);
        gp[edx] = gp[esi];
        push(0x1cda55u, 0x1cda5au);
        secondary(state_);
    }

private:
    enum Register { eax, ecx, edx, ebx, esp, ebp, esi, edi };
    State &state_;
    Dispatch dispatch_;

    void at(std::uint32_t site) { state_.instruction_literal(site); }

    std::uint32_t read(std::uint32_t site, std::uint32_t address, unsigned bytes = 4) {
        at(site);
        return physics_step_detail::r(state_.memory, address, bytes);
    }

    void push(std::uint32_t site, std::uint32_t address) {
        at(site);
        state_.push(site, address);
    }

    bool nonzero(std::uint32_t test, std::uint32_t branch, std::uint32_t value, unsigned width) {
        at(test);
        state_.flags.logic(value, width);
        at(branch);
        return !state_.flags.zf;
    }

    bool byte_test(std::uint32_t test, std::uint32_t branch, std::uint32_t value) {
        return nonzero(test, branch, value, 1);
    }

    bool dword_test(std::uint32_t test, std::uint32_t branch, std::uint32_t value) {
        return nonzero(test, branch, value, 4);
    }

    bool separate_vectors(std::uint32_t load, Register reg, std::uint32_t shift,
                          std::uint32_t test, std::uint32_t branch) {
        auto &gp = state_.gp;
        gp[reg] = read(load, gp[esi] + 4u);
        at(shift);
        gp[reg] = state_.flags.right(gp[reg], 1u, 4, false);
        return byte_test(test, branch, gp[reg] & 1u);
    }

    template<class Point>
    void apply_first_vector(Point point) {
        auto &gp = state_.gp;
        gp[eax] = read(0x1cd9f1u, gp[esp] + 0x140u);
        if (dword_test(0x1cd9f8u, 0x1cd9fau, gp[eax])) {
            gp[ecx] = read(0x1cd9fcu, gp[esp] + 0x144u);
            if (!dword_test(0x1cda03u, 0x1cda05u, gp[ecx])) return;
            if (!separate_vectors(0x1cda07u, ecx, 0x1cda0au, 0x1cda0cu, 0x1cda0fu)) {
                at(0x1cda11u);
                gp[edx] = gp[esp] + 0x18u;
                at(0x1cda15u);
                gp[ecx] = gp[esi];
                push(0x1cda17u, 0x1cda1cu);
                point(state_);
                gp[ebx] = read(0x1cda1cu, gp[esp] + 0x30u);
                at(0x1cda20u);
                return;
            }
        }

        gp[eax] = read(0x1cda22u, gp[esp] + 0x144u);
        if (!dword_test(0x1cda29u, 0x1cda2bu, gp[eax])) return;
        at(0x1cda2du);
        gp[edx] = gp[esp] + 0x18u;
        at(0x1cda31u);
        gp[ecx] = gp[edi];
        push(0x1cda33u, 0x1cda38u);
        dispatch_(state_, 0x1d92c0u, 0x1cda33u);
    }
};

} // namespace halo2::native_tu15_biped_impulse_body
