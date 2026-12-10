#pragma once

#include "physics/runtime/physics_contact_runtime_internal.hpp"

namespace halo2::native_tu15_biped_marker_selection {

template<class State>
class MarkerSelection {
public:
    explicit MarkerSelection(State &state) : state_(state) {}

    void select() {
        auto &gp = state_.gp;
        at(0x186ad0u);
        gp[esp] = state_.flags.minus(gp[esp], 0x18u, 4);
        gp[edx] = read(0x186ad3u, gp[esp] + 0x1cu);
        assign_logic(0x186ad7u, eax, missing);
        compare(0x186adau, gp[edx], gp[eax]);
        write(0x186adcu, gp[esp], missing);
        write(0x186adfu, gp[esp] + 4u, missing);
        at(0x186ae3u);
        if (!state_.flags.zf) select_for_object();

        at(0x186bedu);
        gp[esp] = state_.flags.plus(gp[esp], 0x18u, 4);
        at(0x186bf0u);
        state_.pop();
        gp[esp] += 4u;
    }

private:
    enum Register { eax, ecx, edx, ebx, esp, ebp, esi, edi };
    static constexpr std::uint32_t missing = 0xffffffffu;
    State &state_;

    void at(std::uint32_t site) { state_.instruction_literal(site); }

    std::uint32_t read(std::uint32_t site, std::uint32_t address, unsigned width = 4) {
        at(site);
        return physics_step_detail::r(state_.memory, address, width);
    }

    void write(std::uint32_t site, std::uint32_t address, std::uint32_t value) {
        at(site);
        physics_step_detail::w(state_.memory, state_.observe, site, address, 4, value);
    }

    void assign_logic(std::uint32_t site, Register reg, std::uint32_t value) {
        at(site);
        state_.gp[reg] = state_.flags.logic(value, 4);
    }

    void compare(std::uint32_t site, std::uint32_t lhs, std::uint32_t rhs, unsigned width = 4) {
        at(site);
        state_.flags.minus(lhs, rhs, width);
    }

    void push(std::uint32_t site, Register reg) {
        at(site);
        state_.push(site, state_.gp[reg]);
    }

    void pop(std::uint32_t site, Register reg) {
        at(site);
        state_.gp[reg] = state_.pop();
    }

    bool less() const { return state_.flags.sf != state_.flags.of; }
    bool nonpositive() const { return state_.flags.zf || less(); }

    std::uint32_t tag_address(std::uint32_t mask, std::uint32_t shift, std::uint32_t load) {
        auto &gp = state_.gp;
        assign_logic(mask, esi, gp[esi] & 0xffffu);
        at(shift);
        gp[esi] = state_.flags.shift(gp[esi], 4u, 4);
        return read(load, gp[edx] + gp[esi] + 8u);
    }

    void select_for_object() {
        auto &gp = state_.gp;
        gp[edx] = read(0x186ae9u, 0x4ecbd0u);
        gp[edx] = read(0x186aefu, gp[edx] + 0x44u);
        assign_logic(0x186af2u, ecx, gp[ecx] & 0xffffu);
        at(0x186af8u);
        gp[ecx] *= 3u;
        gp[ecx] = read(0x186afbu, gp[edx] + gp[ecx] * 4u + 8u);
        gp[edx] = read(0x186affu, 0x4f0414u);
        push(0x186b05u, ebx);
        push(0x186b06u, esi);
        gp[esi] = read(0x186b07u, gp[ecx]);
        gp[ecx] = read(0x186b09u, gp[ecx] + 0xb4u);
        gp[esi] = tag_address(0x186b0fu, 0x186b15u, 0x186b18u);
        gp[esi] = read(0x186b1cu, gp[esi] + 0x38u);
        gp[esi] = tag_address(0x186b1fu, 0x186b25u, 0x186b28u);
        gp[esi] = read(0x186b2cu, gp[esi] + 0x24u);
        gp[edx] = tag_address(0x186b2fu, 0x186b35u, 0x186b38u);
        assign_logic(0x186b3cu, ecx, gp[ecx] & 0xffffu);
        write(0x186b42u, gp[esp] + 0x14u, gp[edx]);

        gp[edx] = read(0x186b46u, 0x52be5cu);
        gp[ebx] = read(0x186b4cu, gp[edx] + 0x44u);
        at(0x186b4fu);
        gp[ecx] *= 5u;
        at(0x186b52u);
        gp[ecx] = state_.flags.shift(gp[ecx], 5u, 4);
        gp[esi] = read(0x186b55u, gp[ecx] + gp[ebx] + 0x74u);
        at(0x186b59u);
        gp[ecx] = state_.flags.plus(gp[ecx], gp[ebx], 4);
        assign_logic(0x186b5bu, edx, 0);
        at(0x186b5du);
        state_.flags.logic(gp[esi], 4);
        write(0x186b5fu, gp[esp] + 0x1cu, gp[esi]);
        at(0x186b63u);
        if (!nonpositive()) scan_component();
        pop(0x186bebu, esi);
        pop(0x186becu, ebx);
    }

    void scan_component() {
        auto &gp = state_.gp;
        gp[ecx] = read(0x186b69u, gp[ecx] + 0x70u);
        at(0x186b6cu);
        gp[ecx] = state_.flags.plus(gp[ecx], 0x48u, 4);
        push(0x186b6fu, ebp);
        write(0x186b70u, gp[esp] + 0x14u, gp[ecx]);
        push(0x186b74u, edi);
        do {
            gp[ebx] = read(0x186b75u, gp[ecx] + 4u);
            assign_logic(0x186b78u, edi, 0);
            at(0x186b7au);
            state_.flags.logic(gp[ebx], 4);
            write(0x186b7cu, gp[esp] + 0x20u, gp[ebx]);
            at(0x186b80u);
            if (!nonpositive()) scan_slot_nodes();

            at(0x186bddu);
            gp[edx] = state_.flags.increment(gp[edx], 4, false);
            at(0x186bdeu);
            gp[ecx] = state_.flags.plus(gp[ecx], 0x60u, 4);
            compare(0x186be1u, gp[edx], gp[esi]);
            write(0x186be3u, gp[esp] + 0x18u, gp[ecx]);
            at(0x186be7u);
        } while (less());
        pop(0x186be9u, edi);
        pop(0x186beau, ebp);
    }

    void scan_slot_nodes() {
        auto &gp = state_.gp;
        gp[eax] = read(0x186b82u, gp[esp] + 0x1cu);
        gp[ebx] = read(0x186b86u, gp[eax] + 0x3cu);
        gp[ebp] = read(0x186b89u, gp[ecx]);
        at(0x186b8bu);
        do {
            const auto index = std::bit_cast<std::int8_t>(std::uint8_t(read(0x186b90u, gp[ebp] + gp[edi], 1)));
            gp[ecx] = std::uint32_t(index);
            at(0x186b94u);
            gp[ecx] *= 9u;
            at(0x186b97u);
            gp[ecx] = state_.flags.shift(gp[ecx], 4u, 4);
            at(0x186b9au);
            gp[ecx] = state_.flags.plus(gp[ecx], gp[ebx], 4);
            state_.set(ecx, read(0x186b9cu, gp[ecx], 2), 2);
            compare(0x186b9fu, state_.reg(ecx, 2), missing, 2);
            at(0x186ba3u);
            if (!state_.flags.zf && improves_selection()) {
                at(0x186bbdu);
                gp[ecx] = signed_node();
                write(0x186bc0u, gp[esp] + 0x10u, gp[ecx]);
                write(0x186bc4u, gp[esp] + 0x14u, gp[edx]);
            }

            gp[eax] = read(0x186bc8u, gp[esp] + 0x20u);
            at(0x186bccu);
            gp[edi] = state_.flags.increment(gp[edi], 4, false);
            compare(0x186bcdu, gp[edi], gp[eax]);
            at(0x186bcfu);
        } while (less());
        gp[ecx] = read(0x186bd1u, gp[esp] + 0x18u);
        gp[esi] = read(0x186bd5u, gp[esp] + 0x24u);
        gp[eax] = read(0x186bd9u, gp[esp] + 0x14u);
    }

    std::uint32_t signed_node() const {
        return std::uint32_t(std::bit_cast<std::int16_t>(std::uint16_t(state_.gp[ecx])));
    }

    bool improves_selection() {
        auto &gp = state_.gp;
        const auto best = read(0x186ba5u, gp[esp] + 0x10u);
        state_.flags.minus(best, missing, 4);
        at(0x186baau);
        // The source accepts the first valid node regardless of the requested
        // rank. Only later replacements are bounded by the supplied rank.
        if (state_.flags.zf) return true;
        gp[eax] = read(0x186bacu, gp[esp] + 0x2cu);
        at(0x186bb0u);
        gp[esi] = signed_node();
        compare(0x186bb3u, gp[esi], gp[eax]);
        at(0x186bb5u);
        if (!nonpositive()) return false;
        const auto previous = read(0x186bb7u, gp[esp] + 0x10u);
        state_.flags.minus(gp[esi], previous, 4);
        at(0x186bbbu);
        return !nonpositive();
    }
};

} // namespace halo2::native_tu15_biped_marker_selection
