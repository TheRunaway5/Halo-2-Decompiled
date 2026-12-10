#pragma once

#include "gameplay/multiplayer/native_tu15_replication_directory_growth.hpp"

#include <bit>

namespace halo2::native_replication_queue_storage_detail {

using namespace native_object_tick_detail::boundary;

template<class State>
class QueueStorage {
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

    void leave(std::uint32_t site, unsigned arguments = 0) {
        at(site);
        (void)state_.pop();
        gp_[esp] += arguments;
    }

    bool greater() const { return !flags_.zf && flags_.sf == flags_.of; }
    bool less() const { return flags_.sf != flags_.of; }

    bool foreign_owner(std::uint32_t site, unsigned policy) {
        state_.set(eax, load(site, gp_[policy] + 0x20u, 1), 1, 0);
        at(site + 3u);
        flags_.logic(gp_[eax], 1);
        at(site + 5u);
        if (flags_.zf)
            return false;
        native_replication_lock_detail::read_thread_id(state_, site + 7u, site + 12u);
        const auto owner = load(site + 12u, gp_[policy] + 4u);
        flags_.minus(gp_[eax], owner, 4);
        at(site + 15u);
        return !flags_.zf;
    }

    template<class Dispatch>
    void lock(Dispatch &dispatch) {
        at(0x335b8bu);
        gp_[edi] = gp_[esi] + 0x3cu;
        at(0x335b8eu);
        gp_[eax] = gp_[edi] + 0xcu;
        store(0x335b91u, stack(0x10u), gp_[eax]);
        gp_[ecx] = load(0x335b95u, stack(0x10u));
        at(0x335b99u);
        gp_[edx] = 1u;
        at(0x335b9eu);
        gp_[eax] = 0;
        native_replication_lock_detail::exchange_lock_word<true>(state_, 0x335ba3u);
        at(0x335ba7u);
        flags_.logic(gp_[eax], 4);
        at(0x335ba9u);
        if (flags_.zf)
            return;
        push(0x335babu, 0xffffffffu);
        at(0x335badu);
        gp_[ecx] = gp_[edi];
        push(0x335bafu, 0x335bb4u);
        dispatch(state_, 0x335020u, 0x335bafu);
    }

    template<class Dispatch>
    void unlock(Dispatch &dispatch) {
        at(0x335c60u);
        gp_[esi] = flags_.plus(gp_[esi], 0x3cu, 4);
        at(0x335c63u);
        gp_[ecx] = gp_[esi] + 0xcu;
        store(0x335c66u, stack(0x18u), gp_[ecx]);
        gp_[ecx] = load(0x335c6au, stack(0x18u));
        at(0x335c6eu);
        gp_[eax] = 0;
        native_replication_lock_detail::exchange_lock_word<false>(state_, 0x335c73u);
        gp_[eax] = load(0x335c76u, gp_[esi] + 0x10u);
        at(0x335c79u);
        flags_.logic(gp_[eax], 4);
        at(0x335c7bu);
        if (!greater())
            return;
        at(0x335c7du);
        gp_[ecx] = gp_[esi];
        push(0x335c7fu, 0x335c84u);
        dispatch(state_, 0x3350d0u, 0x335c7fu);
    }

    template<class Dispatch>
    bool start_page(Dispatch &dispatch) {
        gp_[edx] = load(0x335bcbu, gp_[esi] + 0x1cu);
        const auto capacity = load(0x335bceu, gp_[esi] + 0xcu);
        flags_.minus(gp_[edx], capacity, 4);
        at(0x335bd1u);
        if (!less()) {
            at(0x335bd3u);
            gp_[ecx] = gp_[esi];
            push(0x335bd5u, 0x335bdau);
            native_replication_directory_growth_detail::DirectoryGrowth{state_}.run(dispatch);
        }
        gp_[edi] = load(0x335bdau, gp_[esi] + 0x10u);
        at(0x335bddu);
        flags_.minus(gp_[ebp], gp_[edi], 4);
        at(0x335bdfu);
        if (!less())
            return false;
        gp_[eax] = load(0x335be1u, gp_[esi] + 0x1cu);
        const auto current_capacity = load(0x335be4u, gp_[esi] + 0xcu);
        flags_.minus(gp_[eax], current_capacity, 4);
        at(0x335be7u);
        if (!less())
            return false;
        gp_[ecx] = load(0x335be9u, gp_[esi] + 0x30u);
        gp_[edx] = load(0x335becu, gp_[ecx]);
        push(0x335beeu, 0);
        push(0x335bf0u, gp_[edi]);
        at(0x335bf1u);
        gp_[ebx] = gp_[edi] - 1u;
        push(0x335bf4u, gp_[ebx]);
        native_replication_arena_pages_detail::ArenaPages pages{state_};
        pages.template invoke_provider<true>(dispatch, 0x335bf5u, 0x335bf8u, gp_[edx]);
        at(0x335bf8u);
        flags_.logic(gp_[eax], 4);
        at(0x335bfau);
        if (flags_.zf)
            return false;
        at(0x335bfcu);
        flags_.logic(gp_[ebx] & gp_[eax], 4);
        at(0x335bfeu);
        if (!flags_.zf) {
            gp_[ecx] = load(0x335c00u, gp_[esi] + 0x30u);
            gp_[edx] = load(0x335c03u, gp_[ecx]);
            push(0x335c05u, 0);
            push(0x335c07u, gp_[edi]);
            push(0x335c08u, gp_[eax]);
            pages.template invoke_provider<false>(dispatch, 0x335c09u, 0x335c0bu, gp_[edx]);
            push(0x335c0bu, 1u);
            push(0x335c0du, 0x420970u);
            push(0x335c12u, 0x335c17u);
            dispatch(state_, 0x334f40u, 0x335c12u);
            at(0x335c17u);
            gp_[esp] = flags_.plus(gp_[esp], 8u, 4);
            return false;
        }

        gp_[ecx] = load(0x335c24u, gp_[esi] + 0x1cu);
        gp_[edx] = load(0x335c27u, gp_[esi] + 0x2cu);
        store(0x335c2au, gp_[edx] + gp_[ecx] * 4u, gp_[eax]);
        const auto count = load(0x335c2du, gp_[esi] + 0x1cu);
        auto next_flags = flags_;
        const auto next_count = next_flags.increment(count, 4, false);
        native_replication_store_detail::store_and_commit(
            state_, 0x335c2du, gp_[esi] + 0x1cu, 4u, next_count, [&] { flags_ = next_flags; });
        store(0x335c30u, gp_[esi] + 0x24u, gp_[eax]);
        store(0x335c33u, gp_[esi] + 4u, 0);
        return true;
    }

    bool fits_current_page() {
        gp_[eax] = load(0x335bb4u, gp_[esi] + 0x24u);
        at(0x335bb7u);
        flags_.logic(gp_[eax], 4);
        gp_[ebp] = load(0x335bb9u, stack(0x18u));
        at(0x335bbdu);
        if (flags_.zf)
            return false;
        gp_[ecx] = load(0x335bbfu, gp_[esi] + 4u);
        gp_[eax] = load(0x335bc2u, gp_[esi] + 0x10u);
        at(0x335bc5u);
        gp_[ecx] = flags_.plus(gp_[ecx], gp_[ebp], 4);
        at(0x335bc7u);
        flags_.minus(gp_[ecx], gp_[eax], 4);
        at(0x335bc9u);
        return !greater();
    }

public:
    explicit QueueStorage(State &state) : state_(state) {}

    // 335B70 allocates queue storage from the metadata manager's current page.
    template<class Dispatch>
    void allocate(Dispatch &dispatch) {
        push(0x335b70u, gp_[ecx]);
        push(0x335b71u, gp_[ebx]);
        push(0x335b72u, gp_[ebp]);
        push(0x335b73u, gp_[esi]);
        at(0x335b74u);
        gp_[esi] = gp_[ecx];
        push(0x335b76u, gp_[edi]);
        gp_[edi] = load(0x335b77u, gp_[esi] + 0x38u);
        if (foreign_owner(0x335b7au, edi))
            lock(dispatch);
        if (!fits_current_page() && !start_page(dispatch)) {
            pop(0x335c1au, edi);
            pop(0x335c1bu, esi);
            pop(0x335c1cu, ebp);
            at(0x335c1du);
            gp_[eax] = flags_.logic(0, 4);
            pop(0x335c1fu, ebx);
            pop(0x335c20u, ecx);
            leave(0x335c21u, 4u);
            return;
        }
        gp_[eax] = load(0x335c3au, gp_[esi] + 4u);
        gp_[edi] = load(0x335c3du, gp_[esi] + 0x24u);
        gp_[ebx] = load(0x335c40u, gp_[esi] + 0x38u);
        at(0x335c43u);
        gp_[edi] = flags_.plus(gp_[edi], gp_[eax], 4);
        at(0x335c45u);
        gp_[eax] += gp_[ebp] + 0x1fu;
        at(0x335c49u);
        gp_[eax] = flags_.logic(gp_[eax] & 0xffffffe0u, 4);
        store(0x335c4cu, gp_[esi] + 4u, gp_[eax]);
        if (foreign_owner(0x335c4fu, ebx))
            unlock(dispatch);
        at(0x335c84u);
        gp_[eax] = gp_[edi];
        pop(0x335c86u, edi);
        pop(0x335c87u, esi);
        pop(0x335c88u, ebp);
        pop(0x335c89u, ebx);
        pop(0x335c8au, ecx);
        leave(0x335c8bu, 4u);
    }

    // 3381D0 enables deferred storage only after both queue arrays exist.
    template<class Dispatch>
    void initialize(Dispatch &&dispatch) {
        push(0x3381d0u, gp_[esi]);
        at(0x3381d1u);
        gp_[esi] = gp_[ecx];
        gp_[eax] = load(0x3381d3u, gp_[esi] + 0x60u);
        at(0x3381d6u);
        flags_.logic(gp_[eax], 4);
        at(0x3381d8u);
        if (flags_.zf) {
            const auto capacity = load(0x3381dau, gp_[esi] + 0x5au, 2);
            gp_[eax] = std::uint32_t(std::bit_cast<std::int16_t>(std::uint16_t(capacity)));
            gp_[ecx] = load(0x3381deu, gp_[esi] + 8u);
            at(0x3381e1u);
            gp_[eax] *= 3u;
            at(0x3381e4u);
            gp_[eax] = flags_.shift(gp_[eax], 2u, 4);
            push(0x3381e7u, gp_[eax]);
            push(0x3381e8u, 0x3381edu);
            allocate(dispatch);
            store(0x3381edu, gp_[esi] + 0x60u, gp_[eax]);
        }
        gp_[eax] = load(0x3381f0u, gp_[esi] + 0x64u);
        at(0x3381f3u);
        flags_.logic(gp_[eax], 4);
        at(0x3381f5u);
        bool prefetch_ready = true;
        if (flags_.zf) {
            const auto capacity = load(0x3381f7u, gp_[esi] + 0x5au, 2);
            gp_[eax] = std::uint32_t(std::bit_cast<std::int16_t>(std::uint16_t(capacity)));
            gp_[ecx] = load(0x3381fbu, gp_[esi] + 8u);
            at(0x3381feu);
            gp_[eax] = flags_.shift(gp_[eax], 2u, 4);
            push(0x338201u, gp_[eax]);
            push(0x338202u, 0x338207u);
            allocate(dispatch);
            at(0x338207u);
            flags_.logic(gp_[eax], 4);
            store(0x338209u, gp_[esi] + 0x64u, gp_[eax]);
            at(0x33820cu);
            prefetch_ready = !flags_.zf;
        }
        if (prefetch_ready) {
            gp_[eax] = load(0x33820eu, gp_[esi] + 0x60u);
            at(0x338211u);
            flags_.logic(gp_[eax], 4);
            at(0x338213u);
            if (!flags_.zf) {
                at(0x338215u);
                gp_[eax] = 1u;
                store(0x33821au, gp_[esi] + 0x58u, gp_[eax], 1);
                store(0x33821du, gp_[esi] + 0x5cu, gp_[eax], 2);
                store(0x338221u, gp_[esi] + 0x6cu, 0);
                store(0x338228u, gp_[esi] + 0x70u, 0);
            }
        }
        pop(0x33822fu, esi);
        leave(0x338230u);
    }
};

} // namespace halo2::native_replication_queue_storage_detail
