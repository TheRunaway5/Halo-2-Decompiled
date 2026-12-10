#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"

namespace halo2::native_ammunition_event_detail {

using namespace native_object_tick_detail::boundary;

// B2AD0 owns the event-9 record and passes its stack-backed context and
// payload to B8180. The event dispatcher retains ownership of publication.
template<class State>
class AmmunitionEvent {
    State &state_;
    decltype(State::gp) &gp_ = state_.gp;
    decltype(State::flags) &flags_ = state_.flags;
    static constexpr std::uint32_t none = 0xffffffffu;

    void at(std::uint32_t site) { state_.instruction_literal(site); }
    std::uint32_t local(unsigned offset) const { return gp_[esp] + offset; }

    std::uint32_t read(std::uint32_t site, std::uint32_t address, unsigned bytes = 4) {
        at(site);
        return physics_step_detail::r(state_.memory, address, bytes);
    }

    void store(std::uint32_t site, unsigned offset, unsigned bytes, std::uint32_t value) {
        at(site);
        physics_step_detail::w(state_.memory, state_.observe, site, local(offset), bytes, value);
    }

    void push(std::uint32_t site, std::uint32_t value) {
        at(site);
        native_two_bone_solve::push_word(state_, site, value);
    }

    bool has_recipient() {
        at(0xb2ad3u);
        flags_.minus(gp_[ecx], none, 4);
        at(0xb2ad6u);
        if (flags_.zf)
            return false;
        at(0xb2adcu);
        flags_.minus(gp_[esi], none, 4);
        at(0xb2adfu);
        if (flags_.zf)
            return false;
        at(0xb2ae5u);
        flags_.minus(gp_[edi], none, 4);
        at(0xb2ae8u);
        if (flags_.zf)
            return false;

        gp_[edx] = read(0xb2aeeu, 0x4ecbd0u);
        gp_[edx] = read(0xb2af4u, gp_[edx] + 0x44u);
        at(0xb2af7u);
        gp_[eax] = gp_[ecx];
        at(0xb2af9u);
        gp_[eax] = flags_.logic(gp_[eax] & 0xffffu, 4);
        at(0xb2afeu);
        gp_[eax] *= 3u;
        gp_[eax] = read(0xb2b01u, gp_[edx] + gp_[eax] * 4u + 8u);
        gp_[eax] = read(0xb2b05u, gp_[eax] + 0x13cu);
        at(0xb2b0bu);
        flags_.minus(gp_[eax], none, 4);
        at(0xb2b0eu);
        return !flags_.zf;
    }

    template<class Dispatch>
    void publish(Dispatch &dispatch) {
        store(0xb2b10u, 0u, 4, gp_[ecx]);
        at(0xb2b13u);
        gp_[ecx] = flags_.logic(0u, 4);
        store(0xb2b15u, 8u, 4, gp_[ecx]);
        at(0xb2b19u);
        gp_[edx] = gp_[esi];
        at(0xb2b1bu);
        gp_[edx] = flags_.logic(gp_[edx] & 0xffffu, 4);
        store(0xb2b21u, 0xcu, 4, gp_[ecx]);
        gp_[ecx] = read(0xb2b25u, 0x4f0414u);
        at(0xb2b2bu);
        gp_[edx] = flags_.shift(gp_[edx], 4u, 4);
        gp_[edx] = read(0xb2b2eu, gp_[edx] + gp_[ecx] + 8u);
        state_.set(ecx, read(0xb2b32u, gp_[edx], 1), 1, 0);
        push(0xb2b34u, gp_[ebx]);
        at(0xb2b35u);
        gp_[ebx] = 1u;
        at(0xb2b3au);
        gp_[ebx] = flags_.shift(gp_[ebx], gp_[ecx] & 0xffu, 4);
        store(0xb2b3cu, 0xcu, 4, gp_[esi]);
        at(0xb2b40u);
        flags_.logic(gp_[ebx] & 4u, 1);
        at(0xb2b43u);
        gp_[ebx] = state_.pop();
        at(0xb2b44u);
        if (flags_.zf)
            store(0xb2b46u, 8u, 4, gp_[edi]);

        state_.set(ecx, read(0xb2b4au, local(0x14), 2), 2, 0);
        gp_[edx] = read(0xb2b4fu, 0x4db6b0u);
        push(0xb2b55u, gp_[edx]);
        store(0xb2b56u, 0x10u, 2, gp_[ecx] & 0xffffu);
        at(0xb2b5bu);
        gp_[ecx] = local(8u);
        push(0xb2b5fu, gp_[ecx]);
        push(0xb2b60u, 0xcu);
        at(0xb2b62u);
        gp_[edx] = local(0xcu);
        push(0xb2b66u, gp_[edx]);
        push(0xb2b67u, 1u);
        push(0xb2b69u, 9u);
        store(0xb2b6bu, 0x1cu, 2, 1u);
        push(0xb2b72u, 0xb2b77u);
        dispatch(state_, 0xb8180u, 0xb2b72u);
    }

public:
    explicit AmmunitionEvent(State &state) : state_(state) {}

    template<class Dispatch>
    void run(Dispatch dispatch) {
        at(0xb2ad0u);
        gp_[esp] = flags_.minus(gp_[esp], 0x10u, 4);
        if (has_recipient())
            publish(dispatch);
        at(0xb2b77u);
        gp_[esp] = flags_.plus(gp_[esp], 0x10u, 4);
        at(0xb2b7au);
        (void)state_.pop();
        gp_[esp] += 4u;
    }
};

} // namespace halo2::native_ammunition_event_detail
