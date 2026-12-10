#pragma once

#include "gameplay/multiplayer/native_tu15_replication_lock_abi.hpp"
#include "halo2/native_tu15_replication_lookup_fields.hpp"

namespace halo2::native_replication_pool_release_detail {

using namespace native_object_tick_detail::boundary;

template<class State>
class PoolRelease {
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

    void leave(std::uint32_t adjust, std::uint32_t ret) {
        at(adjust);
        gp_[esp] = flags_.plus(gp_[esp], 8u, 4);
        at(ret);
        (void)state_.pop();
        gp_[esp] += 8u;
    }

    bool foreign_policy(std::uint32_t start, unsigned policy_register) {
        gp_[policy_register] = load(start, gp_[esi] + 0x3cu);
        state_.set(eax, load(start + 3u, gp_[policy_register] + 0x20u, 1), 1, 0);
        at(start + 6u);
        flags_.logic(gp_[eax], 1);
        at(start + 8u);
        if (flags_.zf)
            return false;
        native_replication_lock_detail::read_thread_id(state_, start + 10u, start + 15u);
        const auto owner = load(start + 15u, gp_[policy_register] + 4u);
        flags_.minus(gp_[eax], owner, 4);
        at(start + 18u);
        return !flags_.zf;
    }

    template<class Dispatch>
    void acquire_read_policy(Dispatch &dispatch) {
        if (!foreign_policy(0x337788u, edi))
            return;
        at(0x33779cu);
        gp_[edx] = gp_[esi] + 0x44u;
        at(0x33779fu);
        gp_[edi] = gp_[edx] + 0xcu;
        store(0x3377a2u, stack(0x10u), gp_[edi]);
        gp_[ecx] = load(0x3377a6u, stack(0x10u));
        at(0x3377aau);
        gp_[eax] = 1u;
        native_replication_lock_detail::exchange_add(state_, 0x3377afu);
        at(0x3377b3u);
        gp_[eax] = flags_.increment(gp_[eax], 4, false);
        gp_[eax] = load(0x3377b4u, gp_[edx] + 8u);
        at(0x3377b7u);
        flags_.logic(gp_[eax], 4);
        at(0x3377b9u);
        if (flags_.zf || flags_.sf != flags_.of) {
            gp_[eax] = load(0x3377bbu, gp_[edi]);
            const auto limit = load(0x3377bdu, gp_[edx] + 4u);
            flags_.minus(gp_[eax], limit, 4);
            at(0x3377c0u);
            if (flags_.zf || flags_.sf != flags_.of)
                return;
        }
        push(0x3377c2u, 0xffffffffu);
        at(0x3377c4u);
        gp_[ecx] = gp_[edx];
        push(0x3377c6u, 0x3377cbu);
        dispatch(state_, 0x33a340u, 0x3377c6u);
    }

    template<class Dispatch>
    void release_read_policy(Dispatch &dispatch, bool descriptor_found) {
        const auto site = descriptor_found ? 0x3378a9u : 0x337904u;
        if (!foreign_policy(site, descriptor_found ? ebx : edi))
            return;
        const auto local = descriptor_found ? 0x20u : 0x18u;
        const auto counter_register = descriptor_found ? eax : ecx;
        at(site + 0x14u);
        gp_[edx] = gp_[esi] + 0x44u;
        at(site + 0x17u);
        gp_[counter_register] = gp_[edx] + 0xcu;
        store(site + 0x1au, stack(local), gp_[counter_register]);
        gp_[ecx] = load(site + 0x1eu, stack(local));
        at(site + 0x22u);
        gp_[eax] = 0xffffffffu;
        native_replication_lock_detail::exchange_add(state_, site + 0x27u);
        at(site + 0x2bu);
        gp_[eax] = flags_.increment(gp_[eax], 4, true);
        gp_[eax] = load(site + 0x2cu, gp_[edx] + 0x1cu);
        at(site + 0x2fu);
        flags_.logic(gp_[eax], 4);
        at(site + 0x31u);
        if (flags_.zf || flags_.sf != flags_.of) {
            gp_[eax] = load(site + 0x33u, gp_[edx] + 0x14u);
            at(site + 0x36u);
            flags_.logic(gp_[eax], 4);
            at(site + 0x38u);
            if (flags_.zf || flags_.sf != flags_.of)
                return;
        }
        at(site + 0x3au);
        gp_[ecx] = gp_[edx];
        push(site + 0x3cu, site + 0x41u);
        dispatch(state_, 0x33a0b0u, site + 0x3cu);
    }

    bool find_cached_descriptor() {
        gp_[eax] = load(0x3377cbu, gp_[esi] + 0x1cu);
        gp_[ebx] = load(0x3377ceu, stack(0x18u));
        gp_[ecx] = load(0x3377d2u, gp_[esi] + 0x20u);
        gp_[edx] = load(0x3377d5u, gp_[esi] + 0x2cu);
        at(0x3377d8u);
        gp_[eax] = ~gp_[eax];
        at(0x3377dau);
        gp_[eax] = flags_.logic(gp_[eax] & gp_[ebx], 4);
        at(0x3377dcu);
        flags_.minus(gp_[ecx], gp_[edx], 4);
        at(0x3377deu);
        if (flags_.sf != flags_.of) {
            at(0x337803u);
            gp_[ecx] = flags_.increment(gp_[ecx], 4, false);
            store(0x337804u, gp_[esi] + 0x20u, gp_[ecx]);
            return false;
        }
        gp_[ecx] = load(0x3377e0u, gp_[esi] + 0x28u);
        gp_[edi] = load(0x3377e3u, gp_[esi] + 0x24u);
        at(0x3377e6u);
        gp_[edx] = gp_[eax];
        at(0x3377e8u);
        gp_[edx] = flags_.product(gp_[edx], native_replication_lookup_fields::hash_multiplier);
        at(0x3377eeu);
        gp_[edx] = flags_.right(gp_[edx], gp_[ecx] & 0xffu, 4, false);
        gp_[ecx] = load(0x3377f0u, gp_[esi] + 0x34u);
        at(0x3377f3u);
        gp_[edx] = flags_.logic(gp_[edx] & gp_[edi], 4);
        at(0x3377f5u);
        gp_[ecx] += gp_[edx] * 8u;
        const auto cached = load(0x3377f8u, gp_[ecx]);
        flags_.minus(gp_[eax], cached, 4);
        at(0x3377fau);
        if (!flags_.zf)
            return false;
        gp_[edi] = load(0x3377fcu, gp_[ecx] + 4u);
        at(0x3377ffu);
        state_.set(eax, 1, 1, 0);
        at(0x337801u);
        return true;
    }

    template<class Dispatch>
    bool validate_descriptor(Dispatch &dispatch) {
        if (!find_cached_descriptor()) {
            gp_[edi] = load(0x337807u, stack(0x18u));
            at(0x33780bu);
            state_.set(eax, flags_.logic(0, 1), 1, 0);
        }
        at(0x33780du);
        flags_.logic(gp_[eax], 1);
        at(0x33780fu);
        state_.set(edx, flags_.zf, 1, 0);
        at(0x337812u);
        flags_.logic(gp_[edx], 1);
        store(0x337814u, stack(0xfu), gp_[edx] & 0xffu, 1);
        at(0x337818u);
        if (!flags_.zf) {
            gp_[ecx] = load(0x33781au, stack(0x1cu));
            push(0x33781eu, gp_[esi]);
            push(0x33781fu, gp_[ebx]);
            push(0x337820u, 0x337825u);
            dispatch(state_, 0x338420u, 0x337820u);
            at(0x337825u);
            flags_.logic(gp_[eax], 4);
            at(0x337827u);
            if (flags_.zf)
                return false;
            push(0x33782du, 1u);
            push(0x33782fu, gp_[esi]);
            push(0x337830u, 0);
            push(0x337832u, gp_[ebx]);
            at(0x337833u);
            gp_[ecx] = gp_[eax];
            push(0x337835u, 0x33783au);
            dispatch(state_, 0x3393a0u, 0x337835u);
            state_.set(edx, load(0x33783au, stack(0xfu), 1), 1, 0);
            at(0x33783eu);
            gp_[edi] = gp_[eax];
        }
        at(0x337840u);
        flags_.logic(gp_[edi], 4);
        at(0x337842u);
        return !flags_.zf;
    }

    void locate_size_class() {
        gp_[ecx] = load(0x337848u, gp_[esi] + 0x3cu);
        at(0x33784bu);
        flags_.logic(gp_[ecx], 4);
        gp_[eax] = load(0x33784du, gp_[edi] + 0x34u);
        push(0x337850u, gp_[ebp]);
        gp_[ebp] = load(0x337851u, gp_[edi] + 0x28u);
        store(0x337854u, stack(0x14u), gp_[eax]);
        at(0x337858u);
        if (flags_.zf)
            return;
        store(0x33785au, stack(0x20u), gp_[eax]);
        state_.set(eax, load(0x33785eu, 0x46f220u, 1), 1, 0);
        at(0x337863u);
        flags_.logic(gp_[eax], 1);
        at(0x337865u);
        if (flags_.zf)
            return;
        at(0x337867u);
        gp_[ecx] = 5u;
        at(0x33786cu);
        do {
            gp_[eax] = load(0x337870u, stack(0x20u));
            at(0x337874u); // The original prefetch has no DATA or flags result.
            gp_[eax] = load(0x337877u, stack(0x20u));
            at(0x33787bu);
            gp_[eax] = flags_.plus(gp_[eax], 0x20u, 4);
            at(0x33787eu);
            gp_[ecx] = flags_.increment(gp_[ecx], 4, true);
            store(0x33787fu, stack(0x20u), gp_[eax]);
            at(0x337883u);
        } while (!flags_.zf);
    }

    template<class Dispatch>
    void release_descriptor(Dispatch &dispatch) {
        locate_size_class();
        at(0x337885u);
        flags_.logic(gp_[edx], 1);
        at(0x337887u);
        const bool cold = !flags_.zf;
        if (cold) {
            push(0x337889u, gp_[ebp]);
            push(0x33788au, gp_[edi]);
            push(0x33788bu, gp_[ebx]);
            at(0x33788cu);
            gp_[ecx] = gp_[esi];
            push(0x33788eu, 0x337893u);
            dispatch(state_, 0x3372d0u, 0x33788eu);
        } else {
            release_read_policy(dispatch, true);
            gp_[ebx] = load(0x3378eau, stack(0x1cu));
        }
        gp_[ecx] = load(cold ? 0x337893u : 0x3378eeu, stack(0x14u));
        push(cold ? 0x337897u : 0x3378f2u, gp_[ebp]);
        push(cold ? 0x337898u : 0x3378f3u, gp_[edi]);
        push(cold ? 0x337899u : 0x3378f4u, gp_[ebx]);
        push(cold ? 0x33789au : 0x3378f5u, cold ? 0x33789fu : 0x3378fau);
        dispatch(state_, 0x3382d0u, cold ? 0x33789au : 0x3378f5u);
        const auto first = cold ? 0x33789fu : 0x3378fau;
        pop(first, ebp);
        pop(first + 1u, edi);
        pop(first + 2u, esi);
        pop(first + 3u, ebx);
        leave(first + 4u, first + 7u);
    }

public:
    explicit PoolRelease(State &state) : state_(state) {}

    // 337780 resolves the descriptor and keeps the original release and
    // wait/wake calls at their actual private ABI boundaries.
    template<class Dispatch>
    void run(Dispatch &&dispatch) {
        at(0x337780u);
        gp_[esp] = flags_.minus(gp_[esp], 8u, 4);
        push(0x337783u, gp_[ebx]);
        push(0x337784u, gp_[esi]);
        at(0x337785u);
        gp_[esi] = gp_[ecx];
        push(0x337787u, gp_[edi]);
        acquire_read_policy(dispatch);
        if (validate_descriptor(dispatch)) {
            release_descriptor(dispatch);
            return;
        }
        release_read_policy(dispatch, false);
        pop(0x337945u, edi);
        pop(0x337946u, esi);
        at(0x337947u);
        state_.set(eax, flags_.logic(0, 1), 1, 0);
        pop(0x337949u, ebx);
        leave(0x33794au, 0x33794du);
    }
};

} // namespace halo2::native_replication_pool_release_detail
