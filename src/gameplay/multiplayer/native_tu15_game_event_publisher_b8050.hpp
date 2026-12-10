#pragma once

#include "gameplay/multiplayer/native_tu15_game_event_router_b8180.hpp"

namespace halo2::native_game_event_publisher_detail {

using namespace native_object_tick_detail::boundary;

template<class State>
class EventPublisher {
public:
    explicit EventPublisher(State &state) : state_(state) {}

    template<class LookupPeer, class Publish>
    void run(LookupPeer lookup_peer, Publish publish) {
        const bool active = enter();
        if (active && collect_references()) {
            select_recipients(lookup_peer);
            prepare_packet();
            publish(state_);
        }
        finish(active);
    }

private:
    static constexpr std::uint32_t none = 0xffffffffu;
    static constexpr std::uint32_t network_world = 0x4dc04cu;
    static constexpr std::uint32_t player_headers = 0x4f54f4u;
    static constexpr std::uint32_t player_stride = 0x21cu;
    static constexpr std::uint32_t player_identities = 0x4f54f0u;
    State &state_;
    decltype(State::gp) &gp_ = state_.gp;
    decltype(State::flags) &flags_ = state_.flags;

    void at(std::uint32_t site) { state_.instruction_literal(site); }
    std::uint32_t local(std::uint32_t offset) const { return gp_[esp] + offset; }
    bool less() const { return flags_.sf != flags_.of; }
    bool positive() const { return !flags_.zf && !less(); }
    std::uint32_t load(std::uint32_t site, std::uint32_t address, unsigned width = 4) {
        at(site);
        return physics_step_detail::r(state_.memory, address, width);
    }
    void store(std::uint32_t site, std::uint32_t address, std::uint32_t value) {
        at(site);
        physics_step_detail::w(state_.memory, state_.observe, site, address, 4, value);
    }
    void push(std::uint32_t site, std::uint32_t value) {
        at(site);
        state_.push(site, value);
    }
    void pop(std::uint32_t site, unsigned destination) {
        at(site);
        gp_[destination] = state_.pop();
    }

    bool enter() {
        at(0xb8050u);
        gp_[esp] = flags_.minus(gp_[esp], 0xcu, 4);
        push(0xb8053u, gp_[ebx]);
        push(0xb8054u, gp_[ebp]);
        gp_[ebp] = load(0xb8055u, local(0x1c));
        at(0xb8059u);
        gp_[ebx] = gp_[eax];
        gp_[eax] = load(0xb805bu, network_world);
        push(0xb8060u, gp_[edi]);
        gp_[edi] = load(0xb8061u, gp_[eax] + 8u);
        at(0xb8064u);
        flags_.minus(gp_[edi], 4u, 4);
        at(0xb8067u);
        if (flags_.zf) return true;
        at(0xb8069u);
        flags_.minus(gp_[edi], 5u, 4);
        at(0xb806cu);
        return flags_.zf;
    }
    void remap_reference() {
        at(0xb80a0u);
        flags_.minus(gp_[edi], 3u, 4);
        at(0xb80a3u);
        if (!flags_.zf) {
            at(0xb80a5u);
            flags_.minus(gp_[edi], 5u, 4);
            at(0xb80a8u);
        }
        if (flags_.zf) {
            at(0xb80b8u);
            gp_[eax] += gp_[esi] * 4u;
            gp_[ecx] = load(0xb80bbu, local(0x14u) + gp_[eax]);
            push(0xb80bfu, 0xb80c4u);
            native_game_event_router_detail::recipient_entity<false>(state_);
            return;
        }
        at(0xb80aau);
        gp_[edx] = gp_[eax] + gp_[esi] * 4u;
        gp_[ecx] = load(0xb80adu, local(0x14u) + gp_[edx]);
        push(0xb80b1u, 0xb80b6u);
        native_game_event_router_detail::recipient_entity<true>(state_);
        at(0xb80b6u);
    }
    bool collect_references() {
        gp_[eax] = load(0xb8072u, gp_[eax] + 4u);
        push(0xb8075u, gp_[esi]);
        at(0xb8076u);
        gp_[eax] = flags_.plus(gp_[eax], 0xb0acu, 4);
        at(0xb807bu);
        gp_[esi] = flags_.logic(0, 4);
        at(0xb807du);
        flags_.logic(gp_[ebp], 4);
        store(0xb807fu, local(0x10u), gp_[eax]);
        at(0xb8083u);
        if (!positive()) return true;

        gp_[eax] = load(0xb8085u, local(0x28u));
        at(0xb8089u);
        gp_[ecx] = local(0x14u);
        at(0xb808du);
        gp_[eax] = flags_.minus(gp_[eax], gp_[ecx], 4);
        store(0xb808fu, local(0x24u), gp_[eax]);
        at(0xb8093u);
        for (;;) {
            remap_reference();
            store(0xb80c4u, local(0x14u) + gp_[esi] * 4u, gp_[eax]);
            at(0xb80c8u);
            gp_[esi] = flags_.increment(gp_[esi], 4, false);
            at(0xb80c9u);
            flags_.minus(gp_[esi], gp_[ebp], 4);
            at(0xb80cbu);
            if (!less()) break;
            gp_[eax] = load(0xb8095u, local(0x24u));
            at(0xb8099u);
        }
        at(0xb80cdu);
        flags_.logic(gp_[ebp], 4);
        at(0xb80cfu);
        if (!positive()) return true;
        flags_.minus(load(0xb80d1u, local(0x14u)), none, 4);
        at(0xb80d6u);
        return !flags_.zf;
    }

    template<class LookupPeer>
    void select_recipients(LookupPeer &lookup_peer) {
        at(0xb80dcu);
        gp_[esi] = flags_.logic(none, 4);
        at(0xb80dfu);
        flags_.minus(gp_[edi], 3u, 4);
        at(0xb80e2u);
        if (flags_.zf) return;
        at(0xb80e4u);
        flags_.minus(gp_[edi], 5u, 4);
        at(0xb80e7u);
        if (flags_.zf) return;
        at(0xb80e9u);
        flags_.minus(gp_[ebx], none, 4);
        at(0xb80ecu);
        if (flags_.zf) return;

        gp_[ecx] = load(0xb80eeu, player_headers);
        gp_[edx] = load(0xb80f4u, gp_[ecx] + 0x44u);
        at(0xb80f7u);
        gp_[ebx] = flags_.logic(gp_[ebx] & 0xffffu, 4);
        at(0xb80fdu);
        gp_[ebx] = flags_.product(gp_[ebx], player_stride);
        state_.set(eax, load(0xb8103u, gp_[ebx] + gp_[edx] + 0x1au, 2), 2, 0);
        at(0xb8108u);
        gp_[ebx] = flags_.plus(gp_[ebx], gp_[edx], 4);
        at(0xb810au);
        flags_.minus(gp_[eax], none, 2);
        at(0xb810eu);
        if (flags_.zf) return;

        at(0xb8110u);
        gp_[eax] = std::uint32_t(std::int32_t(std::int16_t(gp_[eax])));
        at(0xb8113u);
        gp_[eax] = flags_.plus(gp_[eax], 8u, 4);
        at(0xb8116u);
        gp_[edx] = gp_[eax] * 3u;
        gp_[eax] = load(0xb8119u, player_identities);
        at(0xb811eu);
        gp_[ecx] = gp_[eax] + gp_[edx] * 2u;
        gp_[edx] = load(0xb8121u, network_world);
        push(0xb8127u, gp_[ecx]);
        gp_[ecx] = load(0xb8128u, gp_[edx]);
        push(0xb812au, 0xb812fu);
        lookup_peer(state_);
        at(0xb812fu);
        flags_.minus(gp_[eax], none, 4);
        at(0xb8132u);
        if (flags_.zf) return;
        at(0xb8134u);
        gp_[esi] = 1;
        at(0xb8139u);
        gp_[ecx] = gp_[eax];
        at(0xb813bu);
        gp_[esi] = flags_.shift(gp_[esi], gp_[ecx] & 0xffu, 4);
        at(0xb813du);
        gp_[esi] = ~gp_[esi];
    }
    void prepare_packet() {
        gp_[eax] = load(0xb813fu, local(0x34u));
        gp_[ecx] = load(0xb8143u, local(0x30u));
        gp_[edx] = load(0xb8147u, local(0x2cu));
        push(0xb814bu, gp_[eax]);
        at(0xb814cu);
        gp_[eax] = flags_.logic(0, 4);
        at(0xb814eu);
        flags_.logic(gp_[ebp], 4);
        at(0xb8150u);
        state_.set(eax, !positive(), 1, 0);
        push(0xb8153u, gp_[ecx]);
        push(0xb8154u, gp_[edx]);
        gp_[edx] = load(0xb8155u, local(0x2cu));
        push(0xb8159u, gp_[esi]);
        at(0xb815au);
        gp_[ecx] = local(0x24u);
        at(0xb815eu);
        gp_[eax] = flags_.increment(gp_[eax], 4, true);
        at(0xb815fu);
        gp_[eax] = flags_.logic(gp_[eax] & gp_[ecx], 4);
        push(0xb8161u, gp_[eax]);
        gp_[eax] = load(0xb8162u, local(0x24u));
        push(0xb8166u, gp_[ebp]);
        push(0xb8167u, gp_[edx]);
        push(0xb8168u, gp_[eax]);
        push(0xb8169u, 0xb816eu);
    }
    void finish(bool saved_esi) {
        if (saved_esi) pop(0xb816eu, esi);
        pop(0xb816fu, edi);
        pop(0xb8170u, ebp);
        pop(0xb8171u, ebx);
        at(0xb8172u);
        gp_[esp] = flags_.plus(gp_[esp], 0xcu, 4);
        at(0xb8175u);
        state_.pop();
        gp_[esp] += 0x18u;
    }
};

} // namespace halo2::native_game_event_publisher_detail
