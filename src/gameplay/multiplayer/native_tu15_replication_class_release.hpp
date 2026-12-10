#pragma once

#include "gameplay/multiplayer/native_tu15_replication_free_class_list.hpp"
#include "gameplay/multiplayer/native_tu15_replication_lock_abi.hpp"
#include "gameplay/multiplayer/native_tu15_replication_store.hpp"
#include <bit>

namespace halo2::native_replication_class_release_detail {

using namespace native_object_tick_detail::boundary;

template<class State>
class ClassRelease {
    State &state_;
    decltype(State::gp) &gp_ = state_.gp;
    decltype(State::flags) &flags_ = state_.flags;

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

    bool foreign_lock(std::uint32_t site) {
        gp_[edi] = load(site, gp_[esi] + 0x68u);
        state_.set(eax, load(site + 3u, gp_[edi] + 0x20u, 1), 1, 0);
        at(site + 6u);
        flags_.logic(gp_[eax], 1);
        at(site + 8u);
        if (flags_.zf)
            return false;
        native_replication_lock_detail::read_thread_id(state_, site + 10u, site + 15u);
        const auto owner = load(site + 15u, gp_[edi] + 4u);
        flags_.minus(gp_[eax], owner, 4);
        at(site + 18u);
        return !flags_.zf;
    }

    template<class Dispatch>
    void acquire_class(Dispatch &dispatch) {
        if (!foreign_lock(0x3382d6u))
            return;
        at(0x3382eau);
        gp_[edi] = gp_[esi] + 0x74u;
        at(0x3382edu);
        gp_[eax] = gp_[edi] + 0xcu;
        store(0x3382f0u, stack(0xcu), gp_[eax]);
        gp_[ecx] = load(0x3382f4u, stack(0xcu));
        at(0x3382f8u);
        gp_[edx] = 1u;
        at(0x3382fdu);
        gp_[eax] = 0;
        native_replication_lock_detail::exchange_lock_word<true>(state_, 0x338302u);
        at(0x338306u);
        flags_.logic(gp_[eax], 4);
        at(0x338308u);
        if (flags_.zf)
            return;
        push(0x33830au, 0xffffffffu);
        at(0x33830cu);
        gp_[ecx] = gp_[edi];
        push(0x33830eu, 0x338313u);
        dispatch(state_, 0x335020u, 0x33830eu);
    }

    template<class Dispatch>
    void drop_class(Dispatch &dispatch) {
        if (!foreign_lock(0x33839fu))
            return;
        at(0x3383b3u);
        gp_[esi] = flags_.plus(gp_[esi], 0x74u, 4);
        at(0x3383b6u);
        gp_[ecx] = gp_[esi] + 0xcu;
        store(0x3383b9u, stack(0x1cu), gp_[ecx]);
        gp_[ecx] = load(0x3383bdu, stack(0x1cu));
        at(0x3383c1u);
        gp_[eax] = 0;
        native_replication_lock_detail::exchange_lock_word<false>(state_, 0x3383c6u);
        gp_[eax] = load(0x3383c9u, gp_[esi] + 0x10u);
        at(0x3383ccu);
        flags_.logic(gp_[eax], 4);
        at(0x3383ceu);
        if (!greater())
            return;
        at(0x3383d0u);
        gp_[ecx] = gp_[esi];
        push(0x3383d2u, 0x3383d7u);
        dispatch(state_, 0x3350d0u, 0x3383d2u);
    }

    void return_slot(std::uint32_t first, bool released) {
        pop(first, edi);
        at(first + 1u);
        state_.set(eax, released ? 1u : flags_.logic(0, 1), 1, 0);
        pop(first + 3u, esi);
        leave(first + 4u, 4u);
    }

    void adjust_halfword(std::uint32_t site, std::uint32_t address, bool decrement) {
        const auto previous = load(site, address, 2);
        const auto next = flags_.increment(previous, 2, decrement);
        physics_step_detail::w(state_.memory, state_.observe, site, address, 2, next);
    }

    std::uint32_t load_queue_capacity(std::uint32_t site) {
        return std::uint32_t(std::bit_cast<std::int16_t>(std::uint16_t(load(site, gp_[esi] + 0x5au, 2))));
    }

    void queued_release_succeeded() {
        at(0x33833eu);
        state_.set(ebx, 1u, 1, 0);
        at(0x338340u);
    }

    bool try_cache_block() {
        state_.set(eax, load(0x33831au, gp_[esi] + 0x59u, 1), 1, 0);
        at(0x33831du);
        flags_.logic(gp_[eax], 1);
        gp_[edx] = load(0x33831fu, stack(0x14u));
        at(0x338323u);
        if (flags_.zf)
            return false;
        const auto upper_bound = load(0x338325u, gp_[esi] + 0x34u);
        flags_.minus(gp_[edx], upper_bound, 4);
        at(0x338328u);
        if (!flags_.cf)
            return false;
        gp_[ecx] = load_queue_capacity(0x33832au);
        gp_[eax] = load(0x33832eu, gp_[esi] + 0x70u);
        at(0x338331u);
        flags_.minus(gp_[eax], gp_[ecx], 4);
        at(0x338333u);
        if (flags_.sf == flags_.of)
            return false;
        gp_[ecx] = load(0x338335u, gp_[esi] + 0x64u);
        store(0x338338u, gp_[ecx] + gp_[eax] * 4u, gp_[edx]);
        const auto count = load(0x33833bu, gp_[esi] + 0x70u);
        auto next_flags = flags_;
        const auto next_count = next_flags.increment(count, 4, false);
        native_replication_store_detail::store_and_commit(
            state_, 0x33833bu, gp_[esi] + 0x70u, 4u, next_count, [&] { flags_ = next_flags; });
        queued_release_succeeded();
        return true;
    }

    template<class Dispatch>
    void append_deferred_block(Dispatch &dispatch) {
        gp_[eax] = load(0x338342u, gp_[esi] + 0x6cu);
        gp_[edi] = load(0x338345u, gp_[esi] + 0x60u);
        at(0x338348u);
        gp_[ecx] = gp_[eax] * 3u;
        at(0x33834bu);
        gp_[eax] = flags_.increment(gp_[eax], 4, false);
        at(0x33834cu);
        gp_[ecx] = gp_[edi] + gp_[ecx] * 4u;
        store(0x33834fu, gp_[esi] + 0x6cu, gp_[eax]);
        gp_[eax] = load(0x338352u, stack(0x1cu));
        store(0x338356u, gp_[ecx], gp_[edx]);
        gp_[edx] = load(0x338358u, stack(0x18u));
        store(0x33835cu, gp_[ecx] + 4u, gp_[edx]);
        store(0x33835fu, gp_[ecx] + 8u, gp_[eax]);
        gp_[ecx] = load_queue_capacity(0x338362u);
        gp_[eax] = load(0x338366u, gp_[esi] + 0x6cu);
        at(0x338369u);
        flags_.minus(gp_[eax], gp_[ecx], 4);
        at(0x33836bu);
        if (flags_.sf != flags_.of) {
            queued_release_succeeded();
            return;
        }
        push(0x33836du, gp_[eax]);
        gp_[eax] = load(0x33836eu, gp_[esi] + 0x60u);
        at(0x338371u);
        gp_[edx] = stack(0x20u);
        push(0x338375u, gp_[edx]);
        push(0x338376u, gp_[eax]);
        at(0x338377u);
        gp_[ecx] = gp_[esi];
        push(0x338379u, 0x33837eu);
        dispatch(state_, 0x339b90u, 0x338379u);
        store(0x33837eu, gp_[esi] + 0x6cu, 0);
        at(0x338385u);
        at(0x33839du);
        state_.set(ebx, gp_[eax] & 0xffu, 1, 0);
    }

    template<class Dispatch>
    void release_without_queue(Dispatch &dispatch) {
        gp_[ecx] = load(0x338387u, stack(0x1cu));
        gp_[edx] = load(0x33838bu, stack(0x18u));
        gp_[eax] = load(0x33838fu, stack(0x14u));
        push(0x338393u, gp_[ecx]);
        push(0x338394u, gp_[edx]);
        push(0x338395u, gp_[eax]);
        at(0x338396u);
        gp_[ecx] = gp_[esi];
        push(0x338398u, 0x33839du);
        release_single_block(dispatch);
        at(0x33839du);
        state_.set(ebx, gp_[eax] & 0xffu, 1, 0);
    }

public:
    // 339260 is shared by the immediate and backing-block release paths.
    template<class Dispatch>
    void release_slot(Dispatch &dispatch) {
        gp_[eax] = load(0x339260u, stack(4u));
        gp_[edx] = load(0x339264u, gp_[eax] + 0x10u);
        push(0x339267u, gp_[esi]);
        at(0x339268u);
        gp_[esi] = gp_[ecx];
        gp_[ecx] = load(0x33926au, gp_[eax] + 0x18u);
        push(0x33926du, gp_[edi]);
        const auto bitmap = load(0x33926eu, gp_[ecx]);
        flags_.logic(bitmap & gp_[edx], 4);
        at(0x339270u);
        if (flags_.zf) {
            return_slot(0x3392e8u, false);
            return;
        }
        state_.set(ecx, load(0x339272u, gp_[eax] + 8u, 1), 1, 0);
        at(0x339275u);
        flags_.logic(gp_[ecx], 1);
        at(0x339277u);
        if (flags_.zf) {
            return_slot(0x3392e8u, false);
            return;
        }
        gp_[edi] = load(0x339279u, gp_[eax] + 0x14u);
        gp_[ecx] = load(0x33927cu, gp_[eax] + 0x18u);
        at(0x33927fu);
        gp_[edi] = flags_.logic(gp_[edi] | gp_[edx], 4);
        gp_[edx] = load(0x339281u, gp_[ecx]);
        at(0x339283u);
        gp_[edi] = ~gp_[edi];
        at(0x339285u);
        gp_[edx] = flags_.logic(gp_[edx] & gp_[edi], 4);
        store(0x339287u, gp_[ecx], gp_[edx]);

        const auto previous_slot = std::uint16_t(load(0x339289u, gp_[esi] + 0x30u, 2));
        gp_[edx] = std::uint32_t(std::bit_cast<std::int16_t>(previous_slot));
        gp_[ecx] = load(0x33928du, gp_[eax] + 0x20u);
        at(0x339290u);
        flags_.minus(gp_[edx], gp_[ecx], 4);
        at(0x339292u);
        if (greater()) {
            at(0x339294u);
            state_.set(eax, gp_[ecx] & 0xffffu, 2, 0);
            store(0x339297u, gp_[esi] + 0x30u, gp_[eax] & 0xffffu, 2);
        }
        const auto remaining = load(0x33929bu, gp_[esi] + 0x2eu, 2);
        flags_.minus(remaining, 0, 2);
        at(0x3392a0u);
        if (!greater()) {
            gp_[ecx] = load(0x3392a2u, gp_[esi] + 0x34u);
            push(0x3392a5u, gp_[esi]);
            push(0x3392a6u, 0x3392abu);
            native_replication_free_class_list_detail::FreeClassList{state_}.insert();
        }
        adjust_halfword(0x3392abu, gp_[esi] + 0x2cu, true);
        state_.set(eax, load(0x3392afu, gp_[esi] + 0x2cu, 2), 2, 0);
        adjust_halfword(0x3392b3u, gp_[esi] + 0x2eu, false);
        at(0x3392b7u);
        flags_.logic(gp_[eax], 2);
        at(0x3392bau);
        if (!greater()) {
            gp_[ecx] = load(0x3392bcu, gp_[esi] + 0x34u);
            const auto backing = load(0x3392bfu, gp_[ecx] + 0xcu);
            flags_.minus(backing, 0xffffffffu, 4);
            at(0x3392c3u);
            if (!flags_.zf) {
                gp_[ecx] = load(0x3392c5u, gp_[ecx] + 8u);
                push(0x3392c8u, gp_[esi]);
                push(0x3392c9u, 0x3392ceu);
                dispatch(state_, 0x3353a0u, 0x3392c9u);
                return_slot(0x3392ceu, true);
                return;
            }
            gp_[edx] = load(0x3392d5u, gp_[ecx] + 4u);
            gp_[eax] = load(0x3392d8u, gp_[edx] + 4u);
            push(0x3392dbu, gp_[eax]);
            push(0x3392dcu, 0x3392e1u);
            native_replication_free_class_list_detail::FreeClassList{state_}.trim(dispatch);
        }
        return_slot(0x3392e1u, true);
    }

private:
    template<class Dispatch>
    void release_single_block(Dispatch &dispatch) {
        gp_[edx] = load(0x339a80u, stack(0xcu));
        at(0x339a84u);
        gp_[esp] = flags_.minus(gp_[esp], 0x28u, 4);
        push(0x339a87u, gp_[esi]);
        gp_[esi] = load(0x339a88u, stack(0x34u));
        gp_[eax] = load(0x339a8cu, gp_[esi] + 0x28u);
        at(0x339a8fu);
        flags_.minus(gp_[eax], gp_[edx], 4);
        at(0x339a91u);
        if (flags_.zf) {
            gp_[ecx] = load(0x339a93u, gp_[ecx] + 0x10u);
            gp_[eax] = load(0x339a96u, stack(0x30u));
            push(0x339a9au, 0);
            push(0x339a9cu, gp_[ecx]);
            at(0x339a9du);
            gp_[edx] = stack(0xcu);
            push(0x339aa1u, gp_[edx]);
            push(0x339aa2u, gp_[eax]);
            at(0x339aa3u);
            gp_[ecx] = gp_[esi];
            push(0x339aa5u, 0x339aaau);
            dispatch(state_, 0x3393a0u, 0x339aa5u);
            at(0x339aaau);
            flags_.logic(gp_[eax], 4);
            at(0x339aacu);
            if (!flags_.zf) {
                at(0x339aaeu);
                gp_[ecx] = stack(4u);
                push(0x339ab2u, gp_[ecx]);
                at(0x339ab3u);
                gp_[ecx] = gp_[esi];
                push(0x339ab5u, 0x339abau);
                release_slot(dispatch);
                at(0x339abau);
                flags_.logic(gp_[eax], 1);
                at(0x339abcu);
                if (!flags_.zf) {
                    at(0x339abeu);
                    state_.set(eax, 1, 1, 0);
                    pop(0x339ac0u, esi);
                    at(0x339ac1u);
                    gp_[esp] = flags_.plus(gp_[esp], 0x28u, 4);
                    leave(0x339ac4u, 12u);
                    return;
                }
            }
        }
        at(0x339ac7u);
        state_.set(eax, flags_.logic(0, 1), 1, 0);
        pop(0x339ac9u, esi);
        at(0x339acau);
        gp_[esp] = flags_.plus(gp_[esp], 0x28u, 4);
        leave(0x339acdu, 12u);
    }

public:
    explicit ClassRelease(State &state) : state_(state) {}

    // 3382D0 releases a block immediately or publishes it to a class queue.
    template<class Dispatch>
    void run(Dispatch &&dispatch) {
        push(0x3382d0u, gp_[ecx]);
        push(0x3382d1u, gp_[ebx]);
        push(0x3382d2u, gp_[esi]);
        at(0x3382d3u);
        gp_[esi] = gp_[ecx];
        push(0x3382d5u, gp_[edi]);
        acquire_class(dispatch);
        state_.set(eax, load(0x338313u, gp_[esi] + 0x58u, 1), 1, 0);
        at(0x338316u);
        flags_.logic(gp_[eax], 1);
        at(0x338318u);
        if (flags_.zf)
            release_without_queue(dispatch);
        else if (!try_cache_block())
            append_deferred_block(dispatch);
        drop_class(dispatch);
        pop(0x3383d7u, edi);
        pop(0x3383d8u, esi);
        at(0x3383d9u);
        state_.set(eax, gp_[ebx] & 0xffu, 1, 0);
        pop(0x3383dbu, ebx);
        pop(0x3383dcu, ecx);
        leave(0x3383ddu, 12u);
    }
};

} // namespace halo2::native_replication_class_release_detail
