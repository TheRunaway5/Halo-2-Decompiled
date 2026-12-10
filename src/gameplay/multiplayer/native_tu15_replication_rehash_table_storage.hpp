#pragma once

#include "gameplay/multiplayer/native_tu15_replication_arena_pages.hpp"
#include "gameplay/multiplayer/native_tu15_replication_descriptor_initialization.hpp"

namespace halo2::native_replication_rehash_table_storage_detail {

using namespace native_object_tick_detail::boundary;

template<class State>
class RehashTableStorage {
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
        physics_step_detail::w(state_.memory, state_.observe, site, address, 4, value);
    }

    void push(std::uint32_t site, std::uint32_t value) {
        at(site);
        native_two_bone_solve::push_word(state_, site, value);
    }

    bool greater() const { return !flags_.zf && flags_.sf == flags_.of; }
    bool less() const { return flags_.sf != flags_.of; }

    void initialize_new_buckets() {
        gp_[eax] = load(0x337cbfu, stack(0x18u));
        at(0x337cc3u);
        gp_[ebx] = flags_.logic(0, 4);
        at(0x337cc5u);
        flags_.logic(gp_[eax], 4);
        store(0x337cc7u, stack(0x20u), gp_[ebx]);
        at(0x337ccbu);
        if (greater()) {
            at(0x337ccdu);
            native_replication_descriptor_initialization_detail::DescriptorInitialization lists{state_};
            do {
                at(0x337cd0u);
                gp_[ecx] = gp_[edi] + gp_[ebx] * 8u;
                store(0x337cd3u, stack(0x30u), gp_[ecx]);
                at(0x337cd7u);
                flags_.logic(gp_[ecx], 4);
                store(0x337cd9u, stack(0x3cu), 0);
                at(0x337ce1u);
                if (!flags_.zf) {
                    push(0x337ce3u, 0x337ce8u);
                    lists.construct_list();
                }
                gp_[eax] = load(0x337ce8u, stack(0x18u));
                at(0x337cecu);
                gp_[ebx] = flags_.increment(gp_[ebx], 4, false);
                at(0x337cedu);
                flags_.minus(gp_[ebx], gp_[eax], 4);
                store(0x337cefu, stack(0x3cu), 0xffffffffu);
                store(0x337cf7u, stack(0x20u), gp_[ebx]);
                at(0x337cfbu);
            } while (less());
            gp_[ecx] = load(0x337cfdu, stack(0x1cu));
        }
        at(0x337d01u);
        gp_[eax] = flags_.logic(0, 4);
        at(0x337d03u);
        flags_.logic(gp_[ebp], 4);
        at(0x337d05u);
        if (!greater())
            return;
        at(0x337d07u);
        do {
            store(0x337d10u, gp_[ecx] + gp_[eax] * 8u, 0xffffffffu);
            store(0x337d17u, gp_[ecx] + gp_[eax] * 8u + 4u, 0xffffffffu);
            at(0x337d1fu);
            gp_[eax] = flags_.increment(gp_[eax], 4, false);
            at(0x337d20u);
            flags_.minus(gp_[eax], gp_[ebp], 4);
            at(0x337d22u);
        } while (less());
    }

public:
    explicit RehashTableStorage(State &state) : state_(state) {}

    // 337C9F allocates one arena span for the two replacement tables.
    template<class Dispatch>
    void allocate_and_initialize(Dispatch &&dispatch) {
        gp_[ecx] = load(0x337c9fu, gp_[esi] + 0x38u);
        gp_[edx] = load(0x337ca2u, gp_[ecx]);
        push(0x337ca4u, 0);
        at(0x337ca6u);
        gp_[eax] = gp_[ebx] + gp_[ebp] * 8u;
        push(0x337ca9u, gp_[eax]);
        push(0x337caau, gp_[edi]);
        native_replication_arena_pages_detail::ArenaPages{state_}.template invoke_provider<true>(
            dispatch, 0x337cabu, 0x337caeu, gp_[edx]);
        at(0x337caeu);
        gp_[edi] = gp_[eax];
        at(0x337cb0u);
        flags_.logic(gp_[edi], 4);
        at(0x337cb2u);
        gp_[ecx] = gp_[ebx] + gp_[edi];
        store(0x337cb5u, stack(0x24u), gp_[edi]);
        store(0x337cb9u, stack(0x1cu), gp_[ecx]);
        at(0x337cbdu);
        if (!flags_.zf)
            initialize_new_buckets();
    }

    // 337ED2 resets the retired bucket links before releasing the old span.
    template<class Dispatch>
    void release_old_tables(Dispatch &&dispatch) {
        at(0x337ed2u);
        flags_.logic(gp_[ebx], 4);
        at(0x337ed4u);
        if (greater()) {
            gp_[edi] = load(0x337ed6u, stack(0x20u));
            at(0x337edau);
            do {
                at(0x337ee0u);
                gp_[ecx] = gp_[edi];
                push(0x337ee2u, 0x337ee7u);
                store(0x339080u, gp_[ecx] + 4u, 0);
                store(0x339087u, gp_[ecx], 0);
                at(0x33908du);
                (void)state_.pop();
                at(0x337ee7u);
                gp_[edi] = flags_.plus(gp_[edi], 8u, 4);
                at(0x337eeau);
                gp_[ebx] = flags_.increment(gp_[ebx], 4, true);
                at(0x337eebu);
            } while (!flags_.zf);
        }
        gp_[eax] = load(0x337eedu, stack(0x28u));
        gp_[ecx] = load(0x337ef1u, gp_[esi] + 0x38u);
        gp_[edx] = load(0x337ef4u, gp_[ecx]);
        push(0x337ef6u, 0);
        push(0x337ef8u, gp_[eax]);
        gp_[eax] = load(0x337ef9u, stack(0x28u));
        push(0x337efdu, gp_[eax]);
        native_replication_arena_pages_detail::ArenaPages{state_}.template invoke_provider<false>(
            dispatch, 0x337efeu, 0x337f00u, gp_[edx]);
    }
};

} // namespace halo2::native_replication_rehash_table_storage_detail
