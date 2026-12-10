#pragma once

#include "gameplay/multiplayer/native_tu15_replication_class_release.hpp"
#include "gameplay/multiplayer/native_tu15_replication_descriptor_hash.hpp"

namespace halo2::native_replication_backing_release_detail {

using namespace native_object_tick_detail::boundary;

template<class State>
class BackingRelease {
    State &state_;
    decltype(State::gp) &gp_ = state_.gp;
    decltype(State::flags) &flags_ = state_.flags;

    void at(std::uint32_t site) { state_.instruction_literal(site); }
    std::uint32_t stack(unsigned offset) const { return gp_[esp] + offset; }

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

    bool greater() const { return !flags_.zf && flags_.sf == flags_.of; }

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

    bool admits_reclamation_class_lock() const {
        return physics_step_detail::r(state_.memory, stack(0x38u)) == 0x33549cu;
    }

    template<class Dispatch>
    void acquire_class(Dispatch &dispatch) {
        gp_[edi] = load(0x338b88u, gp_[esi] + 0x68u);
        if (!foreign_policy(0x338b8bu, edi))
            return;
        at(0x338b9cu);
        gp_[edi] = gp_[esi] + 0x74u;
        at(0x338b9fu);
        gp_[eax] = gp_[edi] + 0xcu;
        store(0x338ba2u, stack(0xcu), gp_[eax]);
        gp_[ecx] = load(0x338ba6u, stack(0xcu));
        at(0x338baau);
        gp_[edx] = 1u;
        at(0x338bafu);
        gp_[eax] = 0;
        if (!admits_reclamation_class_lock()) {
            at(0x338bb4u);
            throw std::runtime_error("Replication backing release requires the original 338BB4 class lock");
        }
        native_replication_lock_detail::exchange_lock_word<true>(state_, 0x338bb4u);
        at(0x338bb8u);
        flags_.logic(gp_[eax], 4);
        at(0x338bbau);
        if (flags_.zf)
            return;
        push(0x338bbcu, 0xffffffffu);
        at(0x338bbeu);
        gp_[ecx] = gp_[edi];
        push(0x338bc0u, 0x338bc5u);
        dispatch(state_, 0x335020u, 0x338bc0u);
    }

    template<class Dispatch>
    void acquire_pool(Dispatch &dispatch) {
        gp_[edi] = load(0x338bc5u, gp_[esi] + 0x10u);
        gp_[ebx] = load(0x338bc8u, gp_[edi] + 0x3cu);
        if (!foreign_policy(0x338bcbu, ebx))
            return;
        at(0x338bdcu);
        gp_[edx] = gp_[edi] + 0x44u;
        at(0x338bdfu);
        gp_[edi] = gp_[edx] + 0xcu;
        store(0x338be2u, stack(0xcu), gp_[edi]);
        gp_[ecx] = load(0x338be6u, stack(0xcu));
        at(0x338beau);
        gp_[eax] = 1u;
        native_replication_lock_detail::exchange_add(state_, 0x338befu);
        at(0x338bf3u);
        gp_[eax] = flags_.increment(gp_[eax], 4, false);
        gp_[eax] = load(0x338bf4u, gp_[edx] + 8u);
        at(0x338bf7u);
        flags_.logic(gp_[eax], 4);
        at(0x338bf9u);
        if (!greater()) {
            gp_[ecx] = load(0x338bfbu, gp_[edi]);
            const auto limit = load(0x338bfdu, gp_[edx] + 4u);
            flags_.minus(gp_[ecx], limit, 4);
            at(0x338c00u);
            if (!greater())
                return;
        }
        push(0x338c02u, 0xffffffffu);
        at(0x338c04u);
        gp_[ecx] = gp_[edx];
        push(0x338c06u, 0x338c0bu);
        dispatch(state_, 0x33a340u, 0x338c06u);
    }

    template<class Dispatch>
    void find_backing_slot(Dispatch &dispatch) {
        gp_[eax] = load(0x338c0bu, gp_[esi] + 0x24u);
        gp_[edx] = load(0x338c0eu, gp_[esi] + 0xcu);
        gp_[ebx] = load(0x338c11u, stack(0x3cu));
        gp_[ecx] = load(0x338c15u, gp_[esi] + 0x10u);
        at(0x338c18u);
        gp_[eax] = flags_.increment(gp_[eax], 4, true);
        at(0x338c19u);
        gp_[eax] = ~gp_[eax];
        push(0x338c1bu, gp_[edx]);
        at(0x338c1cu);
        gp_[eax] = flags_.logic(gp_[eax] & gp_[ebx], 4);
        push(0x338c1eu, gp_[eax]);
        push(0x338c1fu, 0x338c24u);
        native_replication_descriptor_hash_detail::DescriptorHash{state_}.find_descriptor();
        at(0x338c24u);
        gp_[edi] = gp_[eax];
        at(0x338c26u);
        flags_.logic(gp_[edi], 4);
        at(0x338c28u);
        if (flags_.zf)
            return;
        gp_[eax] = load(0x338c2au, gp_[esi] + 0x10u);
        push(0x338c2du, 0);
        push(0x338c2fu, gp_[eax]);
        at(0x338c30u);
        gp_[ecx] = stack(0x18u);
        push(0x338c34u, gp_[ecx]);
        push(0x338c35u, gp_[ebx]);
        at(0x338c36u);
        gp_[ecx] = gp_[edi];
        push(0x338c38u, 0x338c3du);
        dispatch(state_, 0x3393a0u, 0x338c38u);
        at(0x338c3du);
        gp_[edi] = gp_[eax];
    }

    template<class Dispatch>
    void release_pool(Dispatch &dispatch) {
        gp_[ebx] = load(0x338c3fu, gp_[esi] + 0x10u);
        push(0x338c42u, gp_[ebp]);
        gp_[ebp] = load(0x338c43u, gp_[ebx] + 0x3cu);
        if (foreign_policy(0x338c46u, ebp)) {
            at(0x338c57u);
            gp_[edx] = gp_[ebx] + 0x44u;
            at(0x338c5au);
            gp_[eax] = gp_[edx] + 0xcu;
            store(0x338c5du, stack(0x40u), gp_[eax]);
            gp_[ecx] = load(0x338c61u, stack(0x40u));
            at(0x338c65u);
            gp_[eax] = 0xffffffffu;
            native_replication_lock_detail::exchange_add(state_, 0x338c6au);
            at(0x338c6eu);
            gp_[eax] = flags_.increment(gp_[eax], 4, true);
            gp_[eax] = load(0x338c6fu, gp_[edx] + 0x1cu);
            at(0x338c72u);
            flags_.logic(gp_[eax], 4);
            at(0x338c74u);
            if (!greater()) {
                gp_[eax] = load(0x338c76u, gp_[edx] + 0x14u);
                at(0x338c79u);
                flags_.logic(gp_[eax], 4);
                at(0x338c7bu);
            }
            if (greater()) {
                at(0x338c7du);
                gp_[ecx] = gp_[edx];
                push(0x338c7fu, 0x338c84u);
                dispatch(state_, 0x33a0b0u, 0x338c7fu);
            }
        }
        at(0x338c84u);
        flags_.logic(gp_[edi], 4);
        pop(0x338c86u, ebp);
    }

    template<class Dispatch>
    void return_backing_slot(Dispatch &dispatch) {
        at(0x338c87u);
        if (flags_.zf) {
            push(0x338c99u, 1);
            push(0x338c9bu, 0x420c94u);
            push(0x338ca0u, 0x338ca5u);
            dispatch(state_, 0x334f40u, 0x338ca0u);
            state_.set(ebx, load(0x338ca5u, stack(0x44u), 1), 1, 0);
            at(0x338ca9u);
            gp_[esp] = flags_.plus(gp_[esp], 8u, 4);
        } else {
            at(0x338c89u);
            gp_[ecx] = stack(0x10u);
            push(0x338c8du, gp_[ecx]);
            at(0x338c8eu);
            gp_[ecx] = gp_[edi];
            push(0x338c90u, 0x338c95u);
            native_replication_class_release_detail::ClassRelease{state_}.release_slot(dispatch);
            at(0x338c95u);
            state_.set(ebx, gp_[eax] & 0xffu, 1, 0);
            at(0x338c97u);
        }
    }

    template<class Dispatch>
    void release_class(Dispatch &dispatch) {
        gp_[edi] = load(0x338cacu, gp_[esi] + 0x68u);
        if (!foreign_policy(0x338cafu, edi))
            return;
        at(0x338cc0u);
        gp_[edx] = gp_[esi] + 0x74u;
        at(0x338cc3u);
        gp_[eax] = gp_[edx] + 0xcu;
        store(0x338cc6u, stack(0x3cu), gp_[eax]);
        gp_[ecx] = load(0x338ccau, stack(0x3cu));
        at(0x338cceu);
        gp_[eax] = 0;
        if (!admits_reclamation_class_lock()) {
            at(0x338cd3u);
            throw std::runtime_error("Replication backing release requires the original 338CD3 class unlock");
        }
        native_replication_lock_detail::exchange_lock_word<false>(state_, 0x338cd3u);
        gp_[eax] = load(0x338cd6u, gp_[edx] + 0x10u);
        at(0x338cd9u);
        flags_.logic(gp_[eax], 4);
        at(0x338cdbu);
        if (!greater())
            return;
        at(0x338cddu);
        gp_[ecx] = gp_[edx];
        push(0x338cdfu, 0x338ce4u);
        dispatch(state_, 0x3350d0u, 0x338cdfu);
    }

public:
    explicit BackingRelease(State &state) : state_(state) {}

    // 338B80 resolves the parent-class backing slot and releases that
    // allocation through the same native bitmap and reclamation owner.
    template<class Dispatch>
    void run(Dispatch &&dispatch) {
        at(0x338b80u);
        gp_[esp] = flags_.minus(gp_[esp], 0x2cu, 4);
        push(0x338b83u, gp_[ebx]);
        push(0x338b84u, gp_[esi]);
        at(0x338b85u);
        gp_[esi] = gp_[ecx];
        push(0x338b87u, gp_[edi]);
        acquire_class(dispatch);
        acquire_pool(dispatch);
        find_backing_slot(dispatch);
        release_pool(dispatch);
        return_backing_slot(dispatch);
        release_class(dispatch);
        pop(0x338ce4u, edi);
        pop(0x338ce5u, esi);
        at(0x338ce6u);
        state_.set(eax, gp_[ebx] & 0xffu, 1, 0);
        pop(0x338ce8u, ebx);
        at(0x338ce9u);
        gp_[esp] = flags_.plus(gp_[esp], 0x2cu, 4);
        at(0x338cecu);
        (void)state_.pop();
        gp_[esp] += 4u;
    }
};

} // namespace halo2::native_replication_backing_release_detail
