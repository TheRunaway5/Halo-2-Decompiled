#pragma once

#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_replication_entity_detail {

// The replication frames preserve the private register contract in addition
// to the stores shared with the typed object-deletion notification owner.
template<class State>
class Publication {
    State &state_;
    decltype(State::gp) &gp_ = state_.gp;
    decltype(State::flags) &flags_ = state_.flags;

    static constexpr unsigned eax = 0, ecx = 1, edx = 2, ebx = 3, esp = 4,
                              ebp = 5, esi = 6, edi = 7;
    static constexpr std::uint32_t none = 0xffffffffu, slots = 0x44u;
    static constexpr std::uint32_t notification_state = 0x2cu, notification_next = 0x2eu;
    static constexpr std::uint32_t pending_head = 0x5024u, creating_count = 0x502cu,
                              update_count = 0x5034u, retirement_count = 0x503cu;

    void at(std::uint32_t site) {
        if (state_.services.instruction)
            state_.services.instruction(site);
    }

    std::uint32_t load(std::uint32_t site, std::uint32_t address, unsigned bytes = 4) {
        at(site);
        return physics_step_detail::r(state_.memory, address, bytes);
    }

    void store(std::uint32_t site, std::uint32_t address, std::uint32_t value, unsigned bytes = 4) {
        at(site);
        physics_step_detail::w(state_.memory, state_.observe, site, address, bytes, value);
    }

    template<class Action>
    void update(std::uint32_t site, std::uint32_t address, unsigned bytes, Action action) {
        const auto previous = load(site, address, bytes);
        auto committed = flags_;
        const auto value = action(committed, previous);
        if (state_.observe) {
            const SourcePhysicsContactRecordObserver observed = [&](const auto &record) {
                flags_ = committed;
                state_.observe(record);
            };
            physics_step_detail::w(state_.memory, observed, site, address, bytes, value);
        } else {
            physics_step_detail::w(state_.memory, {}, site, address, bytes, value);
            flags_ = committed;
        }
    }

    void adjust(std::uint32_t site, std::uint32_t field, bool decrement) {
        update(site, gp_[eax] + field, 4, [&](auto &flags, auto value) {
            return flags.increment(value, 4, decrement);
        });
    }

    void push(std::uint32_t site, std::uint32_t value) {
        at(site);
        state_.push(site, value);
    }

    void pop(std::uint32_t site, unsigned reg) {
        at(site);
        gp_[reg] = state_.pop();
    }

    void ret(std::uint32_t site, unsigned arguments = 0) {
        at(site);
        state_.pop();
        gp_[esp] += arguments;
    }

    static std::uint32_t signed_word(std::uint32_t value) {
        return std::uint32_t(std::bit_cast<std::int16_t>(std::uint16_t(value)));
    }

    // These two copies differ only in the direction of each count adjustment.
    void adjust_retiring_counts(std::uint32_t first, bool decrement) {
        gp_[ecx] = load(first, gp_[eax] + 0xcu);
        at(first + 3u);
        gp_[ebp] = 1u;
        at(first + 8u);
        gp_[ebp] = flags_.shift(gp_[ebp], gp_[ecx] & 0xffu, 4);
        gp_[ecx] = load(first + 10u, gp_[edi] + 2u, 2);
        at(first + 14u);
        flags_.logic(gp_[ecx] & gp_[ebp], 4);
        at(first + 16u);
        if (!flags_.zf) {
            adjust(first + 18u, retirement_count, decrement);
            at(first + 24u);
            return;
        }
        at(first + 26u);
        gp_[ecx] = gp_[edx] * 5u + 10u;
        flags_.minus(load(first + 30u, gp_[eax] + gp_[ecx] * 4u), 0, 4);
        at(first + 34u);
        if (!flags_.zf) {
            adjust(first + 36u, update_count, decrement);
            if (!decrement)
                at(first + 42u);
        }
    }

    void install_notification_state() {
        flags_.minus(load(0xa374bu, gp_[esi] + notification_state, 2), 0, 2);
        at(0xa3750u);
        if (flags_.zf) {
            at(0xa3752u);
            gp_[ecx] = gp_[edx] * 5u + 10u;
            store(0xa3756u, gp_[esi] + 0x24u, gp_[ebx]);
            store(0xa3759u, gp_[eax] + gp_[ecx] * 4u, 0);
            store(0xa3760u, gp_[esi] + 0x30u, 0);
            state_.set(ecx, load(0xa3767u, gp_[eax] + pending_head, 2), 2, 0);
            store(0xa376eu, gp_[esi] + notification_next, gp_[ecx], 2);
            store(0xa3772u, gp_[eax] + pending_head, gp_[edx]);
        }
        state_.set(edx, load(0xa3778u, gp_[esp] + 0x14u, 2), 2, 0);
        store(0xa377du, gp_[esi] + notification_state, gp_[edx], 2);
    }

    void clear_notification_and_return(std::uint32_t first) {
        state_.set(edx, load(first, gp_[esp] + 0x14u, 2), 2, 0);
        pop(first + 5u, edi);
        store(first + 6u, gp_[esi] + notification_next, gp_[ebx], 2);
        store(first + 10u, gp_[esi] + 0x34u, 0, 2);
        store(first + 16u, gp_[esi] + notification_state, gp_[edx], 2);
        pop(first + 20u, esi);
        pop(first + 21u, ebp);
        pop(first + 22u, ebx);
        ret(first + 23u, 4);
    }

    void remove_notification() {
        at(0xa37bdu);
        gp_[ebx] = flags_.logic(none, 4);
        store(0xa37c0u, gp_[esi] + 0x24u, gp_[ebx]);
        flags_.minus(load(0xa37c3u, gp_[eax] + pending_head), gp_[edx], 4);
        at(0xa37c9u);
        if (flags_.zf) {
            gp_[edx] = signed_word(load(0xa37cbu, gp_[esi] + notification_next, 2));
            store(0xa37cfu, gp_[eax] + pending_head, gp_[edx]);
            clear_notification_and_return(0xa37d5u);
            return;
        }

        at(0xa37efu);
        gp_[ecx] = flags_.logic(0, 4);
        at(0xa37f1u);
        gp_[edi] = gp_[eax] + notification_next;
        do {
            gp_[ebp] = signed_word(load(0xa37f4u, gp_[edi], 2));
            at(0xa37f7u);
            flags_.minus(gp_[ebp], gp_[edx], 4);
            at(0xa37f9u);
            if (flags_.zf) {
                state_.set(edx, load(0xa3821u, gp_[esi] + notification_next, 2), 2, 0);
                at(0xa3825u);
                gp_[ecx] *= 5u;
                store(0xa3828u, gp_[eax] + gp_[ecx] * 4u + notification_next, gp_[edx], 2);
                clear_notification_and_return(0xa382du);
                return;
            }
            at(0xa37fbu);
            gp_[ecx] = flags_.increment(gp_[ecx], 4, false);
            at(0xa37fcu);
            gp_[edi] = flags_.plus(gp_[edi], 0x14u, 4);
            at(0xa37ffu);
            flags_.minus(gp_[ecx], 0x400u, 4);
            at(0xa3805u);
        } while (flags_.sf != flags_.of);
        clear_notification_and_return(0xa3807u);
    }

public:
    explicit Publication(State &state) : state_(state) {}

    // 8DAD0 creates a handle from the reserved row and marks each available
    // replica's notification before returning it to the authority caller.
    template<class Notify>
    void publish_handle(Notify notify) {
        const auto row = gp_[edx] + gp_[ecx] * 8u + slots;
        update(0x8dad0u, row, 1, [](auto &flags, auto value) {return flags.logic(value | 4u, 1);});
        gp_[eax] = load(0x8dad5u, gp_[edx] + gp_[ecx] * 8u + slots + 1u, 1);
        push(0x8dadau, gp_[ebx]);
        at(0x8dadbu);
        gp_[eax] = flags_.increment(gp_[eax], 4, false);
        at(0x8dadcu);
        gp_[eax] = flags_.logic(gp_[eax] & 0x8000000fu, 4);
        push(0x8dae1u, gp_[esi]);
        push(0x8dae2u, gp_[edi]);
        store(0x8dae3u, gp_[edx] + gp_[ecx] * 8u + slots + 4u, none);
        at(0x8daebu); // The zero-extended generation always takes JNS.
        at(0x8daf2u);
        gp_[esi] = gp_[eax] & 0xffu;
        at(0x8daf5u);
        gp_[esi] = flags_.shift(gp_[esi], 28, 4);
        store(0x8daf8u, gp_[edx] + gp_[ecx] * 8u + slots + 1u, gp_[eax], 1);
        at(0x8dafcu);
        gp_[esi] = flags_.logic(gp_[esi] | gp_[ecx], 4);
        at(0x8dafeu);
        gp_[edi] = gp_[edx] + 4u;
        at(0x8db01u);
        gp_[ebx] = 15u;
        do {
            gp_[eax] = load(0x8db06u, gp_[edi]);
            at(0x8db08u);
            flags_.logic(gp_[eax], 4);
            at(0x8db0au);
            if (!flags_.zf) {
                push(0x8db0cu, 1);
                at(0x8db0eu);
                gp_[ecx] = gp_[esi];
                push(0x8db10u, 0x8db15u);
                notify(state_);
            }
            at(0x8db15u);
            gp_[edi] = flags_.plus(gp_[edi], 4u, 4);
            at(0x8db18u);
            gp_[ebx] = flags_.increment(gp_[ebx], 4, true);
            at(0x8db19u);
        } while (!flags_.zf);
        pop(0x8db1bu, edi);
        at(0x8db1cu);
        gp_[eax] = gp_[esi];
        pop(0x8db1eu, esi);
        pop(0x8db1fu, ebx);
        ret(0x8db20u);
    }

    // A36D0 changes one replica's state and links or unlinks its pending row.
    void notify_replica() {
        push(0xa36d0u, gp_[ebx]);
        at(0xa36d1u);
        gp_[ebx] = gp_[ecx];
        at(0xa36d3u);
        gp_[edx] = gp_[ebx];
        push(0xa36d5u, gp_[ebp]);
        gp_[ebp] = load(0xa36d6u, gp_[esp] + 0xcu);
        at(0xa36dau);
        gp_[edx] = flags_.logic(gp_[edx] & 0x3ffu, 4);
        at(0xa36e0u);
        gp_[ecx] = gp_[edx] * 5u;
        push(0xa36e3u, gp_[esi]);
        at(0xa36e4u);
        gp_[esi] = gp_[eax] + gp_[ecx] * 4u;
        state_.set(ecx, load(0xa36e7u, gp_[esi] + notification_state, 2), 2, 0);
        push(0xa36ebu, gp_[edi]);
        at(0xa36ecu);
        gp_[edi] = signed_word(gp_[ecx]);
        at(0xa36efu);
        flags_.minus(gp_[ebp], gp_[edi], 4);
        at(0xa36f1u);
        if (!flags_.zf) {
            at(0xa36f7u);
            flags_.minus(gp_[ecx], 1u, 2);
            gp_[edi] = load(0xa36fbu, gp_[eax] + 0x14u);
            at(0xa36feu);
            gp_[edi] += gp_[edx] * 8u + slots;
            at(0xa3702u);
            if (flags_.zf) {
                adjust(0xa3704u, creating_count, true);
                at(0xa370au);
            } else {
                at(0xa370cu);
                flags_.minus(gp_[ecx], 3u, 2);
                at(0xa3710u);
                if (flags_.zf)
                    adjust_retiring_counts(0xa3712u, true);
            }

            gp_[ecx] = load(0xa373cu, gp_[esp] + 0x14u);
            at(0xa3740u);
            flags_.minus(gp_[ecx], 1u, 4);
            at(0xa3743u);
            if (flags_.zf) {
                adjust(0xa3745u, creating_count, false);
            } else {
                at(0xa3788u);
                flags_.minus(gp_[ecx], 3u, 4);
                at(0xa378bu);
                if (flags_.zf) {
                    adjust_retiring_counts(0xa378du, false);
                } else {
                    at(0xa37b9u);
                    flags_.logic(gp_[ecx], 4);
                    at(0xa37bbu);
                    if (flags_.zf) {
                        remove_notification();
                        return;
                    }
                }
            }
            install_notification_state();
        }
        pop(0xa3781u, edi);
        pop(0xa3782u, esi);
        pop(0xa3783u, ebp);
        pop(0xa3784u, ebx);
        ret(0xa3785u, 4);
    }
};

} // namespace halo2::native_replication_entity_detail
