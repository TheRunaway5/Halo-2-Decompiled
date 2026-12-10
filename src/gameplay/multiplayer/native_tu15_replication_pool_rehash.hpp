#pragma once

#include "gameplay/multiplayer/native_tu15_replication_lock_abi.hpp"
#include "gameplay/multiplayer/native_tu15_replication_rehash_migration.hpp"
#include "gameplay/multiplayer/native_tu15_replication_rehash_sizing.hpp"
#include "gameplay/multiplayer/native_tu15_replication_rehash_table_storage.hpp"

namespace halo2::native_replication_pool_rehash_detail {

using namespace native_object_tick_detail::boundary;

template<class State>
class PoolRehash {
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

    bool greater() const { return !flags_.zf && flags_.sf == flags_.of; }

    bool lock_rehash() {
        gp_[eax] = load(0x337b50u, state_.fs_base);
        push(0x337b56u, 0xffffffffu);
        push(0x337b58u, 0x3801c7u);
        push(0x337b5du, gp_[eax]);
        store(0x337b5eu, state_.fs_base, gp_[esp]);
        at(0x337b65u);
        gp_[esp] = flags_.minus(gp_[esp], 0x24u, 4);
        push(0x337b68u, gp_[esi]);
        at(0x337b69u);
        gp_[esi] = gp_[ecx];
        state_.set(eax, load(0x337b6bu, gp_[esi] + 0x11u, 1), 1, 0);
        at(0x337b6eu);
        flags_.logic(gp_[eax], 1);
        at(0x337b70u);
        if (flags_.zf)
            return false;
        at(0x337b76u);
        gp_[eax] = gp_[esi] + 0x64u;
        store(0x337b79u, stack(0x20u), gp_[eax]);
        at(0x337b7du);
        gp_[eax] = flags_.plus(gp_[eax], 0xcu, 4);
        store(0x337b80u, stack(0x14u), gp_[eax]);
        gp_[ecx] = load(0x337b84u, stack(0x14u));
        at(0x337b88u);
        gp_[edx] = 1u;
        at(0x337b8du);
        gp_[eax] = 0;
        native_replication_lock_detail::exchange_lock_word<true>(state_, 0x337b92u);
        at(0x337b96u);
        flags_.logic(gp_[eax], 4);
        at(0x337b98u);
        state_.set(eax, unsigned(flags_.zf), 1, 0);
        at(0x337b9bu);
        flags_.logic(gp_[eax], 1);
        at(0x337b9du);
        return !flags_.zf;
    }

    bool is_other_thread(std::uint32_t read_thread, std::uint32_t compare, unsigned policy) {
        native_replication_lock_detail::read_thread_id(state_, read_thread, compare);
        const auto owner = load(compare, gp_[policy] + 4u);
        flags_.minus(gp_[eax], owner, 4);
        at(compare + 3u);
        return !flags_.zf;
    }

    // Both writer-release sites use identical operations with different
    // stack locals. The wait policy belongs to the actual scheduler owner.
    template<class Dispatch>
    void release_pool_writer(Dispatch &dispatch, std::uint32_t entry, unsigned local) {
        at(entry);
        gp_[edx] = gp_[esi] + 0x44u;
        at(entry + 3u);
        gp_[eax] = gp_[edx] + 8u;
        store(entry + 6u, stack(local), gp_[eax]);
        gp_[ecx] = load(entry + 0xau, stack(local));
        at(entry + 0xeu);
        gp_[eax] = 0xffffffffu;
        native_replication_lock_detail::exchange_add(state_, entry + 0x13u);
        at(entry + 0x17u);
        gp_[eax] = flags_.increment(gp_[eax], 4, true);
        at(entry + 0x18u);
        gp_[ecx] = gp_[edx] + 0xcu;
        store(entry + 0x1bu, stack(local), gp_[ecx]);
        gp_[ecx] = load(entry + 0x1fu, stack(local));
        at(entry + 0x23u);
        gp_[eax] = 0xffffffffu;
        native_replication_lock_detail::exchange_add(state_, entry + 0x28u);
        at(entry + 0x2cu);
        gp_[eax] = flags_.increment(gp_[eax], 4, true);
        gp_[eax] = load(entry + 0x2du, gp_[edx] + 0x1cu);
        at(entry + 0x30u);
        flags_.logic(gp_[eax], 4);
        at(entry + 0x32u);
        if (!greater()) {
            gp_[eax] = load(entry + 0x34u, gp_[edx] + 0x14u);
            at(entry + 0x37u);
            flags_.logic(gp_[eax], 4);
            at(entry + 0x39u);
            if (!greater())
                return;
        }
        at(entry + 0x3bu);
        gp_[ecx] = gp_[edx];
        push(entry + 0x3du, entry + 0x42u);
        dispatch(state_, 0x33a0b0u, entry + 0x3du);
    }

    template<class Dispatch>
    void before_allocate(Dispatch &dispatch) {
        gp_[eax] = load(0x337c41u, gp_[esi] + 0x3cu);
        state_.set(ecx, load(0x337c44u, gp_[eax] + 0x20u, 1), 1, 0);
        at(0x337c47u);
        flags_.logic(gp_[ecx], 1);
        store(0x337c49u, stack(0x20u), gp_[eax]);
        at(0x337c4du);
        if (flags_.zf)
            return;
        native_replication_lock_detail::read_thread_id(state_, 0x337c4fu, 0x337c54u);
        gp_[ecx] = load(0x337c54u, stack(0x20u));
        const auto owner = load(0x337c58u, gp_[ecx] + 4u);
        flags_.minus(gp_[eax], owner, 4);
        at(0x337c5bu);
        if (!flags_.zf)
            release_pool_writer(dispatch, 0x337c5du, 0x20u);
    }

    template<class Dispatch>
    void before_publish(Dispatch &dispatch) {
        gp_[ebx] = load(0x337d24u, gp_[esi] + 0x3cu);
        state_.set(eax, load(0x337d27u, gp_[ebx] + 0x20u, 1), 1, 0);
        at(0x337d2au);
        flags_.logic(gp_[eax], 1);
        at(0x337d2cu);
        if (flags_.zf || !is_other_thread(0x337d2eu, 0x337d33u, ebx))
            return;
        at(0x337d38u);
        gp_[edx] = gp_[esi] + 0x44u;
        at(0x337d3bu);
        gp_[ebx] = gp_[edx] + 0xcu;
        store(0x337d3eu, stack(0x20u), gp_[ebx]);
        gp_[ecx] = load(0x337d42u, stack(0x20u));
        at(0x337d46u);
        gp_[eax] = 1u;
        native_replication_lock_detail::exchange_add(state_, 0x337d4bu);
        at(0x337d4fu);
        gp_[eax] = flags_.increment(gp_[eax], 4, false);
        at(0x337d50u);
        gp_[eax] = gp_[edx] + 8u;
        store(0x337d53u, stack(0x20u), gp_[eax]);
        gp_[ecx] = load(0x337d57u, stack(0x20u));
        at(0x337d5bu);
        gp_[eax] = 1u;
        native_replication_lock_detail::exchange_add(state_, 0x337d60u);
        at(0x337d64u);
        gp_[eax] = flags_.increment(gp_[eax], 4, false);
        const auto writers = load(0x337d65u, gp_[ebx]);
        flags_.minus(writers, 1u, 4);
        at(0x337d68u);
        if (flags_.zf)
            return;
        push(0x337d6au, 0xffffffffu);
        at(0x337d6cu);
        gp_[ecx] = gp_[edx];
        push(0x337d6eu, 0x337d73u);
        dispatch(state_, 0x33a240u, 0x337d6eu);
    }

    template<class Dispatch>
    void after_publish(Dispatch &dispatch) {
        gp_[edi] = load(0x337e7cu, gp_[esi] + 0x3cu);
        state_.set(eax, load(0x337e7fu, gp_[edi] + 0x20u, 1), 1, 0);
        at(0x337e82u);
        flags_.logic(gp_[eax], 1);
        at(0x337e84u);
        if (!flags_.zf && is_other_thread(0x337e86u, 0x337e8bu, edi))
            release_pool_writer(dispatch, 0x337e90u, 0x24u);
    }

    template<class Dispatch>
    void after_retire(Dispatch &dispatch) {
        gp_[edi] = load(0x337f00u, gp_[esi] + 0x3cu);
        state_.set(eax, load(0x337f03u, gp_[edi] + 0x20u, 1), 1, 0);
        at(0x337f06u);
        flags_.logic(gp_[eax], 1);
        at(0x337f08u);
        if (flags_.zf || !is_other_thread(0x337f0au, 0x337f0fu, edi))
            return;
        at(0x337f14u);
        gp_[esi] = flags_.plus(gp_[esi], 0x44u, 4);
        at(0x337f17u);
        gp_[edx] = gp_[esi] + 0xcu;
        store(0x337f1au, stack(0x28u), gp_[edx]);
        gp_[ecx] = load(0x337f1eu, stack(0x28u));
        at(0x337f22u);
        gp_[eax] = 1u;
        native_replication_lock_detail::exchange_add(state_, 0x337f27u);
        at(0x337f2bu);
        gp_[eax] = flags_.increment(gp_[eax], 4, false);
        at(0x337f2cu);
        gp_[ecx] = gp_[esi] + 8u;
        store(0x337f2fu, stack(0x28u), gp_[ecx]);
        gp_[ecx] = load(0x337f33u, stack(0x28u));
        at(0x337f37u);
        gp_[eax] = 1u;
        native_replication_lock_detail::exchange_add(state_, 0x337f3cu);
        at(0x337f40u);
        gp_[eax] = flags_.increment(gp_[eax], 4, false);
        const auto writers = load(0x337f41u, gp_[edx]);
        flags_.minus(writers, 1u, 4);
        at(0x337f44u);
        if (flags_.zf)
            return;
        push(0x337f46u, 0xffffffffu);
        at(0x337f48u);
        gp_[ecx] = gp_[esi];
        push(0x337f4au, 0x337f4fu);
        dispatch(state_, 0x33a240u, 0x337f4au);
        at(0x337f4fu);
    }

    template<class Dispatch>
    void unlock_rehash(Dispatch &dispatch) {
        gp_[edx] = load(0x337f55u, stack(0x2cu));
        at(0x337f59u);
        gp_[eax] = gp_[edx] + 0xcu;
        store(0x337f5cu, stack(0x2cu), gp_[eax]);
        gp_[ecx] = load(0x337f60u, stack(0x2cu));
        at(0x337f64u);
        gp_[eax] = 0;
        native_replication_lock_detail::exchange_lock_word<false>(state_, 0x337f69u);
        gp_[eax] = load(0x337f6cu, gp_[edx] + 0x10u);
        at(0x337f6fu);
        flags_.logic(gp_[eax], 4);
        pop(0x337f71u, edi);
        pop(0x337f72u, ebp);
        pop(0x337f73u, ebx);
        at(0x337f74u);
        if (greater()) {
            at(0x337f76u);
            gp_[ecx] = gp_[edx];
            push(0x337f78u, 0x337f7du);
            dispatch(state_, 0x3350d0u, 0x337f78u);
        }
    }

    void leave_rehash() {
        gp_[ecx] = load(0x337f7du, stack(0x28u));
        pop(0x337f81u, esi);
        store(0x337f82u, state_.fs_base, gp_[ecx]);
        at(0x337f89u);
        gp_[esp] = flags_.plus(gp_[esp], 0x30u, 4);
        at(0x337f8cu);
        (void)state_.pop();
    }

public:
    explicit PoolRehash(State &state) : state_(state) {}

    // 337B50 owns the exclusive rehash lock and temporarily yields the
    // caller's pool-writer lock around arena allocation and retirement.
    template<class Dispatch>
    void run(Dispatch &&dispatch) {
        if (lock_rehash()) {
            native_replication_rehash_sizing_detail::RehashSizing sizing{state_};
            if (sizing.prepare_after_lock(dispatch)) {
                before_allocate(dispatch);
                native_replication_rehash_table_storage_detail::RehashTableStorage tables{state_};
                tables.allocate_and_initialize(dispatch);
                before_publish(dispatch);
                if (native_replication_rehash_migration_detail::RehashMigration{state_}.publish_and_migrate()) {
                    after_publish(dispatch);
                    tables.release_old_tables(dispatch);
                    after_retire(dispatch);
                } else {
                    store(0x337f51u, gp_[esi] + 0x11u, 0, 1);
                }
            }
            unlock_rehash(dispatch);
        }
        leave_rehash();
    }
};

} // namespace halo2::native_replication_pool_rehash_detail
