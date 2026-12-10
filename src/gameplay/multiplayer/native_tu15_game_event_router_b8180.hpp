#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"

namespace halo2::native_game_event_router_detail {

using namespace native_object_tick_detail::boundary;
inline constexpr std::uint32_t none = 0xffffffffu;

// AFB30 and AFB80 look up the same entity but check opposite states of
// the backed flag at the entity record. Their other effects are identical.
template<bool Flagged, class State>
void recipient_entity(State &state) {
    constexpr auto entry = Flagged ? 0xafb30u : 0xafb80u;
    auto &gp = state.gp;
    auto &flags = state.flags;
    auto at = [&](std::uint32_t offset) { state.instruction_literal(entry + offset); };
    auto load = [&](std::uint32_t offset, std::uint32_t address, unsigned width = 4u) {
        at(offset);
        return physics_step_detail::r(state.memory, address, width);
    };
    at(0x00u);
    gp[eax] = flags.logic(none, 4);
    at(0x03u);
    flags.minus(gp[ecx], none, 4);
    at(0x06u);
    if (!flags.zf) {
        gp[edx] = load(0x08u, 0x4ecbd0u);
        gp[edx] = load(0x0eu, gp[edx] + 0x44u);
        at(0x11u);
        gp[ecx] = flags.logic(gp[ecx] & 0xffffu, 4);
        at(0x17u);
        gp[ecx] *= 3u;
        gp[ecx] = load(0x1au, gp[edx] + gp[ecx] * 4u + 8u);
        gp[ecx] = load(0x1eu, gp[ecx] + 0xd4u);
        at(0x24u);
        flags.minus(gp[ecx], none, 4);
        at(0x27u);
        if (!flags.zf) {
            gp[edx] = load(0x29u, 0x4dc04cu);
            gp[edx] = load(0x2fu, gp[edx] + 4u);
            gp[edx] = load(0x32u, gp[edx] + 0x20a4u);
            at(0x38u);
            native_two_bone_solve::push_word(state, entry + 0x38u, gp[ebx]);
            at(0x39u);
            native_two_bone_solve::push_word(state, entry + 0x39u, gp[esi]);
            at(0x3au);
            gp[esi] = gp[ecx];
            at(0x3cu);
            gp[esi] = flags.logic(gp[esi] & 0x3ffu, 4);
            state.set(ebx, load(0x42u, gp[edx] + gp[esi] * 8u + 0x44u, 1), 1, 0);
            at(0x46u);
            gp[esi] = state.pop();
            at(0x47u);
            flags.logic(gp[ebx] & 4u, 1);
            at(0x4au);
            gp[ebx] = state.pop();
            at(0x4bu);
            if ((!flags.zf) == Flagged) {
                at(0x4du);
                gp[eax] = gp[ecx];
            }
        }
    }
    at(0x4fu);
    (void)state.pop();
}

// B8180 converts the recipient handles and routes the original event payload
// through the existing simulation recipient and transmission services.
template<class State>
class EventRouter {
    State &state_;
    decltype(State::gp) &gp_ = state_.gp;
    decltype(State::flags) &flags_ = state_.flags;

    void at(std::uint32_t site) { state_.instruction_literal(site); }
    std::uint32_t local(unsigned offset) const { return gp_[esp] + offset; }
    bool less() const { return flags_.sf != flags_.of; }
    bool positive() const { return !flags_.zf && !less(); }

    std::uint32_t load(std::uint32_t site, std::uint32_t address, unsigned bytes = 4u) {
        at(site);
        return physics_step_detail::r(state_.memory, address, bytes);
    }

    void store(std::uint32_t site, std::uint32_t address, std::uint32_t value) {
        at(site);
        physics_step_detail::w(state_.memory, state_.observe, site, address, 4, value);
    }

    void push(std::uint32_t site, std::uint32_t value) {
        at(site);
        native_two_bone_solve::push_word(state_, site, value);
    }

    void pop(std::uint32_t site, unsigned reg) {
        at(site);
        gp_[reg] = state_.pop();
    }

    template<class Dispatch>
    void call(Dispatch &dispatch, std::uint32_t target, std::uint32_t site, std::uint32_t resume) {
        push(site, resume);
        dispatch(state_, target, site);
    }

    bool has_network_mode() {
        at(0xb8180u);
        gp_[esp] = flags_.minus(gp_[esp], 0xcu, 4);
        push(0xb8183u, gp_[ebx]);
        push(0xb8184u, gp_[ebp]);
        gp_[ebp] = load(0xb8185u, local(0x1c));
        at(0xb8189u);
        gp_[ebx] = gp_[eax];
        gp_[eax] = load(0xb818bu, 0x4dc04cu);
        push(0xb8190u, gp_[edi]);
        gp_[edi] = load(0xb8191u, gp_[eax] + 8u);
        at(0xb8194u);
        flags_.minus(gp_[edi], 4u, 4);
        at(0xb8197u);
        if (flags_.zf)
            return true;
        at(0xb8199u);
        flags_.minus(gp_[edi], 5u, 4);
        at(0xb819cu);
        return flags_.zf;
    }

    template<class Dispatch>
    void convert_recipient(Dispatch &dispatch) {
        at(0xb81d0u);
        flags_.minus(gp_[edi], 3u, 4);
        at(0xb81d3u);
        if (!flags_.zf) {
            at(0xb81d5u);
            flags_.minus(gp_[edi], 5u, 4);
            at(0xb81d8u);
        }
        if (flags_.zf) {
            at(0xb81e8u);
            gp_[eax] += gp_[esi] * 4u;
            gp_[ecx] = load(0xb81ebu, local(0x14) + gp_[eax]);
            call(dispatch, 0xafb80u, 0xb81efu, 0xb81f4u);
        } else {
            at(0xb81dau);
            gp_[edx] = gp_[eax] + gp_[esi] * 4u;
            gp_[ecx] = load(0xb81ddu, local(0x14) + gp_[edx]);
            call(dispatch, 0xafb30u, 0xb81e1u, 0xb81e6u);
            at(0xb81e6u);
        }
    }

    template<class Dispatch>
    bool collect_recipients(Dispatch &dispatch) {
        gp_[eax] = load(0xb81a2u, gp_[eax] + 4u);
        push(0xb81a5u, gp_[esi]);
        at(0xb81a6u);
        gp_[eax] = flags_.plus(gp_[eax], 0xb0acu, 4);
        at(0xb81abu);
        gp_[esi] = flags_.logic(0u, 4);
        at(0xb81adu);
        flags_.logic(gp_[ebp], 4);
        store(0xb81afu, local(0x10), gp_[eax]);
        at(0xb81b3u);
        if (!positive())
            return true;

        gp_[eax] = load(0xb81b5u, local(0x28));
        at(0xb81b9u);
        gp_[ecx] = local(0x14);
        at(0xb81bdu);
        gp_[eax] = flags_.minus(gp_[eax], gp_[ecx], 4);
        store(0xb81bfu, local(0x24), gp_[eax]);
        at(0xb81c3u);
        for (;;) {
            convert_recipient(dispatch);
            store(0xb81f4u, local(0x14) + gp_[esi] * 4u, gp_[eax]);
            at(0xb81f8u);
            gp_[esi] = flags_.increment(gp_[esi], 4, false);
            at(0xb81f9u);
            flags_.minus(gp_[esi], gp_[ebp], 4);
            at(0xb81fbu);
            if (!less())
                break;
            gp_[eax] = load(0xb81c5u, local(0x24));
            at(0xb81c9u);
        }

        at(0xb81fdu);
        flags_.logic(gp_[ebp], 4);
        at(0xb81ffu);
        if (!positive())
            return true;
        flags_.minus(load(0xb8201u, local(0x14)), none, 4);
        at(0xb8206u);
        return !flags_.zf;
    }

public:
    explicit EventRouter(State &state) : state_(state) {}

    template<class Dispatch>
    void send_event(Dispatch &dispatch) {
        at(0xb8264u);
        flags_.minus(gp_[eax], none, 4);
        at(0xb8267u);
        if (flags_.zf)
            return;
        gp_[ecx] = load(0xb8269u, local(0x34));
        gp_[edx] = load(0xb826du, local(0x30));
        push(0xb8271u, gp_[ecx]);
        gp_[ecx] = load(0xb8272u, local(0x30));
        push(0xb8276u, gp_[edx]);
        push(0xb8277u, gp_[ecx]);
        at(0xb8278u);
        gp_[ecx] = gp_[eax];
        at(0xb827au);
        gp_[eax] = flags_.logic(0u, 4);
        at(0xb827cu);
        gp_[edx] = 1u;
        at(0xb8281u);
        gp_[edx] = flags_.shift(gp_[edx], gp_[ecx] & 0xffu, 4);
        at(0xb8283u);
        flags_.logic(gp_[ebp], 4);
        at(0xb8285u);
        state_.set(eax, !positive(), 1, 0);
        at(0xb8288u);
        gp_[ecx] = local(0x20);
        push(0xb828cu, gp_[edx]);
        gp_[edx] = load(0xb828du, local(0x30));
        at(0xb8291u);
        gp_[eax] = flags_.increment(gp_[eax], 4, true);
        at(0xb8292u);
        gp_[eax] = flags_.logic(gp_[eax] & gp_[ecx], 4);
        push(0xb8294u, gp_[eax]);
        gp_[eax] = load(0xb8295u, local(0x24));
        push(0xb8299u, gp_[ebp]);
        push(0xb829au, gp_[edx]);
        push(0xb829bu, gp_[eax]);
        call(dispatch, 0x8f310u, 0xb829cu, 0xb82a1u);
    }

    template<class Dispatch>
    void route_recipient(Dispatch &dispatch) {
        at(0xb820cu);
        flags_.minus(gp_[edi], 3u, 4);
        at(0xb820fu);
        if (flags_.zf)
            return;
        at(0xb8215u);
        flags_.minus(gp_[edi], 5u, 4);
        at(0xb8218u);
        if (flags_.zf)
            return;
        at(0xb821eu);
        flags_.minus(gp_[ebx], none, 4);
        at(0xb8221u);
        if (flags_.zf)
            return;
        gp_[ecx] = load(0xb8223u, 0x4f54f4u);
        gp_[edx] = load(0xb8229u, gp_[ecx] + 0x44u);
        at(0xb822cu);
        gp_[ebx] = flags_.logic(gp_[ebx] & 0xffffu, 4);
        at(0xb8232u);
        gp_[ebx] = flags_.product(gp_[ebx], 0x21cu);
        state_.set(eax, load(0xb8238u, gp_[ebx] + gp_[edx] + 0x1au, 2), 2, 0);
        at(0xb823du);
        gp_[ebx] = flags_.plus(gp_[ebx], gp_[edx], 4);
        at(0xb823fu);
        flags_.minus(gp_[eax] & 0xffffu, 0xffffu, 2);
        at(0xb8243u);
        if (flags_.zf)
            return;
        at(0xb8245u);
        gp_[eax] = std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(gp_[eax])));
        at(0xb8248u);
        gp_[eax] = flags_.plus(gp_[eax], 8u, 4);
        at(0xb824bu);
        gp_[edx] = gp_[eax] * 3u;
        gp_[eax] = load(0xb824eu, 0x4f54f0u);
        at(0xb8253u);
        gp_[ecx] = gp_[eax] + gp_[edx] * 2u;
        gp_[edx] = load(0xb8256u, 0x4dc04cu);
        push(0xb825cu, gp_[ecx]);
        gp_[ecx] = load(0xb825du, gp_[edx]);
        call(dispatch, 0x877c0u, 0xb825fu, 0xb8264u);
        send_event(dispatch);
    }

    void finish(bool saved_esi) {
        if (saved_esi)
            pop(0xb82a1u, esi);
        pop(0xb82a2u, edi);
        pop(0xb82a3u, ebp);
        pop(0xb82a4u, ebx);
        at(0xb82a5u);
        gp_[esp] = flags_.plus(gp_[esp], 0xcu, 4);
        at(0xb82a8u);
        (void)state_.pop();
        gp_[esp] += 0x18u;
    }

    template<class Dispatch>
    void run(Dispatch dispatch) {
        const bool active = has_network_mode();
        if (active && collect_recipients(dispatch))
            route_recipient(dispatch);
        finish(active);
    }
};

} // namespace halo2::native_game_event_router_detail
