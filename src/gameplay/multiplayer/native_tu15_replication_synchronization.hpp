#pragma once

#include "gameplay/multiplayer/native_tu15_replication_lock_abi.hpp"

namespace halo2::native_replication_synchronization_detail {

using namespace native_object_tick_detail::boundary;

template<class State>
class ReplicationSynchronization {
    State &state_;
    decltype(State::gp) &gp_ = state_.gp;
    decltype(State::flags) &flags_ = state_.flags;

    void at(std::uint32_t site) { state_.instruction_literal(site); }
    std::uint32_t stack(unsigned offset) const { return gp_[esp] + offset; }

    std::uint32_t load(std::uint32_t site, std::uint32_t address) {
        at(site);
        return physics_step_detail::r(state_.memory, address);
    }

    void store(std::uint32_t site, std::uint32_t address, std::uint32_t value) {
        at(site);
        physics_step_detail::w(state_.memory, state_.observe, site, address, 4u, value);
    }

    void push(std::uint32_t site, std::uint32_t value) {
        at(site);
        native_two_bone_solve::push_word(state_, site, value);
    }

    void pop(std::uint32_t site, unsigned reg) {
        at(site);
        gp_[reg] = state_.pop();
    }

    void leave(std::uint32_t site, unsigned arguments = 0) {
        at(site);
        (void)state_.pop();
        gp_[esp] += arguments;
    }

    bool positive() const { return !flags_.zf && flags_.sf == flags_.of; }
    bool negative() const { return flags_.sf != flags_.of; }

    void exchange_add(std::uint32_t exchange, std::uint32_t adjust, bool decrement) {
        native_replication_lock_detail::exchange_add(state_, exchange);
        at(adjust);
        gp_[eax] = flags_.increment(gp_[eax], 4, decrement);
    }

    void mark_option(std::uint32_t site, std::uint32_t value) {
        at(site);
        gp_[eax] = value;
    }

    bool try_class_lock(bool registered) {
        const auto first = registered ? 0x33504fu : 0x33507au;
        const auto address_reg = registered ? ecx : eax;
        at(first);
        gp_[address_reg] = gp_[esi] + 0xcu;
        store(first + 3u, stack(0xcu), gp_[address_reg]);
        gp_[ecx] = load(first + 7u, stack(0xcu));
        at(first + 0xbu);
        gp_[edx] = 1u;
        mark_option(first + 0x10u, 0);
        native_replication_lock_detail::exchange_lock_word<true>(state_, first + 0x15u);
        at(first + 0x19u);
        flags_.logic(gp_[eax], 4);
        at(first + 0x1bu);
        return flags_.zf;
    }

    bool has_class_semaphore(auto &dispatch) {
        gp_[eax] = load(0x335028u, gp_[esi] + 8u);
        at(0x33502bu);
        flags_.logic(gp_[eax], 4);
        at(0x33502du);
        if (!flags_.zf)
            return true;
        at(0x33502fu);
        gp_[ecx] = gp_[esi];
        push(0x335031u, 0x335036u);
        dispatch(state_, 0x334fa0u, 0x335031u);
        at(0x335036u);
        flags_.logic(gp_[eax], 1);
        at(0x335038u);
        return !flags_.zf;
    }

    void unregister_class_waiter() {
        at(0x3350a5u);
        gp_[esi] = flags_.plus(gp_[esi], 0x10u, 4);
        store(0x3350a8u, stack(0xcu), gp_[esi]);
        gp_[ecx] = load(0x3350acu, stack(0xcu));
        mark_option(0x3350b0u, 0xffffffffu);
        exchange_add(0x3350b5u, 0x3350b9u, true);
        pop(0x3350bau, edi);
        at(0x3350bbu);
        state_.set(eax, 1u, 1, 0);
        pop(0x3350bdu, esi);
        leave(0x3350beu, 4u);
    }

    void leave_class_wake(std::uint32_t first) {
        pop(first, esi);
        at(first + 1u);
        gp_[esp] = flags_.plus(gp_[esp], 8u, 4);
        leave(first + 4u);
    }

    void leave_pool_wake(std::uint32_t first) {
        pop(first, esi);
        pop(first + 1u, ebx);
        at(first + 2u);
        gp_[esp] = flags_.plus(gp_[esp], 0xcu, 4);
        leave(first + 5u);
    }

    template<class Dispatch>
    void wake_pool_writer(Dispatch &dispatch) {
        at(0x33a0d4u);
        flags_.minus(gp_[esi], 1u, 4);
        at(0x33a0d7u);
        if (positive()) {
            at(0x33a0d9u);
            gp_[esi] = flags_.increment(gp_[esi], 4, true);
            store(0x33a0dau, stack(8u), gp_[esi]);
            store(0x33a0deu, stack(0xcu), gp_[ebx]);
            gp_[ecx] = load(0x33a0e2u, stack(0xcu));
            gp_[eax] = load(0x33a0e6u, stack(8u));
            native_replication_lock_detail::exchange_add(state_, 0x33a0eau);
            at(0x33a0eeu);
            gp_[esi] = 1u;
        }
        gp_[eax] = load(0x33a0f3u, gp_[edx] + 0x18u);
        push(0x33a0f6u, 0);
        push(0x33a0f8u, gp_[esi]);
        push(0x33a0f9u, gp_[eax]);
        push(0x33a0fau, 0x33a0ffu);
        dispatch(state_, 0x2e02c4u, 0x33a0fau);
        at(0x33a0ffu);
        flags_.logic(gp_[eax], 4);
        at(0x33a101u);
        if (flags_.zf) {
            push(0x33a107u, 1u);
            push(0x33a109u, 0x420ec4u);
            push(0x33a10eu, 0x33a113u);
            dispatch(state_, 0x334f40u, 0x33a10eu);
            at(0x33a113u);
            gp_[esp] = flags_.plus(gp_[esp], 8u, 4);
            leave_pool_wake(0x33a116u);
        } else {
            leave_pool_wake(0x33a19fu);
        }
    }

    template<class Dispatch>
    void wake_pool_reader(Dispatch &dispatch) {
        at(0x33a138u);
        flags_.minus(gp_[eax], 1u, 4);
        at(0x33a13bu);
        if (positive()) {
            at(0x33a13du);
            gp_[eax] = flags_.increment(gp_[eax], 4, true);
            store(0x33a13eu, stack(0x10u), gp_[eax]);
            store(0x33a142u, stack(0xcu), gp_[edi]);
            gp_[ecx] = load(0x33a146u, stack(0xcu));
            gp_[eax] = load(0x33a14au, stack(0x10u));
            native_replication_lock_detail::exchange_add(state_, 0x33a14eu);
            mark_option(0x33a152u, 1u);
        }
        gp_[ecx] = load(0x33a157u, gp_[edx] + 0x10u);
        push(0x33a15au, 0);
        push(0x33a15cu, gp_[eax]);
        push(0x33a15du, gp_[ecx]);
        push(0x33a15eu, 0x33a163u);
        dispatch(state_, 0x2e02c4u, 0x33a15eu);
        at(0x33a163u);
        flags_.logic(gp_[eax], 4);
        at(0x33a165u);
        if (flags_.zf) {
            push(0x33a167u, 1u);
            push(0x33a169u, 0x420e98u);
            push(0x33a16eu, 0x33a173u);
            dispatch(state_, 0x334f40u, 0x33a16eu);
            at(0x33a173u);
            gp_[esp] = flags_.plus(gp_[esp], 8u, 4);
            at(0x33a176u);
        }
    }

    void leave_pool_wait(bool admitted) {
        const auto first = admitted ? 0x33a3e7u : 0x33a3b9u;
        pop(first, edi);
        pop(first + 1u, esi);
        pop(first + 2u, ebp);
        at(first + 3u);
        state_.set(eax, admitted ? 1u : flags_.logic(0, 1), 1, 0);
        pop(first + 5u, ebx);
        leave(first + 6u, 4u);
    }

    void leave_pool_writer(bool admitted) {
        const auto first = admitted ? 0x33a30fu : 0x33a32eu;
        pop(first, edi);
        pop(first + 1u, esi);
        pop(first + 2u, ebp);
        at(first + 3u);
        state_.set(eax, admitted ? 1u : flags_.logic(0, 1), 1, 0);
        pop(first + 5u, ebx);
        pop(first + 6u, ecx);
        leave(first + 7u, 4u);
    }

    void adjust_pool_writer_counter(std::uint32_t first, std::uint32_t counter, bool decrement) {
        store(first, stack(0x10u), counter);
        gp_[ecx] = load(first + 4u, stack(0x10u));
        mark_option(first + 8u, decrement ? 0xffffffffu : 1u);
        exchange_add(first + 0xdu, first + 0x11u, decrement);
    }

    template<class Dispatch>
    bool wait_on_pool_writer_semaphore(Dispatch &dispatch) {
        at(0x33a293u);
        gp_[eax] = gp_[esi] + 0x1cu;
        at(0x33a296u);
        gp_[edi] = gp_[esi] + 0x18u;
        store(0x33a299u, stack(0x10u), gp_[eax]);
        flags_.minus(load(0x33a29du, gp_[edi]), 0, 4);
        at(0x33a2a0u);
        if (flags_.zf) {
            push(0x33a2a2u, gp_[edi]);
            at(0x33a2a3u);
            gp_[ecx] = gp_[esi];
            push(0x33a2a5u, 0x33a2aau);
            dispatch(state_, 0x33a030u, 0x33a2a5u);
            at(0x33a2aau);
            flags_.logic(gp_[eax], 1);
            at(0x33a2acu);
            if (flags_.zf)
                return true;
        }

        gp_[ecx] = load(0x33a2aeu, stack(0x10u));
        mark_option(0x33a2b2u, 1u);
        exchange_add(0x33a2b7u, 0x33a2bbu, false);
        flags_.minus(load(0x33a2bcu, gp_[ebx]), 0, 4);
        at(0x33a2bfu);
        if (!positive()) {
            gp_[ecx] = load(0x33a2d4u, stack(0x10u));
            mark_option(0x33a2d8u, 0xffffffffu);
            exchange_add(0x33a2ddu, 0x33a2e1u, true);
            return true;
        }

        gp_[ecx] = load(0x33a2c1u, stack(0x18u));
        gp_[edx] = load(0x33a2c5u, gp_[edi]);
        push(0x33a2c7u, gp_[ecx]);
        push(0x33a2c8u, gp_[edx]);
        push(0x33a2c9u, 0x33a2ceu);
        dispatch(state_, 0x2e0478u, 0x33a2c9u);
        at(0x33a2ceu);
        flags_.logic(gp_[eax], 4);
        at(0x33a2d0u);
        if (!flags_.zf)
            return false;
        at(0x33a2d2u);
        return true;
    }

    bool pool_reader_must_wait() {
        gp_[eax] = load(0x33a350u, gp_[esi] + 8u);
        at(0x33a353u);
        flags_.logic(gp_[eax], 4);
        at(0x33a355u);
        if (positive())
            return true;
        gp_[eax] = load(0x33a357u, gp_[esi] + 0xcu);
        const auto limit = load(0x33a35au, gp_[esi] + 4u);
        flags_.minus(gp_[eax], limit, 4);
        at(0x33a35du);
        return positive();
    }

    template<class Dispatch>
    bool wait_on_pool_semaphore(Dispatch &dispatch) {
        gp_[eax] = load(0x33a37cu, gp_[esi] + 0x10u);
        at(0x33a37fu);
        flags_.logic(gp_[eax], 4);
        at(0x33a381u);
        gp_[edi] = gp_[esi] + 0x10u;
        at(0x33a384u);
        gp_[ecx] = gp_[esi] + 0x14u;
        store(0x33a387u, stack(0x14u), gp_[ecx]);
        at(0x33a38bu);
        if (flags_.zf) {
            push(0x33a38du, gp_[edi]);
            at(0x33a38eu);
            gp_[ecx] = gp_[esi];
            push(0x33a390u, 0x33a395u);
            dispatch(state_, 0x33a030u, 0x33a390u);
            at(0x33a395u);
            flags_.logic(gp_[eax], 1);
            at(0x33a397u);
            if (flags_.zf)
                return true;
        }
        gp_[ecx] = load(0x33a399u, stack(0x14u));
        mark_option(0x33a39du, 1u);
        exchange_add(0x33a3a2u, 0x33a3a6u, false);
        const auto active = load(0x33a3a7u, gp_[ebx]);
        flags_.minus(active, 0, 4);
        at(0x33a3aau);
        if (!positive()) {
            gp_[ecx] = load(0x33a3c2u, stack(0x14u));
            mark_option(0x33a3c6u, 0xffffffffu);
            exchange_add(0x33a3cbu, 0x33a3cfu, true);
            return true;
        }
        gp_[edx] = load(0x33a3acu, gp_[edi]);
        push(0x33a3aeu, gp_[ebp]);
        push(0x33a3afu, gp_[edx]);
        push(0x33a3b0u, 0x33a3b5u);
        dispatch(state_, 0x2e0478u, 0x33a3b0u);
        at(0x33a3b5u);
        flags_.logic(gp_[eax], 4);
        at(0x33a3b7u);
        return flags_.zf;
    }

public:
    explicit ReplicationSynchronization(State &state) : state_(state) {}

    // 335020 rechecks the class lock before waiting on its semaphore.
    template<class Dispatch>
    void wait_class(Dispatch &&dispatch) {
        push(0x335020u, gp_[esi]);
        push(0x335021u, gp_[edi]);
        gp_[edi] = load(0x335022u, stack(0xcu));
        at(0x335026u);
        gp_[esi] = gp_[ecx];
        do {
            if (has_class_semaphore(dispatch)) {
                at(0x33503au);
                gp_[eax] = gp_[esi] + 0x10u;
                store(0x33503du, stack(0xcu), gp_[eax]);
                gp_[ecx] = load(0x335041u, stack(0xcu));
                mark_option(0x335045u, 1u);
                exchange_add(0x33504au, 0x33504eu, false);
                if (try_class_lock(true)) {
                    unregister_class_waiter();
                    return;
                }
                gp_[edx] = load(0x33506cu, gp_[esi] + 8u);
                push(0x33506fu, gp_[edi]);
                push(0x335070u, gp_[edx]);
                push(0x335071u, 0x335076u);
                dispatch(state_, 0x2e0478u, 0x335071u);
                at(0x335076u);
                flags_.logic(gp_[eax], 4);
                at(0x335078u);
                if (!flags_.zf) {
                    pop(0x33509eu, edi);
                    at(0x33509fu);
                    state_.set(eax, flags_.logic(0, 1), 1, 0);
                    pop(0x3350a1u, esi);
                    leave(0x3350a2u, 4u);
                    return;
                }
            }
        } while (!try_class_lock(false));
        pop(0x335097u, edi);
        at(0x335098u);
        state_.set(eax, 1u, 1, 0);
        pop(0x33509au, esi);
        leave(0x33509bu, 4u);
    }

    // 3350D0 transfers one registered class waiter to the semaphore.
    template<class Dispatch>
    void wake_class(Dispatch &&dispatch) {
        at(0x3350d0u);
        gp_[esp] = flags_.minus(gp_[esp], 8u, 4);
        push(0x3350d3u, gp_[esi]);
        at(0x3350d4u);
        gp_[esi] = gp_[ecx];
        at(0x3350d6u);
        gp_[edx] = gp_[esi] + 0x10u;
        store(0x3350d9u, stack(4u), gp_[edx]);
        gp_[ecx] = load(0x3350ddu, stack(4u));
        mark_option(0x3350e1u, 0);
        native_replication_lock_detail::exchange_lock_word<false>(state_, 0x3350e6u);
        at(0x3350e9u);
        flags_.logic(gp_[eax], 4);
        store(0x3350ebu, stack(8u), gp_[eax]);
        at(0x3350efu);
        if (!positive()) {
            at(0x335134u);
            if (negative()) {
                store(0x335136u, stack(4u), gp_[edx]);
                gp_[ecx] = load(0x33513au, stack(4u));
                gp_[eax] = load(0x33513eu, stack(8u));
                native_replication_lock_detail::exchange_add(state_, 0x335142u);
            }
            leave_class_wake(0x335146u);
            return;
        }
        at(0x3350f1u);
        flags_.minus(gp_[eax], 1u, 4);
        at(0x3350f4u);
        if (positive()) {
            at(0x3350f6u);
            gp_[eax] = flags_.increment(gp_[eax], 4, true);
            store(0x3350f7u, stack(4u), gp_[eax]);
            store(0x3350fbu, stack(8u), gp_[edx]);
            gp_[ecx] = load(0x3350ffu, stack(8u));
            gp_[eax] = load(0x335103u, stack(4u));
            native_replication_lock_detail::exchange_add(state_, 0x335107u);
            mark_option(0x33510bu, 1u);
        }
        push(0x335110u, 0);
        push(0x335112u, gp_[eax]);
        gp_[eax] = load(0x335113u, gp_[esi] + 8u);
        push(0x335116u, gp_[eax]);
        push(0x335117u, 0x33511cu);
        dispatch(state_, 0x2e02c4u, 0x335117u);
        at(0x33511cu);
        flags_.logic(gp_[eax], 4);
        at(0x33511eu);
        if (flags_.zf) {
            push(0x335120u, 1u);
            push(0x335122u, 0x420884u);
            push(0x335127u, 0x33512cu);
            dispatch(state_, 0x334f40u, 0x335127u);
            at(0x33512cu);
            gp_[esp] = flags_.plus(gp_[esp], 8u, 4);
            leave_class_wake(0x33512fu);
        } else {
            leave_class_wake(0x335146u);
        }
    }

    // 33A240 backs out both claimed counts before waiting for exclusive ownership.
    template<class Dispatch>
    void wait_pool_writer(Dispatch &&dispatch) {
        push(0x33a240u, gp_[ecx]);
        push(0x33a241u, gp_[ebx]);
        push(0x33a242u, gp_[ebp]);
        push(0x33a243u, gp_[esi]);
        at(0x33a244u);
        gp_[esi] = gp_[ecx];
        gp_[eax] = load(0x33a246u, gp_[esi] + 0xcu);
        at(0x33a249u);
        flags_.minus(gp_[eax], 1u, 4);
        at(0x33a24cu);
        gp_[ebx] = gp_[esi] + 0xcu;
        push(0x33a24fu, gp_[edi]);
        at(0x33a250u);
        if (!flags_.zf) {
            at(0x33a256u);
            do {
                adjust_pool_writer_counter(0x33a260u, gp_[ebx], true);
                gp_[eax] = load(0x33a272u, stack(0x18u));
                at(0x33a276u);
                flags_.logic(gp_[eax], 4);
                at(0x33a278u);
                if (flags_.zf) {
                    at(0x33a319u);
                    gp_[esi] = flags_.plus(gp_[esi], 8u, 4);
                    store(0x33a31cu, stack(0x18u), gp_[esi]);
                    gp_[ecx] = load(0x33a320u, stack(0x18u));
                    mark_option(0x33a324u, 0xffffffffu);
                    exchange_add(0x33a329u, 0x33a32du, true);
                    leave_pool_writer(false);
                    return;
                }
                at(0x33a27eu);
                gp_[ebp] = gp_[esi] + 8u;
                adjust_pool_writer_counter(0x33a281u, gp_[ebp], true);
                if (!wait_on_pool_writer_semaphore(dispatch)) {
                    leave_pool_writer(false);
                    return;
                }
                adjust_pool_writer_counter(0x33a2e2u, gp_[ebp], false);
                adjust_pool_writer_counter(0x33a2f4u, gp_[ebx], false);
                flags_.minus(load(0x33a306u, gp_[ebx]), 1u, 4);
                at(0x33a309u);
            } while (!flags_.zf);
        }
        leave_pool_writer(true);
    }

    // 33A340 backs out of the pool reader count while waiting for an opening.
    template<class Dispatch>
    void wait_pool_reader(Dispatch &&dispatch) {
        push(0x33a340u, gp_[ebx]);
        push(0x33a341u, gp_[ebp]);
        gp_[ebp] = load(0x33a342u, stack(0xcu));
        push(0x33a346u, gp_[esi]);
        push(0x33a347u, gp_[edi]);
        at(0x33a348u);
        gp_[esi] = gp_[ecx];
        at(0x33a34au);
        while (pool_reader_must_wait()) {
            at(0x33a363u);
            gp_[ebx] = gp_[esi] + 0xcu;
            store(0x33a366u, stack(0x14u), gp_[ebx]);
            gp_[ecx] = load(0x33a36au, stack(0x14u));
            mark_option(0x33a36eu, 0xffffffffu);
            exchange_add(0x33a373u, 0x33a377u, true);
            at(0x33a378u);
            flags_.logic(gp_[ebp], 4);
            at(0x33a37au);
            if (flags_.zf || !wait_on_pool_semaphore(dispatch)) {
                leave_pool_wait(false);
                return;
            }
            store(0x33a3d0u, stack(0x14u), gp_[ebx]);
            gp_[ecx] = load(0x33a3d4u, stack(0x14u));
            mark_option(0x33a3d8u, 1u);
            exchange_add(0x33a3ddu, 0x33a3e1u, false);
            at(0x33a3e2u);
        }
        leave_pool_wait(true);
    }

    // 33A0B0 signals one waiter, prioritizing its writer semaphore.
    template<class Dispatch>
    void wake_pool(Dispatch &&dispatch) {
        at(0x33a0b0u);
        gp_[esp] = flags_.minus(gp_[esp], 0xcu, 4);
        push(0x33a0b3u, gp_[ebx]);
        at(0x33a0b4u);
        gp_[edx] = gp_[ecx];
        at(0x33a0b6u);
        gp_[ebx] = gp_[edx] + 0x1cu;
        push(0x33a0b9u, gp_[esi]);
        store(0x33a0bau, stack(8u), gp_[ebx]);
        gp_[ecx] = load(0x33a0beu, stack(8u));
        mark_option(0x33a0c2u, 0);
        native_replication_lock_detail::exchange_lock_word<false>(state_, 0x33a0c7u);
        at(0x33a0cau);
        gp_[esi] = gp_[eax];
        at(0x33a0ccu);
        flags_.logic(gp_[esi], 4);
        store(0x33a0ceu, stack(0x10u), gp_[esi]);
        at(0x33a0d2u);
        if (positive()) {
            wake_pool_writer(dispatch);
            return;
        }
        push(0x33a11cu, gp_[edi]);
        at(0x33a11du);
        gp_[edi] = gp_[edx] + 0x14u;
        store(0x33a120u, stack(0x10u), gp_[edi]);
        gp_[ecx] = load(0x33a124u, stack(0x10u));
        mark_option(0x33a128u, 0);
        native_replication_lock_detail::exchange_lock_word<false>(state_, 0x33a12du);
        at(0x33a130u);
        flags_.logic(gp_[eax], 4);
        store(0x33a132u, stack(0x10u), gp_[eax]);
        at(0x33a136u);
        if (positive()) {
            wake_pool_reader(dispatch);
        } else {
            at(0x33a178u);
            if (negative()) {
                store(0x33a17au, stack(0xcu), gp_[edi]);
                gp_[ecx] = load(0x33a17eu, stack(0xcu));
                gp_[eax] = load(0x33a182u, stack(0x10u));
                native_replication_lock_detail::exchange_add(state_, 0x33a186u);
            }
        }
        at(0x33a18au);
        flags_.logic(gp_[esi], 4);
        pop(0x33a18cu, edi);
        at(0x33a18du);
        if (negative()) {
            store(0x33a18fu, stack(0xcu), gp_[ebx]);
            gp_[ecx] = load(0x33a193u, stack(0xcu));
            gp_[eax] = load(0x33a197u, stack(0x10u));
            native_replication_lock_detail::exchange_add(state_, 0x33a19bu);
        }
        leave_pool_wake(0x33a19fu);
    }
};

} // namespace halo2::native_replication_synchronization_detail
