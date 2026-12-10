#pragma once

#include "gameplay/multiplayer/native_tu15_game_event_descriptor.hpp"
#include "gameplay/multiplayer/native_tu15_session_recipient_iterator_6a890.hpp"

namespace halo2::native_game_event_packet_detail {

using namespace native_object_tick_detail::boundary;

template<class State>
class EventPacket {
    State &state_;
    decltype(State::gp) &gp_ = state_.gp;
    decltype(State::flags) &flags_ = state_.flags;

    void at(std::uint32_t site) { state_.instruction_literal(site); }
    std::uint32_t local(unsigned offset) const { return gp_[esp] + offset; }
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
        native_two_bone_solve::push_word(state_, site, value);
    }

    void pop(std::uint32_t site, unsigned reg) {
        at(site);
        gp_[reg] = state_.pop();
    }

    void leave(bool published) {
        const std::uint32_t first = published ? 0x8f475u : 0x8f48du;
        pop(first, edi);
        pop(first + 1u, esi);
        pop(first + 2u, ebp);
        pop(first + 3u, ebx);
        at(first + 4u);
        gp_[esp] = flags_.plus(gp_[esp], 8u, 4);
        at(first + 7u);
        (void)state_.pop();
        gp_[esp] += 32u;
    }

    void include_recipient() {
        gp_[eax] = load(0x8f350u, local(0x20));
        const auto link = load(0x8f354u, gp_[eax] + 0x3cu);
        flags_.minus(link, 0xffffffffu, 4);
        at(0x8f358u);
        if (flags_.zf)
            return;
        state_.set(ecx, load(0x8f35au, gp_[eax] + 0x75u, 1), 1, 0);
        at(0x8f35du);
        flags_.logic(gp_[ecx], 1);
        at(0x8f35fu);
        if (flags_.zf)
            return;
        gp_[ecx] = load(0x8f361u, gp_[eax] + 0x1cu);
        at(0x8f364u);
        flags_.logic(gp_[ecx], 4);
        at(0x8f366u);
        if (less())
            return;
        at(0x8f368u);
        flags_.minus(gp_[ecx], 16u, 4);
        at(0x8f36bu);
        if (!less())
            return;
        at(0x8f36du);
        gp_[edx] = 1u;
        at(0x8f372u);
        gp_[edx] = flags_.shift(gp_[edx], gp_[ecx] & 0xffu, 4);
        gp_[ecx] = load(0x8f374u, local(0x2c));
        at(0x8f378u);
        flags_.logic(gp_[ecx] & gp_[edx], 4);
        at(0x8f37au);
        if (flags_.zf)
            return;
        gp_[ecx] = load(0x8f37cu, gp_[eax] + 0x10u);
        at(0x8f37fu);
        gp_[edx] = 1u;
        at(0x8f384u);
        gp_[edx] = flags_.shift(gp_[edx], gp_[ecx] & 0xffu, 4);
        at(0x8f386u);
        gp_[ebx] = flags_.logic(gp_[ebx] | gp_[edx], 4);
    }

    bool collect_channels() {
        at(0x8f310u);
        gp_[esp] = flags_.minus(gp_[esp], 8u, 4);
        gp_[eax] = load(0x8f313u, local(0xc));
        push(0x8f317u, gp_[ebx]);
        push(0x8f318u, gp_[ebp]);
        gp_[ebp] = load(0x8f319u, local(0x18));
        push(0x8f31du, gp_[esi]);
        push(0x8f31eu, gp_[edi]);
        gp_[edi] = load(0x8f31fu, gp_[eax] + 8u);
        at(0x8f322u);
        gp_[ecx] = local(0x20);
        at(0x8f326u);
        gp_[ebx] = flags_.logic(0, 4);
        push(0x8f328u, gp_[ecx]);
        at(0x8f329u);
        gp_[esi] = local(0x14);
        store(0x8f32du, local(0x24), gp_[ebx]);
        store(0x8f331u, local(0x14), 0xffffffffu);
        store(0x8f339u, local(0x18), gp_[ebx]);
        push(0x8f33du, 0x8f342u);
        native_session_recipient_iterator_detail::next_recipient(state_);
        at(0x8f342u);
        flags_.logic(gp_[eax], 1);
        at(0x8f344u);
        if (flags_.zf)
            return false;
        at(0x8f34au);

        do {
            include_recipient();
            at(0x8f388u);
            gp_[eax] = local(0x20);
            push(0x8f38cu, gp_[eax]);
            at(0x8f38du);
            gp_[esi] = local(0x14);
            push(0x8f391u, 0x8f396u);
            native_session_recipient_iterator_detail::next_recipient(state_);
            at(0x8f396u);
            flags_.logic(gp_[eax], 1);
            at(0x8f398u);
        } while (!flags_.zf);

        at(0x8f39au);
        flags_.logic(gp_[ebx], 4);
        store(0x8f39cu, local(0x20), gp_[ebx]);
        at(0x8f3a0u);
        return !flags_.zf;
    }

    void populate_record() {
        gp_[edx] = load(0x8f3bcu, local(0x1c));
        gp_[eax] = load(0x8f3c0u, gp_[edx] + 0x10u);
        gp_[ebx] = load(0x8f3c3u, gp_[eax] + gp_[ebp] * 4u + 0x88u);
        gp_[ecx] = load(0x8f3cau, local(0x38));
        gp_[edi] = load(0x8f3ceu, local(0x28));
        store(0x8f3d2u, gp_[esi] + 4u, gp_[ebp]);
        gp_[ebp] = load(0x8f3d5u, local(0x24));
        at(0x8f3d9u);
        flags_.logic(gp_[ebp], 4);
        store(0x8f3dbu, local(0x2c), gp_[ebx]);
        store(0x8f3dfu, gp_[esi] + 0xcu, gp_[ecx]);
        at(0x8f3e2u);
        if (positive()) {
            gp_[eax] = load(0x8f3e4u, gp_[edi]);
            at(0x8f3e6u);
            flags_.minus(gp_[eax], 0xffffffffu, 4);
            at(0x8f3e9u);
            if (!flags_.zf)
                store(0x8f3ebu, gp_[esi] + 0x10u, gp_[eax]);
        }

        at(0x8f3eeu);
        gp_[eax] = 1u;
        at(0x8f3f3u);
        flags_.minus(gp_[ebp], gp_[eax], 4);
        at(0x8f3f5u);
        if (!positive())
            return;
        at(0x8f3f7u);
        gp_[edx] = gp_[esi] + 0x14u;
        at(0x8f3fau);
        do {
            gp_[ecx] = load(0x8f400u, gp_[edi] + gp_[eax] * 4u);
            at(0x8f403u);
            flags_.minus(gp_[ecx], 0xffffffffu, 4);
            at(0x8f406u);
            if (!flags_.zf)
                store(0x8f408u, gp_[edx], gp_[ecx]);
            at(0x8f40au);
            gp_[eax] = flags_.increment(gp_[eax], 4, false);
            at(0x8f40bu);
            gp_[edx] = flags_.plus(gp_[edx], 4u, 4);
            at(0x8f40eu);
            flags_.minus(gp_[eax], gp_[ebp], 4);
            at(0x8f410u);
        } while (less());
    }

    void hold_entities() {
        at(0x8f435u);
        flags_.logic(gp_[eax], 1);
        at(0x8f437u);
        if (flags_.zf)
            return;
        at(0x8f439u);
        gp_[ecx] = flags_.logic(0, 4);
        at(0x8f43bu);
        flags_.logic(gp_[ebp], 4);
        at(0x8f43du);
        if (!positive())
            return;
        at(0x8f43fu);
        do {
            gp_[eax] = load(0x8f440u, gp_[edi] + gp_[ecx] * 4u);
            at(0x8f443u);
            flags_.minus(gp_[eax], 0xffffffffu, 4);
            at(0x8f446u);
            if (!flags_.zf) {
                at(0x8f448u);
                gp_[eax] = flags_.logic(gp_[eax] & 0x3ffu, 4);
                at(0x8f44du);
                gp_[edx] = gp_[eax] * 9u;
                gp_[eax] = load(0x8f450u, local(0x1c));
                gp_[eax] = load(0x8f454u, gp_[eax] + 0x14u);
                at(0x8f457u);
                gp_[eax] += gp_[edx] * 4u + 0x14u;
                const auto address = gp_[eax] + 7u;
                const auto old = load(0x8f45bu, address, 1);
                auto committed = flags_;
                const auto next = committed.increment(old, 1, false);
                if (state_.observe) {
                    const SourcePhysicsContactRecordObserver observed = [&](const auto &record) {
                        flags_ = committed;
                        state_.observe(record);
                    };
                    physics_step_detail::w(state_.memory, observed, 0x8f45bu, address, 1, next);
                } else {
                    physics_step_detail::w(state_.memory, {}, 0x8f45bu, address, 1, next);
                    flags_ = committed;
                }
            }
            at(0x8f45eu);
            gp_[ecx] = flags_.increment(gp_[ecx], 4, false);
            at(0x8f45fu);
            flags_.minus(gp_[ecx], gp_[ebp], 4);
            at(0x8f461u);
        } while (less());
    }

public:
    explicit EventPacket(State &state) : state_(state) {}

    template<class Allocate, class StorePayload, class Descriptor, class Send, class Release>
    void run(Allocate allocate, StorePayload store_payload, Descriptor descriptor,
             Send send, Release release) {
        if (!collect_channels()) {
            leave(false);
            return;
        }
        gp_[ecx] = load(0x8f3a6u, local(0x1c));
        gp_[ebx] = load(0x8f3aau, gp_[ecx] + 0xcu);
        push(0x8f3adu, 0x8f3b2u);
        allocate(state_);
        at(0x8f3b2u);
        gp_[esi] = gp_[eax];
        at(0x8f3b4u);
        flags_.logic(gp_[esi], 4);
        at(0x8f3b6u);
        if (flags_.zf) {
            leave(false);
            return;
        }

        populate_record();
        gp_[eax] = load(0x8f412u, local(0x30));
        at(0x8f416u);
        flags_.logic(gp_[eax], 4);
        at(0x8f418u);
        if (positive()) {
            gp_[edx] = load(0x8f41au, local(0x34));
            push(0x8f41eu, gp_[edx]);
            at(0x8f41fu);
            gp_[ebx] = gp_[esi];
            push(0x8f421u, 0x8f426u);
            store_payload(state_);
            at(0x8f426u);
            flags_.logic(gp_[eax], 1);
            at(0x8f428u);
            if (flags_.zf) {
                gp_[ecx] = load(0x8f47fu, local(0x1c));
                gp_[edx] = load(0x8f483u, gp_[ecx] + 0xcu);
                at(0x8f486u);
                gp_[eax] = gp_[esi];
                push(0x8f488u, 0x8f48du);
                release(state_);
                leave(false);
                return;
            }
            gp_[ebx] = load(0x8f42au, local(0x2c));
        }

        gp_[eax] = load(0x8f42eu, gp_[ebx]);
        at(0x8f430u);
        gp_[ecx] = gp_[ebx];
        const auto target = load(0x8f432u, gp_[eax] + 0x10u);
        native_two_bone_solve::push_word(state_, 0x8f432u, 0x8f435u);
        if (!native_game_event_descriptor_detail::run_entity_reference_method(state_, target))
            descriptor(state_, target);
        hold_entities();

        gp_[ecx] = load(0x8f463u, local(0x20));
        gp_[edx] = load(0x8f467u, local(0x1c));
        gp_[eax] = load(0x8f46bu, gp_[edx] + 0xcu);
        push(0x8f46eu, gp_[ecx]);
        push(0x8f46fu, gp_[eax]);
        push(0x8f470u, 0x8f475u);
        send(state_);
        leave(true);
    }
};

} // namespace halo2::native_game_event_packet_detail
