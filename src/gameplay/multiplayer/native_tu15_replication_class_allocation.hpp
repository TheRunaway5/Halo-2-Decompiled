#pragma once

#include "gameplay/multiplayer/native_tu15_replication_slot_allocation.hpp"

#include <bit>

namespace halo2::native_replication_class_allocation_detail {

using namespace native_object_tick_detail::boundary;

template<class State>
class ClassAllocation {
    State &state_;
    decltype(State::gp) &gp_ = state_.gp;
    decltype(State::flags) &flags_ = state_.flags;
    std::uint32_t allocator_return_slot_{};

    void at(std::uint32_t site) { state_.instruction_literal(site); }
    std::uint32_t stack(unsigned offset) const { return gp_[esp] + offset; }

    std::uint32_t load(std::uint32_t site, std::uint32_t address, unsigned width = 4) {
        at(site);
        return physics_step_detail::r(state_.memory, address, width);
    }

    void store(std::uint32_t site, std::uint32_t address, std::uint32_t value, unsigned width = 4) {
        at(site);
        physics_step_detail::w(state_.memory, state_.observe, site, address, width, value);
    }

    void push(std::uint32_t site, std::uint32_t value) {
        at(site);
        native_two_bone_solve::push_word(state_, site, value);
    }

    void pop(std::uint32_t site, unsigned reg) {
        at(site);
        gp_[reg] = state_.pop();
    }

    void leave(std::uint32_t site, unsigned arguments) {
        at(site);
        (void)state_.pop();
        gp_[esp] += arguments;
    }

    bool greater() const { return !flags_.zf && flags_.sf == flags_.of; }

    bool admits_entity_class_lock() const {
        if (!allocator_return_slot_)
            return false;
        switch (physics_step_detail::r(state_.memory, allocator_return_slot_)) {
        case 0x8ededu: case 0x8ee07u: case 0x8ee85u: case 0x8ee9fu:
            return true;
        default:
            return false;
        }
    }

    bool foreign_policy(std::uint32_t site, unsigned policy_register) {
        state_.set(eax, load(site, gp_[policy_register] + 0x20u, 1), 1, 0);
        at(site + 3u);
        flags_.logic(gp_[eax], 1);
        at(site + 5u);
        if (flags_.zf)
            return false;
        native_replication_lock_detail::read_thread_id(state_, site + 7u, site + 12u);
        const auto owner = load(site + 12u, gp_[policy_register] + 4u);
        flags_.minus(gp_[eax], owner, 4);
        at(site + 15u);
        return !flags_.zf;
    }

    template<class Dispatch>
    void enter_class(std::uint32_t entry, Dispatch &dispatch) {
        push(entry, gp_[ecx]);
        push(entry + 1u, gp_[ebx]);
        push(entry + 2u, gp_[esi]);
        at(entry + 3u);
        gp_[esi] = gp_[ecx];
        push(entry + 5u, gp_[edi]);
        gp_[edi] = load(entry + 6u, gp_[esi] + 0x68u);
        if (!foreign_policy(entry + 9u, edi))
            return;
        at(entry + 0x1au);
        gp_[edi] = gp_[esi] + 0x74u;
        at(entry + 0x1du);
        gp_[eax] = gp_[edi] + 0xcu;
        store(entry + 0x20u, stack(0xcu), gp_[eax]);
        gp_[ecx] = load(entry + 0x24u, stack(0xcu));
        at(entry + 0x28u);
        gp_[edx] = 1u;
        at(entry + 0x2du);
        gp_[eax] = 0;
        if (!admits_entity_class_lock()) {
            at(entry + 0x32u);
            throw std::runtime_error("Replication class allocation requires the original class lock");
        }
        native_replication_lock_detail::exchange_lock_word<true>(state_, entry + 0x32u);
        at(entry + 0x36u);
        flags_.logic(gp_[eax], 4);
        at(entry + 0x38u);
        if (flags_.zf)
            return;
        push(entry + 0x3au, 0xffffffffu);
        at(entry + 0x3cu);
        gp_[ecx] = gp_[edi];
        push(entry + 0x3eu, entry + 0x43u);
        dispatch(state_, 0x335020u, entry + 0x3eu);
    }

    template<class Dispatch>
    void leave_class(bool direct, Dispatch &dispatch) {
        const auto policy = direct ? edi : ebx;
        gp_[policy] = load(direct ? 0x338764u : 0x3386bdu, gp_[esi] + 0x68u);
        if (direct) {
            at(0x338767u);
            gp_[ebx] = gp_[eax];
        }
        if (!foreign_policy(direct ? 0x338769u : 0x3386c0u, policy))
            return;
        at(direct ? 0x33877au : 0x3386d1u);
        gp_[edx] = gp_[esi] + 0x74u;
        const auto local = direct ? 0x18u : 0xcu;
        const auto counter = direct ? eax : ecx;
        at(direct ? 0x33877du : 0x3386d4u);
        gp_[counter] = gp_[edx] + 0xcu;
        store(direct ? 0x338780u : 0x3386d7u, stack(local), gp_[counter]);
        gp_[ecx] = load(direct ? 0x338784u : 0x3386dbu, stack(local));
        at(direct ? 0x338788u : 0x3386dfu);
        gp_[eax] = 0;
        const auto exchange = direct ? 0x33878du : 0x3386e4u;
        if (!admits_entity_class_lock()) {
            at(exchange);
            throw std::runtime_error("Replication class allocation requires the original class unlock");
        }
        native_replication_lock_detail::exchange_lock_word<false>(state_, exchange);
        gp_[eax] = load(exchange + 3u, gp_[edx] + 0x10u);
        at(exchange + 6u);
        flags_.logic(gp_[eax], 4);
        at(exchange + 8u);
        if (!greater())
            return;
        at(exchange + 0xau);
        gp_[ecx] = gp_[edx];
        push(exchange + 0xcu, exchange + 0x11u);
        dispatch(state_, 0x3350d0u, exchange + 0xcu);
    }

    bool select_descriptor() {
        gp_[ecx] = load(0x339cb8u, gp_[esi] + 0x30u);
        at(0x339cbbu);
        flags_.logic(gp_[ecx], 4);
        at(0x339cbdu);
        if (flags_.zf)
            return false;
        at(0x339cbfu);
        do {
            gp_[edx] = load(0x339cc0u, gp_[ecx] + 0x24u);
            at(0x339cc3u);
            flags_.minus(gp_[edx], 0xffffffffu, 4);
            at(0x339cc6u);
            if (flags_.zf)
                return true;
            at(0x339cc8u);
            flags_.minus(gp_[edi], 0xffffffffu, 4);
            at(0x339ccbu);
            if (flags_.zf) {
                gp_[eax] = load(0x339ccdu, gp_[esi] + 0x24u);
                at(0x339cd0u);
            } else {
                at(0x339cd2u);
                gp_[eax] = gp_[edi];
            }
            at(0x339cd4u);
            flags_.minus(gp_[edx], gp_[eax], 4);
            at(0x339cd6u);
            if (flags_.zf)
                return true;
            gp_[ecx] = load(0x339cd8u, gp_[ecx] + 4u);
            at(0x339cdbu);
            flags_.logic(gp_[ecx], 4);
            at(0x339cddu);
        } while (!flags_.zf);
        return false;
    }

    bool take_cached_slot() {
        gp_[eax] = load(0x33862au, gp_[esi] + 0x70u);
        at(0x33862du);
        flags_.logic(gp_[eax], 4);
        at(0x33862fu);
        gp_[edi] = gp_[esi] + 0x70u;
        at(0x338632u);
        if (greater()) {
            gp_[ecx] = load(0x338634u, gp_[esi] + 0x64u);
            at(0x338637u);
            gp_[eax] = flags_.increment(gp_[eax], 4, true);
            store(0x338638u, gp_[edi], gp_[eax]);
            gp_[edi] = load(0x33863au, gp_[ecx] + gp_[eax] * 4u);
            at(0x33863du);
            return true;
        }
        gp_[eax] = load(0x33863fu, gp_[esi] + 0x6cu);
        at(0x338642u);
        flags_.logic(gp_[eax], 4);
        at(0x338644u);
        if (!greater())
            return false;
        state_.set(ecx, load(0x338646u, gp_[esi] + 0x59u, 1), 1, 0);
        at(0x338649u);
        flags_.logic(gp_[ecx], 1);
        at(0x33864bu);
        if (flags_.zf)
            return false;
        at(0x33864du);
        gp_[eax] = flags_.increment(gp_[eax], 4, true);
        store(0x33864eu, gp_[esi] + 0x6cu, gp_[eax]);
        at(0x338651u);
        gp_[edx] = gp_[eax] * 3u;
        gp_[eax] = load(0x338654u, gp_[esi] + 0x60u);
        gp_[edi] = load(0x338657u, gp_[eax] + gp_[edx] * 4u);
        at(0x33865au);
        return true;
    }

    template<class Dispatch>
    void fill_cached_slots(Dispatch &dispatch) {
        state_.set(ecx, load(0x33865cu, gp_[esi] + 0x5au, 2), 2, 0);
        at(0x338660u);
        gp_[eax] = flags_.logic(0, 4);
        state_.set(eax, load(0x338662u, gp_[esi] + 0x5cu, 2), 2, 0);
        at(0x338666u);
        flags_.minus(gp_[eax], gp_[ecx], 2);
        at(0x338669u);
        if (flags_.sf != flags_.of) {
            at(0x33866bu);
            gp_[eax] = flags_.plus(gp_[eax], gp_[eax], 4);
            at(0x33866du);
            flags_.minus(gp_[eax], gp_[ecx], 2);
            store(0x338670u, gp_[esi] + 0x5cu, gp_[eax], 2);
            at(0x338674u);
            if (greater())
                store(0x338676u, gp_[esi] + 0x5cu, gp_[ecx], 2);
        }
        const auto amount = load(0x33867au, gp_[esi] + 0x5cu, 2);
        gp_[ecx] = std::uint32_t(std::bit_cast<std::int16_t>(std::uint16_t(amount)));
        gp_[edx] = load(0x33867eu, gp_[esi] + 0x64u);
        push(0x338681u, gp_[ecx]);
        push(0x338682u, gp_[edx]);
        push(0x338683u, gp_[edi]);
        at(0x338684u);
        gp_[ecx] = gp_[esi];
        push(0x338686u, 0x33868bu);
        dispatch(state_, 0x339c10u, 0x338686u);
        at(0x33868bu);
        flags_.logic(gp_[eax], 1);
        at(0x33868du);
        if (flags_.zf) {
            at(0x33869eu);
            gp_[edi] = flags_.logic(0, 4);
            at(0x3386a0u);
            return;
        }
        gp_[eax] = load(0x33868fu, gp_[edi]);
        at(0x338691u);
        gp_[eax] = flags_.increment(gp_[eax], 4, true);
        store(0x338692u, gp_[edi], gp_[eax]);
        at(0x338694u);
        gp_[edi] = gp_[eax];
        gp_[eax] = load(0x338696u, gp_[esi] + 0x64u);
        gp_[edi] = load(0x338699u, gp_[eax] + gp_[edi] * 4u);
        at(0x33869cu);
    }

    template<class Dispatch>
    void allocate_uncached_slot(Dispatch &dispatch) {
        const auto threshold = load(0x3386a2u, gp_[esi] + 0x5au, 2);
        flags_.minus(threshold, 1u, 2);
        at(0x3386a7u);
        if (greater()) {
            at(0x3386a9u);
            gp_[ecx] = gp_[esi];
            push(0x3386abu, 0x3386b0u);
            dispatch(state_, 0x3381d0u, 0x3386abu);
        }
        push(0x3386b0u, 0xffffffffu);
        push(0x3386b2u, 0);
        at(0x3386b4u);
        gp_[ecx] = gp_[esi];
        push(0x3386b6u, 0x3386bbu);
        allocate_from_list(dispatch);
        at(0x3386bbu);
        gp_[edi] = gp_[eax];
    }

public:
    explicit ClassAllocation(State &state, std::uint32_t allocator_return_slot = 0)
        : state_(state), allocator_return_slot_(allocator_return_slot) {}

    // 339CB0 searches the existing class descriptors. Provisioning remains
    // in the owner that constructs and registers a new descriptor.
    template<class Dispatch>
    void allocate_from_list(Dispatch &dispatch) {
        push(0x339cb0u, gp_[esi]);
        push(0x339cb1u, gp_[edi]);
        gp_[edi] = load(0x339cb2u, stack(0x10u));
        at(0x339cb6u);
        gp_[esi] = gp_[ecx];
        while (!select_descriptor()) {
            gp_[ecx] = load(0x339cdfu, gp_[esi] + 8u);
            push(0x339ce2u, gp_[edi]);
            push(0x339ce3u, gp_[esi]);
            push(0x339ce4u, 0x339ce9u);
            dispatch(state_, 0x3355a0u, 0x339ce4u);
            at(0x339ce9u);
            flags_.logic(gp_[eax], 4);
            at(0x339cebu);
            if (flags_.zf) {
                pop(0x339cedu, edi);
                pop(0x339ceeu, esi);
                leave(0x339cefu, 8u);
                return;
            }
        }
        gp_[eax] = load(0x339cf2u, stack(0xcu));
        push(0x339cf6u, gp_[eax]);
        push(0x339cf7u, 0x339cfcu);
        native_replication_slot_allocation_detail::SlotAllocation{state_}.run(dispatch);
        pop(0x339cfcu, edi);
        pop(0x339cfdu, esi);
        leave(0x339cfeu, 8u);
    }

    // 3385E0 consumes or refills the deferred class queues when enabled.
    template<class Dispatch>
    void allocate_pooled(Dispatch &dispatch) {
        enter_class(0x3385e0u, dispatch);
        state_.set(eax, load(0x338623u, gp_[esi] + 0x58u, 1), 1, 0);
        at(0x338626u);
        flags_.logic(gp_[eax], 1);
        at(0x338628u);
        if (flags_.zf)
            allocate_uncached_slot(dispatch);
        else if (!take_cached_slot())
            fill_cached_slots(dispatch);
        leave_class(false, dispatch);
        state_.set(eax, load(0x3386f5u, 0x46f220u, 1), 1, 0);
        at(0x3386fau);
        flags_.logic(gp_[eax], 1);
        store(0x3386fcu, stack(0xcu), gp_[edi]);
        at(0x338700u);
        if (!flags_.zf) {
            gp_[eax] = load(0x338702u, stack(0xcu));
            at(0x338706u); // Prefetch has no DATA result.
        }
        at(0x338709u);
        gp_[eax] = gp_[edi];
        pop(0x33870bu, edi);
        pop(0x33870cu, esi);
        pop(0x33870du, ebx);
        pop(0x33870eu, ecx);
        leave(0x33870fu, 0);
    }

    // 338710 passes the requested extent to the direct class.
    template<class Dispatch>
    void allocate_direct(Dispatch &dispatch) {
        enter_class(0x338710u, dispatch);
        gp_[ecx] = load(0x338753u, stack(0x18u));
        gp_[edx] = load(0x338757u, stack(0x14u));
        push(0x33875bu, gp_[ecx]);
        push(0x33875cu, gp_[edx]);
        at(0x33875du);
        gp_[ecx] = gp_[esi];
        push(0x33875fu, 0x338764u);
        allocate_from_list(dispatch);
        leave_class(true, dispatch);
        pop(0x33879eu, edi);
        pop(0x33879fu, esi);
        at(0x3387a0u);
        gp_[eax] = gp_[ebx];
        pop(0x3387a2u, ebx);
        pop(0x3387a3u, ecx);
        leave(0x3387a4u, 8u);
    }
};

} // namespace halo2::native_replication_class_allocation_detail
