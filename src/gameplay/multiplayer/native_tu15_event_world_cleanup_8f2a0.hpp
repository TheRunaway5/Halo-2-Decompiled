#pragma once

#include "gameplay/multiplayer/native_tu15_game_event_descriptor.hpp"

namespace halo2::native_event_world_cleanup_detail {

using namespace native_object_tick_detail::boundary;

template<class State>
class EventWorldCleanup {
    State &state_;
    decltype(State::gp) &gp_ = state_.gp;
    decltype(State::flags) &flags_ = state_.flags;
    static constexpr std::uint32_t none = 0xffffffffu;

    void at(std::uint32_t site) { state_.instruction_literal(site); }

    std::uint32_t load(std::uint32_t site, std::uint32_t address, unsigned width = 4) {
        at(site);
        return physics_step_detail::r(state_.memory, address, width);
    }

    void push(std::uint32_t site, std::uint32_t value) {
        at(site);
        native_two_bone_solve::push_word(state_, site, value);
    }

    // The byte count and arithmetic flags become observable together after a
    // successful write, including when the count wraps from zero.
    void release_reference(std::uint32_t site) {
        const auto address = gp_[eax] + 7u;
        const auto previous = load(site, address, 1);
        auto committed = flags_;
        const auto count = committed.increment(previous, 1, true);
        if (state_.observe) {
            const SourcePhysicsContactRecordObserver observe = [&](const auto &event) {
                flags_ = committed;
                state_.observe(event);
            };
            physics_step_detail::w(state_.memory, observe, site, address, 1, count);
        } else {
            physics_step_detail::w(state_.memory, {}, site, address, 1, count);
            flags_ = committed;
        }
    }

    void release_first_entity() {
        gp_[ecx] = load(0x8f2beu, gp_[edi] + 0x10u);
        at(0x8f2c1u);
        flags_.minus(gp_[ecx], none, 4);
        at(0x8f2c4u);
        if (flags_.zf)
            return;
        gp_[edx] = load(0x8f2c6u, gp_[esi] + 0x14u);
        at(0x8f2c9u);
        gp_[eax] = gp_[ecx];
        at(0x8f2cbu);
        gp_[eax] = flags_.logic(gp_[eax] & 0x3ffu, 4);
        at(0x8f2d0u);
        gp_[eax] *= 9u;
        at(0x8f2d3u);
        gp_[eax] = gp_[edx] + gp_[eax] * 4u + 0x14u;
        const auto handle = load(0x8f2d7u, gp_[eax]);
        flags_.minus(handle, gp_[ecx], 4);
        at(0x8f2d9u);
        if (!flags_.zf)
            return;
        at(0x8f2dbu);
        flags_.logic(gp_[eax], 4);
        at(0x8f2ddu);
        if (!flags_.zf)
            release_reference(0x8f2dfu);
    }

    void release_second_entity() {
        gp_[ecx] = load(0x8f2e2u, gp_[edi] + 0x14u);
        at(0x8f2e5u);
        flags_.minus(gp_[ecx], none, 4);
        at(0x8f2e8u);
        if (flags_.zf)
            return;
        gp_[esi] = load(0x8f2eau, gp_[esi] + 0x14u);
        at(0x8f2edu);
        gp_[eax] = gp_[ecx];
        at(0x8f2efu);
        gp_[eax] = flags_.logic(gp_[eax] & 0x3ffu, 4);
        at(0x8f2f4u);
        gp_[edx] = gp_[eax] * 9u;
        at(0x8f2f7u);
        gp_[eax] = gp_[esi] + gp_[edx] * 4u + 0x14u;
        const auto handle = load(0x8f2fbu, gp_[eax]);
        flags_.minus(handle, gp_[ecx], 4);
        at(0x8f2fdu);
        if (!flags_.zf)
            return;
        at(0x8f2ffu);
        flags_.logic(gp_[eax], 4);
        at(0x8f301u);
        if (!flags_.zf)
            release_reference(0x8f303u);
    }

public:
    explicit EventWorldCleanup(State &state) : state_(state) {}

    template<class Dispatch>
    void run(Dispatch dispatch) {
        push(0x8f2a0u, gp_[esi]);
        push(0x8f2a1u, gp_[edi]);
        gp_[edi] = load(0x8f2a2u, gp_[esp] + 0xcu);
        gp_[eax] = load(0x8f2a6u, gp_[edi] + 4u);
        at(0x8f2a9u);
        gp_[esi] = gp_[ecx];
        gp_[ecx] = load(0x8f2abu, gp_[esi] + 0x10u);
        gp_[ecx] = load(0x8f2aeu, gp_[ecx] + gp_[eax] * 4u + 0x88u);
        gp_[edx] = load(0x8f2b5u, gp_[ecx]);
        const auto target = load(0x8f2b7u, gp_[edx] + 0x10u);
        native_two_bone_solve::push_word(state_, 0x8f2b7u, 0x8f2bau);
        if (!native_game_event_descriptor_detail::run_entity_reference_method(state_, target))
            dispatch(state_, target, 0x8f2b7u);
        at(0x8f2bau);
        flags_.logic(gp_[eax], 1);
        at(0x8f2bcu);
        if (!flags_.zf) {
            release_first_entity();
            release_second_entity();
        }
        at(0x8f306u);
        gp_[edi] = state_.pop();
        at(0x8f307u);
        gp_[esi] = state_.pop();
        at(0x8f308u);
        (void)state_.pop();
        gp_[esp] += 4u;
    }
};

} // namespace halo2::native_event_world_cleanup_detail
