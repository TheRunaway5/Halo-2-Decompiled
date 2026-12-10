#pragma once

#include "physics/runtime/physics_step_internal.hpp"
#include <utility>

namespace halo2::native_tu15_damage_attribution {

// D7CD0/D8C20 fills the request's attribution from its attacker datum and
// the selected image's object headers and default attribution record.
template<class State, class ObservePc>
class DamageAttribution {
public:
    DamageAttribution(State &state, ObservePc observe_pc)
        : state_(state), observe_pc_(std::move(observe_pc)) {}

    void resolve() {
        for (;;) {
            push_attacker();
            if (flags().zf) return copy_default();
            if (!resolve_unit()) return copy_object_attribution();
            if (redirect_attacker()) continue;
            if (has_unit_attribution()) return copy_unit_attribution();
            return copy_object_attribution();
        }
    }

private:
    enum Register { eax, ecx, edx, ebx, esp, ebp, esi, edi };
    static constexpr std::uint32_t none = 0xffffffffu;
    static constexpr std::uint32_t observation_delta = 0xf50u;
    State &state_;
    ObservePc observe_pc_;

    auto &gp() { return state_.gp; }
    auto &flags() { return state_.flags; }
    std::uint32_t mark(std::uint32_t pc) {
        const auto observed = observe_pc_(pc - observation_delta, pc);
        if (state_.services.instruction) state_.services.instruction(observed);
        return observed;
    }
    std::uint32_t select(std::uint32_t original, std::uint32_t update) const {
        return state_.image == SourcePhysicsContactImage::TitleUpdate15 ? update : original;
    }
    std::uint32_t read(std::uint32_t address, unsigned size = 4) {
        return physics_step_detail::r(state_.memory, address, size);
    }
    std::uint32_t stack(std::uint32_t offset) { return read(gp()[esp] + offset); }
    void write(std::uint32_t address, std::uint32_t pc, std::uint32_t value, unsigned size = 4) {
        const auto observed = mark(pc);
        physics_step_detail::w(state_.memory, state_.observe, observed, address, size, value);
    }
    void restore_source(std::uint32_t pc) {
        mark(pc);
        gp()[esi] = state_.pop();
    }
    void finish(std::uint32_t restore, std::uint32_t ret) {
        restore_source(restore);
        mark(ret);
        state_.pop();
        gp()[esp] += 8u;
    }

    void push_attacker() {
        const auto site = mark(0xd8c20u);
        state_.push(site, gp()[esi]);
        mark(0xd8c21u);
        gp()[esi] = stack(8);
        mark(0xd8c25u);
        flags().minus(gp()[esi], none, 4);
        mark(0xd8c28u);
    }

    bool resolve_unit() {
        mark(0xd8c2eu);
        gp()[ecx] = read(select(0x4e78d0u, 0x4ecbd0u));
        mark(0xd8c34u);
        gp()[edx] = read(gp()[ecx] + 0x44u);
        mark(0xd8c37u);
        gp()[eax] = gp()[esi];
        mark(0xd8c39u);
        gp()[eax] = flags().logic(gp()[eax] & 0xffffu, 4);
        mark(0xd8c3eu);
        gp()[eax] *= 3u;
        mark(0xd8c41u);
        gp()[eax] = read(gp()[edx] + gp()[eax] * 4u + 8u);
        mark(0xd8c45u);
        state_.set(ecx, read(gp()[eax] + 0xaau, 1), 1, 0);
        mark(0xd8c4bu);
        gp()[edx] = 1;
        mark(0xd8c50u);
        gp()[edx] = flags().shift(gp()[edx], gp()[ecx] & 0xffu, 4);
        mark(0xd8c52u);
        flags().logic(gp()[edx] & 3u, 1);
        mark(0xd8c55u);
        return !flags().zf;
    }

    bool redirect_attacker() {
        mark(0xd8c57u);
        gp()[ecx] = read(gp()[eax] + 0x248u);
        mark(0xd8c5du);
        flags().minus(gp()[ecx], none, 4);
        mark(0xd8c60u);
        if (flags().zf) return false;

        restore_source(0xd8c62u);
        write(gp()[esp] + 4u, 0xd8c63u, gp()[ecx]);
        mark(0xd8c67u);
        return true;
    }

    bool has_unit_attribution() {
        mark(0xd8c6cu);
        flags().minus(read(gp()[eax] + 0x12cu), none, 4);
        mark(0xd8c73u);
        if (!flags().zf) return true;
        mark(0xd8c75u);
        flags().minus(read(gp()[eax] + 0x13cu), none, 4);
        mark(0xd8c7cu);
        return !flags().zf;
    }

    void copy_unit_attribution() {
        mark(0xd8c7eu);
        gp()[ecx] = stack(0xcu);
        write(gp()[ecx] + 4u, 0xd8c82u, gp()[esi]);
        mark(0xd8c85u);
        gp()[edx] = read(gp()[eax] + 0x13cu);
        write(gp()[ecx], 0xd8c8bu, gp()[edx]);
        mark(0xd8c8du);
        state_.set(eax, read(gp()[eax] + 0x138u, 2), 2, 0);
        write(gp()[ecx] + 8u, 0xd8c94u, gp()[eax], 2);
        finish(0xd8c98u, 0xd8c99u);
    }

    void copy_object_attribution() {
        mark(0xd8c9cu);
        gp()[edx] = read(gp()[eax] + 0xc8u);
        mark(0xd8ca2u);
        gp()[ecx] = stack(0xcu);
        write(gp()[ecx] + 4u, 0xd8ca6u, gp()[edx]);
        mark(0xd8ca9u);
        gp()[edx] = read(gp()[eax] + 0xc4u);
        write(gp()[ecx], 0xd8cafu, gp()[edx]);
        mark(0xd8cb1u);
        state_.set(eax, read(gp()[eax] + 0xc2u, 2), 2, 0);
        write(gp()[ecx] + 8u, 0xd8cb8u, gp()[eax], 2);
        finish(0xd8cbcu, 0xd8cbdu);
    }

    void copy_default() {
        mark(0xd8cc0u);
        gp()[ecx] = read(select(0x46e8c0u, 0x473980u));
        mark(0xd8cc6u);
        gp()[eax] = read(gp()[ecx]);
        mark(0xd8cc8u);
        gp()[edx] = stack(0xcu);
        write(gp()[edx], 0xd8cccu, gp()[eax]);
        mark(0xd8cceu);
        gp()[eax] = read(gp()[ecx] + 4u);
        write(gp()[edx] + 4u, 0xd8cd1u, gp()[eax]);
        mark(0xd8cd4u);
        gp()[ecx] = read(gp()[ecx] + 8u);
        write(gp()[edx] + 8u, 0xd8cd7u, gp()[ecx]);
        finish(0xd8cdau, 0xd8cdbu);
    }
};

} // namespace halo2::native_tu15_damage_attribution
