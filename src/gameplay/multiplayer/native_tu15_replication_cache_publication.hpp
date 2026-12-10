#pragma once

#include "gameplay/multiplayer/native_tu15_replication_lock_abi.hpp"
#include "halo2/native_tu15_replication_lookup_fields.hpp"

namespace halo2::native_replication_cache_publication_detail {

using namespace native_object_tick_detail::boundary;

template<class State>
class CachePublication {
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

    struct PolicySites {
        std::uint32_t test, disabled, thread, compare, same_owner;
    };

    bool uses_foreign_policy(PolicySites sites) {
        at(sites.test);
        flags_.logic(gp_[eax], 1);
        at(sites.disabled);
        if (flags_.zf)
            return false;
        native_replication_lock_detail::read_thread_id(state_, sites.thread, sites.compare);
        const auto owner = load(sites.compare, gp_[edi] + 4u);
        flags_.minus(gp_[eax], owner, 4);
        at(sites.same_owner);
        return !flags_.zf;
    }

    template<class Dispatch>
    void acquire_write_policy(Dispatch &dispatch) {
        if (!uses_foreign_policy({0x3372e9u, 0x3372ebu, 0x3372edu, 0x3372f2u, 0x3372f5u}))
            return;
        at(0x3372f7u);
        gp_[edx] = gp_[esi] + 0x44u;
        at(0x3372fau);
        gp_[ecx] = gp_[edx] + 8u;
        store(0x3372fdu, stack(8u), gp_[ecx]);
        gp_[ecx] = load(0x337301u, stack(8u));
        at(0x337305u);
        gp_[eax] = 1u;
        native_replication_lock_detail::exchange_add(state_, 0x33730au);
        at(0x33730eu);
        gp_[eax] = flags_.increment(gp_[eax], 4, false);
        const auto readers = load(0x33730fu, gp_[edx] + 0xcu);
        flags_.minus(readers, 1u, 4);
        at(0x337313u);
        if (flags_.zf)
            return;
        push(0x337315u, 0xffffffffu);
        at(0x337317u);
        gp_[ecx] = gp_[edx];
        push(0x337319u, 0x33731eu);
        dispatch(state_, 0x33a240u, 0x337319u);
    }

    void publish_if_current() {
        gp_[edx] = load(0x33731eu, stack(0x14u));
        gp_[eax] = load(0x337322u, stack(0x18u));
        const auto generation = load(0x337326u, gp_[edx] + 0x28u);
        flags_.minus(gp_[eax], generation, 4);
        at(0x337329u);
        if (!flags_.zf)
            return;
        gp_[eax] = load(0x33732bu, gp_[esi] + 0x1cu);
        gp_[ecx] = load(0x33732eu, stack(0x10u));
        at(0x337332u);
        gp_[eax] = ~gp_[eax];
        at(0x337334u);
        gp_[eax] = flags_.logic(gp_[eax] & gp_[ecx], 4);
        gp_[ecx] = load(0x337336u, gp_[esi] + 0x28u);
        at(0x337339u);
        gp_[edi] = gp_[eax];
        at(0x33733bu);
        gp_[edi] = flags_.product(gp_[edi], native_replication_lookup_fields::hash_multiplier);
        at(0x337341u);
        gp_[edi] = flags_.right(gp_[edi], gp_[ecx] & 0xffu, 4, false);
        const auto bucket_mask = load(0x337343u, gp_[esi] + 0x24u);
        gp_[edi] = flags_.logic(gp_[edi] & bucket_mask, 4);
        gp_[ecx] = load(0x337346u, gp_[esi] + 0x34u);
        at(0x337349u);
        gp_[ecx] += gp_[edi] * 8u;
        store(0x33734cu, gp_[ecx], gp_[eax]);
        store(0x33734eu, gp_[ecx] + 4u, gp_[edx]);
    }

    template<class Dispatch>
    void wake_waiting_threads(Dispatch &dispatch) {
        gp_[eax] = load(0x3373bau, gp_[edx] + 0x1cu);
        at(0x3373bdu);
        flags_.logic(gp_[eax], 4);
        at(0x3373bfu);
        if (flags_.zf || flags_.sf != flags_.of) {
            gp_[eax] = load(0x3373c1u, gp_[edx] + 0x14u);
            at(0x3373c4u);
            flags_.logic(gp_[eax], 4);
            at(0x3373c6u);
            if (flags_.zf || flags_.sf != flags_.of)
                return;
        }
        at(0x3373c8u);
        gp_[ecx] = gp_[edx];
        push(0x3373cau, 0x3373cfu);
        dispatch(state_, 0x33a0b0u, 0x3373cau);
    }

    template<class Dispatch>
    void release_after_publication(Dispatch &dispatch) {
        gp_[edi] = load(0x337351u, gp_[esi] + 0x3cu);
        state_.set(eax, load(0x337354u, gp_[edi] + 0x20u, 1), 1, 0);
        if (!uses_foreign_policy({0x337357u, 0x337359u, 0x33735bu, 0x337360u, 0x337363u}))
            return;
        at(0x337365u);
        gp_[edx] = gp_[esi] + 0x44u;
        at(0x337368u);
        gp_[eax] = gp_[edx] + 8u;
        store(0x33736bu, stack(0x14u), gp_[eax]);
        gp_[ecx] = load(0x33736fu, stack(0x14u));
        at(0x337373u);
        gp_[eax] = 0xffffffffu;
        native_replication_lock_detail::exchange_add(state_, 0x337378u);
        at(0x33737cu);
        gp_[eax] = flags_.increment(gp_[eax], 4, true);
        at(0x33737du);
        gp_[ecx] = gp_[edx] + 0xcu;
        store(0x337380u, stack(0x14u), gp_[ecx]);
        gp_[ecx] = load(0x337384u, stack(0x14u));
        at(0x337388u);
        gp_[eax] = 0xffffffffu;
        native_replication_lock_detail::exchange_add(state_, 0x33738du);
        at(0x337391u);
        gp_[eax] = flags_.increment(gp_[eax], 4, true);
        at(0x337392u);
        wake_waiting_threads(dispatch);
    }

    template<class Dispatch>
    void release_without_publication(Dispatch &dispatch) {
        if (!uses_foreign_policy({0x337394u, 0x337396u, 0x337398u, 0x33739du, 0x3373a0u}))
            return;
        at(0x3373a2u);
        gp_[edx] = gp_[esi] + 0x44u;
        at(0x3373a5u);
        gp_[eax] = gp_[edx] + 0xcu;
        store(0x3373a8u, stack(0x14u), gp_[eax]);
        gp_[ecx] = load(0x3373acu, stack(0x14u));
        at(0x3373b0u);
        gp_[eax] = 0xffffffffu;
        native_replication_lock_detail::exchange_add(state_, 0x3373b5u);
        at(0x3373b9u);
        gp_[eax] = flags_.increment(gp_[eax], 4, true);
        wake_waiting_threads(dispatch);
    }

public:
    explicit CachePublication(State &state) : state_(state) {}

    // 3372D0 validates the descriptor generation before publishing its
    // hashed key. Original wait and wake services own their suspension.
    template<class Dispatch>
    void run(Dispatch &&dispatch) {
        push(0x3372d0u, gp_[ecx]);
        push(0x3372d1u, gp_[esi]);
        at(0x3372d2u);
        gp_[esi] = gp_[ecx];
        gp_[eax] = load(0x3372d4u, gp_[esi] + 0x20u);
        gp_[ecx] = load(0x3372d7u, gp_[esi] + 0x2cu);
        push(0x3372dau, gp_[edi]);
        gp_[edi] = load(0x3372dbu, gp_[esi] + 0x3cu);
        at(0x3372deu);
        flags_.minus(gp_[eax], gp_[ecx], 4);
        state_.set(eax, load(0x3372e0u, gp_[edi] + 0x20u, 1), 1, 0);
        at(0x3372e3u);
        if (flags_.sf != flags_.of) {
            release_without_publication(dispatch);
        } else {
            acquire_write_policy(dispatch);
            publish_if_current();
            release_after_publication(dispatch);
        }
        pop(0x3373cfu, edi);
        pop(0x3373d0u, esi);
        pop(0x3373d1u, ecx);
        at(0x3373d2u);
        (void)state_.pop();
        gp_[esp] += 12u;
    }
};

} // namespace halo2::native_replication_cache_publication_detail
