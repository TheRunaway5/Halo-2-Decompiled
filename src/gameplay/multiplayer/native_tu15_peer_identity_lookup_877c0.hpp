#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"

namespace halo2::native_peer_identity_lookup_detail {

using namespace native_object_tick_detail::boundary;

// 877C0 resolves a six-byte connection identity against all sixteen occupied
// rows. A later matching row replaces an earlier match.
template<class State>
class PeerIdentityLookup {
    State &state_;
    decltype(State::gp) &gp_ = state_.gp;
    decltype(State::flags) &flags_ = state_.flags;

    void at(std::uint32_t site) { state_.instruction_literal(site); }
    std::uint32_t local(unsigned offset) const { return gp_[esp] + offset; }

    std::uint32_t load(std::uint32_t site, std::uint32_t address) {
        at(site);
        return physics_step_detail::r(state_.memory, address);
    }

    void store_result(std::uint32_t site, std::uint32_t value) {
        at(site);
        physics_step_detail::w(state_.memory, state_.observe, site, local(0x10), 4, value);
    }

    void push(std::uint32_t site, unsigned reg) {
        at(site);
        native_two_bone_solve::push_word(state_, site, gp_[reg]);
    }

    void pop(std::uint32_t site, unsigned reg) {
        at(site);
        gp_[reg] = state_.pop();
    }

    void compare_identity() {
        gp_[edi] = load(0x877e2u, local(0x18));
        at(0x877e6u);
        gp_[ecx] = 3u;
        at(0x877ebu);
        gp_[esi] = gp_[ebx];
        at(0x877edu);
        gp_[eax] = flags_.logic(0u, 4);

        at(0x877efu);
        // Each completed word advances the pointers and count. A fault
        // preserves the flags from before the repeated comparison.
        auto compared = flags_;
        const std::uint32_t step = (state_.other_flags & 0x400u) ? 0xfffffffeu : 2u;
        do {
            const auto local_word = physics_step_detail::r(state_.memory, gp_[esi], 2u);
            const auto target_word = physics_step_detail::r(state_.memory, gp_[edi], 2u);
            compared.minus(local_word, target_word, 2);
            gp_[esi] += step;
            gp_[edi] += step;
            --gp_[ecx];
        } while (gp_[ecx] && compared.zf);
        flags_ = compared;

        at(0x877f2u);
        if (flags_.zf)
            store_result(0x877f4u, gp_[edx]);
    }

public:
    explicit PeerIdentityLookup(State &state) : state_(state) {}

    void run() {
        push(0x877c0u, ecx);
        push(0x877c1u, ebx);
        push(0x877c2u, ebp);
        gp_[ebp] = load(0x877c3u, gp_[ecx] + 0x1cu);
        push(0x877c6u, esi);
        push(0x877c7u, edi);
        store_result(0x877c8u, 0xffffffffu);
        at(0x877d0u);
        gp_[edx] = flags_.logic(0u, 4);
        at(0x877d2u);
        gp_[ebx] = gp_[ecx] + 0x24u;
        for (;;) {
            at(0x877d5u);
            gp_[eax] = 1u;
            at(0x877dau);
            gp_[ecx] = gp_[edx];
            at(0x877dcu);
            gp_[eax] = flags_.shift(gp_[eax], gp_[ecx] & 0xffu, 4);
            at(0x877deu);
            flags_.logic(gp_[ebp] & gp_[eax], 4);
            at(0x877e0u);
            if (!flags_.zf)
                compare_identity();

            at(0x877f8u);
            gp_[edx] = flags_.increment(gp_[edx], 4, false);
            at(0x877f9u);
            gp_[ebx] = flags_.plus(gp_[ebx], 6u, 4);
            at(0x877fcu);
            flags_.minus(gp_[edx], 0x10u, 4);
            at(0x877ffu);
            if (flags_.sf == flags_.of)
                break;
        }

        gp_[eax] = load(0x87801u, local(0x10));
        pop(0x87805u, edi);
        pop(0x87806u, esi);
        pop(0x87807u, ebp);
        pop(0x87808u, ebx);
        pop(0x87809u, ecx);
        at(0x8780au);
        (void)state_.pop();
        gp_[esp] += 4u;
    }
};

} // namespace halo2::native_peer_identity_lookup_detail
