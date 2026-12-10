#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"

namespace halo2::native_game_event_publication_detail {

using namespace native_object_tick_detail::boundary;

template<class State>
class EventPublication {
    State &state_;
    decltype(State::gp) &gp_ = state_.gp;
    decltype(State::flags) &flags_ = state_.flags;
    static constexpr std::uint32_t allocator_global = 0x4e5458u;

    void at(std::uint32_t site) { state_.instruction_literal(site); }
    std::uint32_t local(unsigned offset) const { return gp_[esp] + offset; }

    std::uint32_t load(std::uint32_t site, std::uint32_t address, unsigned width = 4) {
        at(site);
        return physics_step_detail::r(state_.memory, address, width);
    }

    void store(std::uint32_t site, std::uint32_t address, std::uint32_t value) {
        at(site);
        physics_step_detail::w(state_.memory, state_.observe, site, address, 4, value);
    }

    template<class Operation>
    void update(std::uint32_t site, std::uint32_t address, Operation operation) {
        const auto previous = load(site, address);
        auto committed = flags_;
        const auto value = operation(committed, previous);
        if (state_.observe) {
            const SourcePhysicsContactRecordObserver observe = [&](const auto &record) {
                flags_ = committed;
                state_.observe(record);
            };
            physics_step_detail::w(state_.memory, observe, site, address, 4, value);
        } else {
            physics_step_detail::w(state_.memory, {}, site, address, 4, value);
            flags_ = committed;
        }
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
    void call_virtual(Dispatch &dispatch, std::uint32_t site, std::uint32_t resume,
                      std::uint32_t slot_address) {
        const auto target = load(site, slot_address);
        native_two_bone_solve::push_word(state_, site, resume);
        dispatch(state_, target, site);
    }

    template<class Clock>
    void timestamp(Clock &clock) {
        state_.set(eax, load(0x8dd30u, 0x51d048u, 1), 1, 0);
        push(0x8dd35u, gp_[ebx]);
        push(0x8dd36u, gp_[ebp]);
        gp_[ebp] = load(0x8dd37u, local(0xcu));
        at(0x8dd3bu);
        state_.set(ebx, flags_.logic(0, 1), 1, 0);
        at(0x8dd3du);
        flags_.logic(gp_[eax], 1);
        push(0x8dd3fu, gp_[edi]);
        store(0x8dd40u, gp_[esi], 1u);
        at(0x8dd46u);
        if (flags_.zf) {
            push(0x8dd4fu, 0x8dd54u);
            clock(state_);
        } else {
            gp_[eax] = load(0x8dd48u, 0x51d04cu);
            at(0x8dd4du);
        }
        store(0x8dd54u, gp_[esi] + 8u, gp_[eax]);
    }

    void admit_channel() {
        at(0x8dd60u);
        gp_[ecx] = gp_[edx];
        at(0x8dd62u);
        gp_[eax] = 1u;
        at(0x8dd67u);
        gp_[eax] = flags_.shift(gp_[eax], gp_[ecx] & 0xffu, 4);
        const auto requested = load(0x8dd69u, local(0x14u));
        flags_.logic(requested & gp_[eax], 4);
        at(0x8dd6du);
        if (flags_.zf)
            return;
        gp_[eax] = load(0x8dd6fu, gp_[edi]);
        at(0x8dd71u);
        flags_.logic(gp_[eax], 4);
        at(0x8dd73u);
        if (flags_.zf)
            return;
        gp_[ecx] = load(0x8dd75u, gp_[eax] + 0xcu);
        at(0x8dd78u);
        gp_[ebx] = 1u;
        at(0x8dd7du);
        gp_[ebx] = flags_.shift(gp_[ebx], gp_[ecx] & 0xffu, 4);
        update(0x8dd7fu, gp_[esi] + 0x20u, [&](auto &flags, auto previous) {
            return flags.logic(previous | gp_[ebx], 4);
        });
        update(0x8dd82u, gp_[eax] + 0x20u, [](auto &flags, auto previous) {
            return flags.increment(previous, 4, false);
        });
        at(0x8dd85u);
        state_.set(ebx, 1u, 1, 0);
    }

    bool queue_for_recipients() {
        at(0x8dd57u);
        gp_[edx] = flags_.logic(0, 4);
        at(0x8dd59u);
        gp_[edi] = gp_[ebp] + 0xcu;
        at(0x8dd5cu);
        do {
            admit_channel();
            at(0x8dd87u);
            gp_[edx] = flags_.increment(gp_[edx], 4, false);
            at(0x8dd88u);
            gp_[edi] = flags_.plus(gp_[edi], 4u, 4);
            at(0x8dd8bu);
            flags_.minus(gp_[edx], 15u, 4);
            at(0x8dd8eu);
        } while (flags_.sf != flags_.of);
        at(0x8dd90u);
        flags_.logic(gp_[ebx], 1);
        at(0x8dd92u);
        return !flags_.zf;
    }

    void unlink_pending_record() {
        gp_[ecx] = load(0x8dda1u, gp_[ebp] + 0x4cu);
        at(0x8dda4u);
        flags_.logic(gp_[ecx], 4);
        at(0x8dda6u);
        gp_[eax] = gp_[ebp] + 0x4cu;
        at(0x8dda9u);
        if (!flags_.zf) {
            at(0x8ddabu);
            for (;;) {
                gp_[ecx] = load(0x8ddb0u, gp_[eax]);
                at(0x8ddb2u);
                flags_.minus(gp_[ecx], gp_[esi], 4);
                at(0x8ddb4u);
                if (flags_.zf) {
                    gp_[ecx] = load(0x8ddc0u, gp_[esi] + 0x28u);
                    store(0x8ddc3u, gp_[eax], gp_[ecx]);
                    break;
                }
                at(0x8ddb6u);
                gp_[eax] = gp_[ecx] + 0x28u;
                const auto next = load(0x8ddb9u, gp_[eax]);
                flags_.minus(next, 0, 4);
                at(0x8ddbcu);
                if (flags_.zf) {
                    at(0x8ddbeu);
                    break;
                }
            }
        }
        update(0x8ddc5u, gp_[ebp] + 0x48u, [](auto &flags, auto previous) {
            return flags.increment(previous, 4, true);
        });
    }

    template<class Dispatch>
    void release_payload(Dispatch &dispatch) {
        gp_[edx] = load(0x8ddd2u, allocator_global);
        gp_[ecx] = load(0x8ddd8u, gp_[edx]);
        gp_[eax] = load(0x8dddau, gp_[ecx]);
        at(0x8dddcu);
        gp_[edx] = local(0x10u);
        push(0x8dde0u, gp_[edx]);
        push(0x8dde1u, gp_[edi]);
        call_virtual(dispatch, 0x8dde2u, 0x8dde5u, gp_[eax] + 4u);
        at(0x8dde5u);
        flags_.logic(gp_[eax], 1);
        at(0x8dde7u);
        if (flags_.zf)
            store(0x8dde9u, local(0x10u), gp_[ebp]);

        gp_[eax] = load(0x8ddedu, allocator_global);
        gp_[ecx] = load(0x8ddf2u, gp_[eax]);
        push(0x8ddf4u, gp_[ebp]);
        at(0x8ddf5u);
        gp_[ebx] = gp_[eax];
        gp_[eax] = load(0x8ddf7u, gp_[ecx]);
        push(0x8ddf9u, gp_[edi]);
        call_virtual(dispatch, 0x8ddfau, 0x8ddfcu, gp_[eax]);
        at(0x8ddfcu);
        flags_.logic(gp_[edi], 4);
        at(0x8ddfeu);
        if (!flags_.zf)
            update(0x8de00u, gp_[ebx] + 4u, [](auto &flags, auto previous) {
                return flags.increment(previous, 4, true);
            });
    }

    template<class Dispatch>
    void release_record(Dispatch &dispatch) {
        gp_[ecx] = load(0x8de03u, allocator_global);
        gp_[ecx] = load(0x8de09u, gp_[ecx]);
        gp_[edx] = load(0x8de0bu, gp_[ecx]);
        at(0x8de0du);
        gp_[eax] = local(0x14u);
        push(0x8de11u, gp_[eax]);
        push(0x8de12u, gp_[esi]);
        call_virtual(dispatch, 0x8de13u, 0x8de16u, gp_[edx] + 4u);
        at(0x8de16u);
        flags_.logic(gp_[eax], 1);
        at(0x8de18u);
        if (flags_.zf)
            store(0x8de1au, local(0x14u), gp_[ebp]);

        gp_[edi] = load(0x8de1eu, allocator_global);
        gp_[ecx] = load(0x8de24u, gp_[edi]);
        gp_[edx] = load(0x8de26u, gp_[ecx]);
        push(0x8de28u, gp_[ebp]);
        push(0x8de29u, gp_[esi]);
        call_virtual(dispatch, 0x8de2au, 0x8de2cu, gp_[edx]);
        update(0x8de2cu, gp_[edi] + 4u, [](auto &flags, auto previous) {
            return flags.increment(previous, 4, true);
        });
    }

    template<class Dispatch>
    void discard(Dispatch &dispatch) {
        gp_[ecx] = load(0x8dd98u, gp_[ebp] + 4u);
        gp_[edx] = load(0x8dd9bu, gp_[ecx]);
        push(0x8dd9du, gp_[esi]);
        call_virtual(dispatch, 0x8dd9eu, 0x8dda1u, gp_[edx] + 0xcu);
        unlink_pending_record();
        gp_[edi] = load(0x8ddc8u, gp_[esi] + 0x18u);
        at(0x8ddcbu);
        gp_[ebp] = flags_.logic(0xffffffffu, 4);
        at(0x8ddceu);
        flags_.logic(gp_[edi], 4);
        at(0x8ddd0u);
        if (!flags_.zf)
            release_payload(dispatch);
        release_record(dispatch);
    }

public:
    explicit EventPublication(State &state) : state_(state) {}

    template<class Clock, class Dispatch>
    void run(Clock clock, Dispatch dispatch) {
        timestamp(clock);
        if (!queue_for_recipients())
            discard(dispatch);
        pop(0x8de2fu, edi);
        pop(0x8de30u, ebp);
        pop(0x8de31u, ebx);
        at(0x8de32u);
        (void)state_.pop();
        gp_[esp] += 8u;
    }
};

} // namespace halo2::native_game_event_publication_detail
