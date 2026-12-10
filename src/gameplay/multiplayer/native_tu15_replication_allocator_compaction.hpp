#pragma once

#include "gameplay/multiplayer/native_tu15_replication_allocator_method_frame.hpp"
#include "gameplay/multiplayer/native_tu15_replication_class_release.hpp"
#include "gameplay/multiplayer/native_tu15_replication_descriptor_hash.hpp"
#include "gameplay/multiplayer/native_tu15_replication_free_class_list.hpp"
#include "gameplay/multiplayer/native_tu15_replication_store.hpp"

namespace halo2::native_replication_allocator_compaction_detail {

using namespace native_object_tick_detail::boundary;

template<class State>
class AllocatorCompaction {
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

    bool other_thread(std::uint32_t call, std::uint32_t compare, unsigned policy = edi) {
        native_replication_lock_detail::read_thread_id(state_, call, compare);
        const auto owner = load(compare, gp_[policy] + 4u);
        flags_.minus(gp_[eax], owner, 4);
        at(compare + 3u);
        return !flags_.zf;
    }

    template<bool Flush, class Dispatch>
    void lock_class(Dispatch &dispatch) {
        constexpr std::uint32_t first = Flush ? 0x338943u : 0x3387c9u;
        constexpr unsigned local = Flush ? 0x10u : 8u;
        at(first);
        gp_[edi] = gp_[esi] + 0x74u;
        at(first + 3u);
        gp_[eax] = gp_[edi] + 0xcu;
        store(first + 6u, stack(local), gp_[eax]);
        gp_[ecx] = load(first + 0xau, stack(local));
        at(first + 0xeu);
        gp_[edx] = 1u;
        at(first + 0x13u);
        gp_[eax] = 0;
        native_replication_lock_detail::exchange_lock_word<true>(state_, first + 0x18u);
        at(first + 0x1cu);
        if constexpr (Flush)
            flags_.minus(gp_[eax], gp_[ebx], 4);
        else
            flags_.logic(gp_[eax], 4);
        at(first + 0x1eu);
        if (flags_.zf)
            return;
        push(first + 0x20u, 0xffffffffu);
        at(first + 0x22u);
        gp_[ecx] = gp_[edi];
        push(first + 0x24u, first + 0x29u);
        dispatch(state_, 0x335020u, first + 0x24u);
    }

    template<bool Flush, class Dispatch>
    void unlock_class(Dispatch &dispatch) {
        constexpr std::uint32_t first = Flush ? 0x338abfu : 0x338812u;
        constexpr auto address_reg = Flush ? ecx : eax;
        at(first);
        gp_[edx] = gp_[esi] + 0x74u;
        at(first + 3u);
        gp_[address_reg] = gp_[edx] + 0xcu;
        store(first + 6u, stack(0x10u), gp_[address_reg]);
        gp_[ecx] = load(first + 0xau, stack(0x10u));
        at(first + 0xeu);
        gp_[eax] = 0;
        native_replication_lock_detail::exchange_lock_word<false>(state_, first + 0x13u);
        const auto waiters = load(first + 0x16u, gp_[edx] + 0x10u);
        if constexpr (Flush) {
            flags_.minus(waiters, gp_[ebx], 4);
        } else {
            gp_[eax] = waiters;
            at(first + 0x19u);
            flags_.logic(gp_[eax], 4);
        }
        constexpr unsigned branch = Flush ? 0x19u : 0x1bu;
        at(first + branch);
        if (!greater())
            return;
        at(first + branch + 2u);
        gp_[ecx] = gp_[edx];
        push(first + branch + 4u, first + branch + 9u);
        dispatch(state_, 0x3350d0u, first + branch + 4u);
    }

    template<class Dispatch>
    void trim_reserve(Dispatch &dispatch) {
        push(0x3387b0u, gp_[ecx]);
        push(0x3387b1u, gp_[esi]);
        at(0x3387b2u);
        gp_[esi] = gp_[ecx];
        push(0x3387b4u, gp_[edi]);
        gp_[edi] = load(0x3387b5u, gp_[esi] + 0x68u);
        state_.set(eax, load(0x3387b8u, gp_[edi] + 0x20u, 1), 1, 0);
        at(0x3387bbu);
        flags_.logic(gp_[eax], 1);
        at(0x3387bdu);
        if (!flags_.zf && other_thread(0x3387bfu, 0x3387c4u))
            lock_class<false>(dispatch);
        gp_[ecx] = load(0x3387f2u, stack(0x10u));
        push(0x3387f6u, gp_[ecx]);
        at(0x3387f7u);
        gp_[ecx] = gp_[esi];
        push(0x3387f9u, 0x3387feu);
        native_replication_free_class_list_detail::FreeClassList{state_}.trim(dispatch);

        gp_[edi] = load(0x3387feu, gp_[esi] + 0x68u);
        state_.set(eax, load(0x338801u, gp_[edi] + 0x20u, 1), 1, 0);
        at(0x338804u);
        flags_.logic(gp_[eax], 1);
        at(0x338806u);
        if (!flags_.zf && other_thread(0x338808u, 0x33880du))
            unlock_class<false>(dispatch);
        pop(0x338836u, edi);
        pop(0x338837u, esi);
        pop(0x338838u, ecx);
        leave(0x338839u, 4u);
    }

    template<class Dispatch>
    void release_deferred_row(Dispatch &dispatch) {
        gp_[esi] = load(0x339bb2u, gp_[edi] - 4u);
        gp_[ecx] = load(0x339bb5u, gp_[edi]);
        const auto generation = load(0x339bb7u, gp_[esi] + 0x28u);
        flags_.minus(gp_[ecx], generation, 4);
        gp_[eax] = load(0x339bbau, gp_[edi] - 8u);
        at(0x339bbdu);
        if (!flags_.zf)
            return;
        gp_[edx] = load(0x339bbfu, gp_[ebx] + 0x10u);
        push(0x339bc2u, 0);
        push(0x339bc4u, gp_[edx]);
        at(0x339bc5u);
        gp_[ecx] = stack(0x18u);
        push(0x339bc9u, gp_[ecx]);
        push(0x339bcau, gp_[eax]);
        at(0x339bcbu);
        gp_[ecx] = gp_[esi];
        push(0x339bcdu, 0x339bd2u);
        dispatch(state_, 0x3393a0u, 0x339bcdu);
        at(0x339bd2u);
        flags_.logic(gp_[eax], 4);
        at(0x339bd4u);
        if (flags_.zf)
            return;
        at(0x339bd6u);
        gp_[edx] = stack(0x10u);
        push(0x339bdau, gp_[edx]);
        at(0x339bdbu);
        gp_[ecx] = gp_[esi];
        push(0x339bddu, 0x339be2u);
        native_replication_class_release_detail::ClassRelease{state_}.release_slot(dispatch);
        at(0x339be2u);
        flags_.logic(gp_[eax], 1);
        at(0x339be4u);
        if (flags_.zf)
            return;
        gp_[eax] = load(0x339be6u, stack(0x40u));
        const auto count = load(0x339beau, gp_[eax]);
        auto commit_flags = flags_;
        const auto incremented = commit_flags.increment(count, 4, false);
        native_replication_store_detail::store_and_commit(
            state_, 0x339beau, gp_[eax], 4, incremented, [&] { flags_ = commit_flags; });
    }

public:
    // 339B90 drains deferred entries whose original descriptor generation
    // still matches, reporting how many accepted slots were released.
    template<class Dispatch>
    void release_deferred_rows(Dispatch &&dispatch) {
        gp_[eax] = load(0x339b90u, stack(8u));
        at(0x339b94u);
        gp_[esp] = flags_.minus(gp_[esp], 0x28u, 4);
        push(0x339b97u, gp_[ebx]);
        push(0x339b98u, gp_[ebp]);
        gp_[ebp] = load(0x339b99u, stack(0x3cu));
        at(0x339b9du);
        flags_.logic(gp_[ebp], 4);
        at(0x339b9fu);
        gp_[ebx] = gp_[ecx];
        store(0x339ba1u, gp_[eax], 0);
        at(0x339ba7u);
        if (greater()) {
            push(0x339ba9u, gp_[esi]);
            push(0x339baau, gp_[edi]);
            gp_[edi] = load(0x339babu, stack(0x3cu));
            at(0x339bafu);
            gp_[edi] = flags_.plus(gp_[edi], 8u, 4);
            do {
                release_deferred_row(dispatch);
                at(0x339becu);
                gp_[edi] = flags_.plus(gp_[edi], 0xcu, 4);
                at(0x339befu);
                gp_[ebp] = flags_.increment(gp_[ebp], 4, true);
                at(0x339bf0u);
            } while (!flags_.zf);
            gp_[ebp] = load(0x339bf2u, stack(0x44u));
            pop(0x339bf6u, edi);
            pop(0x339bf7u, esi);
        }
        gp_[eax] = load(0x339bf8u, stack(0x38u));
        const auto completed = load(0x339bfcu, gp_[eax]);
        flags_.minus(completed, gp_[ebp], 4);
        pop(0x339bfeu, ebp);
        at(0x339bffu);
        state_.set(eax, unsigned(flags_.zf), 1, 0);
        pop(0x339c02u, ebx);
        at(0x339c03u);
        gp_[esp] = flags_.plus(gp_[esp], 0x28u, 4);
        leave(0x339c06u, 12u);
    }

private:
    template<class Dispatch>
    void drain_existing_rows(Dispatch &dispatch) {
        gp_[edx] = load(0x33897cu, gp_[esi] + 0x60u);
        push(0x33897fu, gp_[eax]);
        at(0x338980u);
        gp_[ecx] = stack(0x14u);
        push(0x338984u, gp_[ecx]);
        push(0x338985u, gp_[edx]);
        at(0x338986u);
        gp_[ecx] = gp_[esi];
        push(0x338988u, 0x33898du);
        release_deferred_rows(dispatch);
        at(0x33898du);
        flags_.logic(gp_[eax], 1);
        store(0x33898fu, stack(0xfu), unsigned(!flags_.zf), 1);
        store(0x338994u, gp_[esi] + 0x6cu, gp_[ebx]);
    }

    template<class Dispatch>
    void lock_prefetch_pool(Dispatch &dispatch) {
        gp_[edi] = load(0x3389a0u, gp_[esi] + 0x10u);
        push(0x3389a3u, gp_[ebp]);
        gp_[ebp] = load(0x3389a4u, gp_[edi] + 0x3cu);
        const auto policy = load(0x3389a7u, gp_[ebp] + 0x20u, 1);
        flags_.minus(policy, gp_[ebx], 1);
        at(0x3389aau);
        if (flags_.zf || !other_thread(0x3389acu, 0x3389b1u, ebp))
            return;
        at(0x3389b6u);
        gp_[edx] = gp_[edi] + 0x44u;
        at(0x3389b9u);
        gp_[edi] = gp_[edx] + 0xcu;
        store(0x3389bcu, stack(0x14u), gp_[edi]);
        gp_[ecx] = load(0x3389c0u, stack(0x14u));
        at(0x3389c4u);
        gp_[eax] = 1u;
        native_replication_lock_detail::exchange_add(state_, 0x3389c9u);
        at(0x3389cdu);
        gp_[eax] = flags_.increment(gp_[eax], 4, false);
        const auto writers = load(0x3389ceu, gp_[edx] + 8u);
        flags_.minus(writers, gp_[ebx], 4);
        at(0x3389d1u);
        if (!greater()) {
            gp_[eax] = load(0x3389d3u, gp_[edi]);
            const auto limit = load(0x3389d5u, gp_[edx] + 4u);
            flags_.minus(gp_[eax], limit, 4);
            at(0x3389d8u);
            if (!greater())
                return;
        }
        push(0x3389dau, 0xffffffffu);
        at(0x3389dcu);
        gp_[ecx] = gp_[edx];
        push(0x3389deu, 0x3389e3u);
        dispatch(state_, 0x33a340u, 0x3389deu);
    }

    void resolve_prefetched_rows() {
        gp_[eax] = load(0x3389e3u, gp_[esi] + 0x70u);
        at(0x3389e6u);
        gp_[eax] = flags_.increment(gp_[eax], 4, true);
        store(0x3389e7u, gp_[esi] + 0x70u, gp_[eax]);
        at(0x3389eau);
        if (flags_.sf)
            return;
        at(0x3389ecu);
        do {
            gp_[ecx] = load(0x3389f0u, gp_[esi] + 0x64u);
            gp_[edi] = load(0x3389f3u, gp_[ecx] + gp_[eax] * 4u);
            gp_[eax] = load(0x3389f6u, gp_[esi] + 0xcu);
            gp_[edx] = load(0x3389f9u, gp_[eax] + 0x1cu);
            gp_[ecx] = load(0x3389fcu, gp_[esi] + 0x10u);
            at(0x3389ffu);
            gp_[edx] = flags_.increment(gp_[edx], 4, true);
            at(0x338a00u);
            gp_[edx] = ~gp_[edx];
            push(0x338a02u, gp_[eax]);
            at(0x338a03u);
            gp_[edx] = flags_.logic(gp_[edx] & gp_[edi], 4);
            push(0x338a05u, gp_[edx]);
            push(0x338a06u, 0x338a0bu);
            native_replication_descriptor_hash_detail::DescriptorHash{state_}.find_descriptor();
            at(0x338a0bu);
            flags_.minus(gp_[eax], gp_[ebx], 4);
            at(0x338a0du);
            if (flags_.zf) {
                store(0x338a2du, stack(0x13u), gp_[ebx], 1);
            } else {
                gp_[ecx] = load(0x338a0fu, gp_[esi] + 0x6cu);
                gp_[ebp] = load(0x338a12u, gp_[esi] + 0x60u);
                at(0x338a15u);
                gp_[edx] = gp_[ecx] * 3u;
                at(0x338a18u);
                gp_[edx] = gp_[ebp] + gp_[edx] * 4u;
                at(0x338a1cu);
                gp_[ecx] = flags_.increment(gp_[ecx], 4, false);
                store(0x338a1du, gp_[esi] + 0x6cu, gp_[ecx]);
                store(0x338a20u, gp_[edx], gp_[edi]);
                store(0x338a22u, gp_[edx] + 4u, gp_[eax]);
                gp_[eax] = load(0x338a25u, gp_[eax] + 0x28u);
                store(0x338a28u, gp_[edx] + 8u, gp_[eax]);
                at(0x338a2bu);
            }
            gp_[edx] = load(0x338a31u, gp_[esi] + 0x70u);
            at(0x338a34u);
            gp_[edx] = flags_.increment(gp_[edx], 4, true);
            at(0x338a35u);
            gp_[ecx] = gp_[edx];
            at(0x338a37u);
            flags_.minus(gp_[ecx], gp_[ebx], 4);
            store(0x338a39u, gp_[esi] + 0x70u, gp_[edx]);
            at(0x338a3cu);
            gp_[eax] = gp_[edx];
            at(0x338a3eu);
        } while (!less());
    }

    template<class Dispatch>
    void unlock_prefetch_pool(Dispatch &dispatch) {
        gp_[edi] = load(0x338a40u, gp_[esi] + 0x10u);
        gp_[ebp] = load(0x338a43u, gp_[edi] + 0x3cu);
        const auto policy = load(0x338a46u, gp_[ebp] + 0x20u, 1);
        flags_.minus(policy, gp_[ebx], 1);
        at(0x338a49u);
        if (!flags_.zf && other_thread(0x338a4bu, 0x338a50u, ebp)) {
            at(0x338a55u);
            gp_[edx] = gp_[edi] + 0x44u;
            at(0x338a58u);
            gp_[ecx] = gp_[edx] + 0xcu;
            store(0x338a5bu, stack(0x14u), gp_[ecx]);
            gp_[ecx] = load(0x338a5fu, stack(0x14u));
            at(0x338a63u);
            gp_[eax] = 0xffffffffu;
            native_replication_lock_detail::exchange_add(state_, 0x338a68u);
            at(0x338a6cu);
            gp_[eax] = flags_.increment(gp_[eax], 4, true);
            const auto readers = load(0x338a6du, gp_[edx] + 0x1cu);
            flags_.minus(readers, gp_[ebx], 4);
            at(0x338a70u);
            bool wake = greater();
            if (!wake) {
                const auto writers = load(0x338a72u, gp_[edx] + 0x14u);
                flags_.minus(writers, gp_[ebx], 4);
                at(0x338a75u);
                wake = greater();
            }
            if (wake) {
                at(0x338a77u);
                gp_[ecx] = gp_[edx];
                push(0x338a79u, 0x338a7eu);
                dispatch(state_, 0x33a0b0u, 0x338a79u);
            }
        }
        pop(0x338a7eu, ebp);
    }

    template<class Dispatch>
    void drain_prefetch_rows(Dispatch &dispatch) {
        push(0x338a86u, gp_[eax]);
        gp_[eax] = load(0x338a87u, gp_[esi] + 0x60u);
        at(0x338a8au);
        gp_[edx] = stack(0x14u);
        push(0x338a8eu, gp_[edx]);
        push(0x338a8fu, gp_[eax]);
        at(0x338a90u);
        gp_[ecx] = gp_[esi];
        push(0x338a92u, 0x338a97u);
        release_deferred_rows(dispatch);
        at(0x338a97u);
        flags_.logic(gp_[eax], 1);
        at(0x338a99u);
        if (!flags_.zf) {
            const auto prior = load(0x338a9bu, stack(0xfu), 1);
            flags_.minus(prior, gp_[ebx], 1);
            store(0x338a9fu, stack(0xfu), 1u, 1);
            at(0x338aa4u);
        }
        if (flags_.zf)
            store(0x338aa6u, stack(0xfu), gp_[ebx], 1);
        store(0x338aaau, gp_[esi] + 0x6cu, gp_[ebx]);
    }

    template<class Dispatch>
    void invoke_class_flush(Dispatch &dispatch) {
        at(0x338920u);
        gp_[esp] = flags_.minus(gp_[esp], 8u, 4);
        push(0x338923u, gp_[ebx]);
        push(0x338924u, gp_[esi]);
        at(0x338925u);
        gp_[esi] = gp_[ecx];
        push(0x338927u, gp_[edi]);
        gp_[edi] = load(0x338928u, gp_[esi] + 0x68u);
        state_.set(eax, load(0x33892bu, gp_[edi] + 0x20u, 1), 1, 0);
        at(0x33892eu);
        gp_[ebx] = flags_.logic(0, 4);
        at(0x338930u);
        flags_.minus(gp_[eax], gp_[ebx], 1);
        store(0x338932u, stack(0xfu), 1u, 1);
        at(0x338937u);
        if (!flags_.zf && other_thread(0x338939u, 0x33893eu))
            lock_class<true>(dispatch);

        gp_[eax] = load(0x33896cu, gp_[esi] + 0x6cu);
        at(0x33896fu);
        flags_.minus(gp_[eax], gp_[ebx], 4);
        store(0x338971u, gp_[esi] + 0x58u, gp_[ebx], 1);
        store(0x338974u, gp_[esi] + 0x5cu, 1u, 2);
        at(0x33897au);
        if (greater())
            drain_existing_rows(dispatch);
        const auto prefetch_count = load(0x338997u, gp_[esi] + 0x70u);
        flags_.minus(prefetch_count, gp_[ebx], 4);
        at(0x33899au);
        if (greater()) {
            lock_prefetch_pool(dispatch);
            resolve_prefetched_rows();
            unlock_prefetch_pool(dispatch);
        }
        gp_[eax] = load(0x338a7fu, gp_[esi] + 0x6cu);
        at(0x338a82u);
        flags_.minus(gp_[eax], gp_[ebx], 4);
        at(0x338a84u);
        if (greater())
            drain_prefetch_rows(dispatch);

        gp_[edi] = load(0x338aadu, gp_[esi] + 0x68u);
        const auto policy = load(0x338ab0u, gp_[edi] + 0x20u, 1);
        flags_.minus(policy, gp_[ebx], 1);
        at(0x338ab3u);
        if (!flags_.zf && other_thread(0x338ab5u, 0x338abau))
            unlock_class<true>(dispatch);
        state_.set(eax, load(0x338ae1u, stack(0xfu), 1), 1, 0);
        pop(0x338ae5u, edi);
        pop(0x338ae6u, esi);
        pop(0x338ae7u, ebx);
        at(0x338ae8u);
        gp_[esp] = flags_.plus(gp_[esp], 8u, 4);
        leave(0x338aebu);
    }

    template<class Dispatch>
    void compact_state(Dispatch &dispatch) {
        push(0x336260u, gp_[ebx]);
        push(0x336261u, gp_[esi]);
        at(0x336262u);
        gp_[esi] = gp_[ecx];
        state_.set(eax, load(0x336264u, gp_[esi] + 1u, 1), 1, 0);
        at(0x336267u);
        flags_.logic(gp_[eax], 1);
        at(0x336269u);
        state_.set(ebx, 1, 1, 0);
        at(0x33626bu);
        if (!flags_.zf) {
            gp_[eax] = load(0x33626du, gp_[esi] + 0xcu);
            push(0x336270u, gp_[edi]);
            at(0x336271u);
            gp_[edi] = flags_.logic(0, 4);
            at(0x336273u);
            flags_.logic(gp_[eax], 4);
            at(0x336275u);
            if (greater()) {
                at(0x336277u);
                do {
                    gp_[eax] = load(0x336280u, gp_[esi] + 0x34u);
                    gp_[ecx] = load(0x336283u, gp_[eax] + gp_[edi] * 4u);
                    push(0x336286u, 0x33628bu);
                    invoke_class_flush(dispatch);
                    at(0x33628bu);
                    flags_.logic(gp_[eax], 1);
                    at(0x33628du);
                    if (flags_.zf) {
                        at(0x33628fu);
                        state_.set(ebx, flags_.logic(0, 1), 1, 0);
                    }
                    gp_[eax] = load(0x336291u, gp_[esi] + 0xcu);
                    at(0x336294u);
                    gp_[edi] = flags_.increment(gp_[edi], 4, false);
                    at(0x336295u);
                    flags_.minus(gp_[edi], gp_[eax], 4);
                    at(0x336297u);
                } while (less());
            }
            gp_[eax] = load(0x336299u, stack(0x10u));
            gp_[ecx] = load(0x33629du, gp_[esi] + 0x50u);
            at(0x3362a0u);
            gp_[edx] = 0u - (gp_[eax] >> 31u);
            const auto stride = load(0x3362a1u, gp_[ecx] + 0x1cu);
            state_.quotient(stride, true);
            push(0x3362a4u, gp_[eax]);
            push(0x3362a5u, 0x3362aau);
            trim_reserve(dispatch);
            pop(0x3362aau, edi);
        }
        pop(0x3362abu, esi);
        at(0x3362acu);
        state_.set(eax, gp_[ebx], 1, 0);
        pop(0x3362aeu, ebx);
        leave(0x3362afu, 4u);
    }

public:
    explicit AllocatorCompaction(State &state) : state_(state) {}

    // 334610 is the allocator's public compaction method. The stock
    // exception frame is retained across regular and invalid-magic returns.
    template<class Dispatch>
    void run(Dispatch &&dispatch) {
        native_replication_allocator_frame_detail::enter(state_, 0x334610u, 0x4207b8u);
        const auto magic = load(0x334640u, gp_[ecx] + 0x28u);
        flags_.minus(magic, 0xdeadbeefu, 4);
        at(0x334647u);
        if (!flags_.zf) {
            store(0x334691u, gp_[ebp] - 4u, 0xffffffffu);
            at(0x334698u);
            state_.set(eax, flags_.logic(0, 1), 1, 0);
            native_replication_allocator_frame_detail::leave(state_, 0x33469au, 4u);
            return;
        }
        gp_[eax] = load(0x334649u, gp_[ebp] + 8u);
        push(0x33464cu, gp_[eax]);
        gp_[ecx] = load(0x33464du, gp_[ecx] + 0xcu);
        push(0x334650u, 0x334655u);
        compact_state(dispatch);
        at(0x334655u);
        flags_.logic(gp_[eax], 1);
        at(0x334657u);
        state_.set(eax, unsigned(!flags_.zf), 1, 0);
        store(0x33465au, gp_[ebp] - 4u, 0xffffffffu);
        native_replication_allocator_frame_detail::leave(state_, 0x334661u, 4u);
    }
};

} // namespace halo2::native_replication_allocator_compaction_detail
