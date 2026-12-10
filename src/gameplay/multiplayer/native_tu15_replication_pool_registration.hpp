#pragma once

#include "gameplay/multiplayer/native_tu15_replication_descriptor_reclamation.hpp"
#include "gameplay/multiplayer/native_tu15_replication_pool_rehash.hpp"

namespace halo2::native_replication_pool_registration_detail {

using namespace native_object_tick_detail::boundary;

template<class State>
class PoolRegistration {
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

    void leave(std::uint32_t site) {
        at(site);
        (void)state_.pop();
        gp_[esp] += 4u;
    }

    bool greater() const { return !flags_.zf && flags_.sf == flags_.of; }
    bool less() const { return flags_.sf != flags_.of; }

    template<class Dispatch>
    void enter_registration(Dispatch &dispatch) {
        at(0x337f90u);
        gp_[esp] = flags_.minus(gp_[esp], 8u, 4);
        push(0x337f93u, gp_[ebx]);
        push(0x337f94u, gp_[ebp]);
        push(0x337f95u, gp_[esi]);
        at(0x337f96u);
        gp_[esi] = gp_[ecx];
        gp_[ebx] = load(0x337f98u, gp_[esi] + 0x3cu);
        state_.set(eax, load(0x337f9bu, gp_[ebx] + 0x20u, 1), 1, 0);
        at(0x337f9eu);
        flags_.logic(gp_[eax], 1);
        push(0x337fa0u, gp_[edi]);
        gp_[edi] = load(0x337fa1u, stack(0x1cu));
        gp_[ebp] = load(0x337fa5u, gp_[edi] + 0x20u);
        store(0x337fa8u, stack(0x14u), gp_[ebp]);
        at(0x337facu);
        if (flags_.zf)
            return;
        native_replication_lock_detail::read_thread_id(state_, 0x337faeu, 0x337fb3u);
        const auto owner = load(0x337fb3u, gp_[ebx] + 4u);
        flags_.minus(gp_[eax], owner, 4);
        at(0x337fb6u);
        if (flags_.zf)
            return;
        at(0x337fb8u);
        gp_[edx] = gp_[esi] + 0x44u;
        at(0x337fbbu);
        gp_[ebx] = gp_[edx] + 0xcu;
        store(0x337fbeu, stack(0x10u), gp_[ebx]);
        gp_[ecx] = load(0x337fc2u, stack(0x10u));
        at(0x337fc6u);
        gp_[eax] = 1u;
        native_replication_lock_detail::exchange_add(state_, 0x337fcbu);
        at(0x337fcfu);
        gp_[eax] = flags_.increment(gp_[eax], 4, false);
        at(0x337fd0u);
        gp_[eax] = gp_[edx] + 8u;
        store(0x337fd3u, stack(0x10u), gp_[eax]);
        gp_[ecx] = load(0x337fd7u, stack(0x10u));
        at(0x337fdbu);
        gp_[eax] = 1u;
        native_replication_lock_detail::exchange_add(state_, 0x337fe0u);
        at(0x337fe4u);
        gp_[eax] = flags_.increment(gp_[eax], 4, false);
        const auto writers = load(0x337fe5u, gp_[ebx]);
        flags_.minus(writers, 1u, 4);
        at(0x337fe8u);
        if (flags_.zf)
            return;
        push(0x337feau, 0xffffffffu);
        at(0x337fecu);
        gp_[ecx] = gp_[edx];
        push(0x337feeu, 0x337ff3u);
        dispatch(state_, 0x33a240u, 0x337feeu);
    }

    void insert_hash_link() {
        gp_[ecx] = load(0x337ff3u, gp_[esi] + 0xcu);
        state_.set(eax, load(0x337ff6u, gp_[esi] + 0x10u, 1), 1, 0);
        at(0x337ff9u);
        gp_[edx] = gp_[ebp];
        at(0x337ffbu);
        gp_[edx] = flags_.product(gp_[edx], native_replication_lookup_fields::hash_multiplier);
        at(0x338001u);
        gp_[edx] = flags_.right(gp_[edx], gp_[ecx] & 0xffu, 4, false);
        const auto bucket_mask = load(0x338003u, gp_[esi] + 8u);
        gp_[edx] = flags_.logic(gp_[edx] & bucket_mask, 4);
        at(0x338006u);
        flags_.logic(gp_[eax], 1);
        gp_[eax] = load(0x338008u, gp_[esi] + 0x30u);
        at(0x33800bu);
        gp_[ecx] = gp_[eax] + gp_[edx] * 8u;
        push(0x33800eu, gp_[ecx]);
        at(0x33800fu);
        gp_[ecx] = gp_[edi] + native_replication_lookup_fields::descriptor_link_offset(false);
        at(0x338012u);
        if (!flags_.zf) {
            at(0x338014u);
            gp_[ecx] = gp_[edi] + native_replication_lookup_fields::descriptor_link_offset(true);
        }
        push(0x338017u, 0x33801cu);
        native_replication_descriptor_reclamation_detail::DescriptorReclamation{state_}.append_node();
    }

    void publish_fast_buckets() {
        gp_[edx] = load(0x33801cu, gp_[esi] + 0x20u);
        const auto threshold = load(0x33801fu, gp_[esi] + 0x2cu);
        flags_.minus(gp_[edx], threshold, 4);
        at(0x338022u);
        if (less())
            return;
        gp_[edi] = load(0x338024u, gp_[edi] + 0x34u);
        gp_[ebx] = load(0x338027u, gp_[edi] + 0x1cu);
        gp_[eax] = load(0x33802au, gp_[esi] + 0x1cu);
        at(0x33802du);
        flags_.minus(gp_[ebx], gp_[eax], 4);
        at(0x33802fu);
        if (!greater()) {
            at(0x338031u);
            gp_[ebx] = gp_[eax] + 1u;
        }
        gp_[eax] = load(0x338034u, gp_[edi] + 0x24u);
        at(0x338037u);
        gp_[edx] = flags_.logic(0, 4);
        at(0x338039u);
        flags_.logic(gp_[eax], 4);
        at(0x33803bu);
        if (!greater())
            return;
        at(0x33803du);
        for (;;) {
            gp_[ecx] = load(0x338043u, gp_[esi] + 0x1cu);
            at(0x338046u);
            gp_[eax] = gp_[edx] + gp_[ebp];
            at(0x338049u);
            gp_[ecx] = ~gp_[ecx];
            at(0x33804bu);
            gp_[eax] = flags_.logic(gp_[eax] & gp_[ecx], 4);
            gp_[ecx] = load(0x33804du, gp_[esi] + 0x28u);
            at(0x338050u);
            gp_[ebp] = gp_[eax];
            at(0x338052u);
            gp_[ebp] = flags_.product(gp_[ebp], native_replication_lookup_fields::hash_multiplier);
            at(0x338058u);
            gp_[ebp] = flags_.right(gp_[ebp], gp_[ecx] & 0xffu, 4, false);
            gp_[ecx] = load(0x33805au, gp_[esi] + 0x24u);
            at(0x33805du);
            gp_[edx] = flags_.plus(gp_[edx], gp_[ebx], 4);
            at(0x33805fu);
            gp_[ebp] = flags_.logic(gp_[ebp] & gp_[ecx], 4);
            gp_[ecx] = load(0x338061u, gp_[esi] + 0x34u);
            at(0x338064u);
            gp_[ecx] += gp_[ebp] * 8u;
            store(0x338067u, gp_[ecx], gp_[eax]);
            gp_[eax] = load(0x338069u, stack(0x1cu));
            store(0x33806du, gp_[ecx] + 4u, gp_[eax]);
            const auto span = load(0x338070u, gp_[edi] + 0x24u);
            flags_.minus(gp_[edx], span, 4);
            at(0x338073u);
            if (!less())
                return;
            gp_[ebp] = load(0x33803fu, stack(0x14u));
        }
    }

    template<class Dispatch>
    void count_new_descriptor(Dispatch &dispatch) {
        gp_[eax] = load(0x338075u, gp_[esi] + 0x78u);
        gp_[ecx] = load(0x338078u, gp_[esi] + 4u);
        at(0x33807bu);
        gp_[eax] = flags_.increment(gp_[eax], 4, false);
        store(0x33807cu, gp_[esi] + 0x78u, gp_[eax]);
        at(0x33807fu);
        gp_[edi] = gp_[eax];
        at(0x338081u);
        gp_[eax] = gp_[ecx];
        at(0x338083u);
        gp_[edx] = 0u - (gp_[eax] >> 31u);
        at(0x338084u);
        gp_[edx] = flags_.logic(gp_[edx] & 3u, 4);
        at(0x338087u);
        gp_[eax] = flags_.plus(gp_[eax], gp_[edx], 4);
        at(0x338089u);
        gp_[eax] = flags_.right(gp_[eax], 2u, 4, true);
        at(0x33808cu);
        gp_[eax] = flags_.plus(gp_[eax], gp_[edi], 4);
        at(0x33808eu);
        flags_.minus(gp_[eax], gp_[ecx], 4);
        at(0x338090u);
        if (!greater())
            return;
        at(0x338092u);
        gp_[ecx] = gp_[esi];
        push(0x338094u, 0x338099u);
        native_replication_pool_rehash_detail::PoolRehash{state_}.run(dispatch);
    }

    template<class Dispatch>
    void release_registration(Dispatch &dispatch) {
        gp_[edi] = load(0x338099u, gp_[esi] + 0x3cu);
        state_.set(eax, load(0x33809cu, gp_[edi] + 0x20u, 1), 1, 0);
        at(0x33809fu);
        flags_.logic(gp_[eax], 1);
        at(0x3380a1u);
        if (flags_.zf)
            return;
        native_replication_lock_detail::read_thread_id(state_, 0x3380a3u, 0x3380a8u);
        const auto owner = load(0x3380a8u, gp_[edi] + 4u);
        flags_.minus(gp_[eax], owner, 4);
        at(0x3380abu);
        if (flags_.zf)
            return;
        at(0x3380adu);
        gp_[esi] = flags_.plus(gp_[esi], 0x44u, 4);
        at(0x3380b0u);
        gp_[ecx] = gp_[esi] + 8u;
        store(0x3380b3u, stack(0x1cu), gp_[ecx]);
        gp_[ecx] = load(0x3380b7u, stack(0x1cu));
        at(0x3380bbu);
        gp_[eax] = 0xffffffffu;
        native_replication_lock_detail::exchange_add(state_, 0x3380c0u);
        at(0x3380c4u);
        gp_[eax] = flags_.increment(gp_[eax], 4, true);
        at(0x3380c5u);
        gp_[edx] = gp_[esi] + 0xcu;
        store(0x3380c8u, stack(0x1cu), gp_[edx]);
        gp_[ecx] = load(0x3380ccu, stack(0x1cu));
        at(0x3380d0u);
        gp_[eax] = 0xffffffffu;
        native_replication_lock_detail::exchange_add(state_, 0x3380d5u);
        at(0x3380d9u);
        gp_[eax] = flags_.increment(gp_[eax], 4, true);
        gp_[eax] = load(0x3380dau, gp_[esi] + 0x1cu);
        at(0x3380ddu);
        flags_.logic(gp_[eax], 4);
        at(0x3380dfu);
        if (!greater()) {
            gp_[eax] = load(0x3380e1u, gp_[esi] + 0x14u);
            at(0x3380e4u);
            flags_.logic(gp_[eax], 4);
            at(0x3380e6u);
            if (!greater())
                return;
        }
        at(0x3380e8u);
        gp_[ecx] = gp_[esi];
        push(0x3380eau, 0x3380efu);
        dispatch(state_, 0x33a0b0u, 0x3380eau);
    }

public:
    explicit PoolRegistration(State &state) : state_(state) {}

    // 337F90 publishes the descriptor in one pool's hash and fast buckets.
    template<class Dispatch>
    void register_descriptor(Dispatch &dispatch) {
        enter_registration(dispatch);
        insert_hash_link();
        publish_fast_buckets();
        count_new_descriptor(dispatch);
        release_registration(dispatch);
        pop(0x3380efu, edi);
        pop(0x3380f0u, esi);
        pop(0x3380f1u, ebp);
        pop(0x3380f2u, ebx);
        at(0x3380f3u);
        gp_[esp] = flags_.plus(gp_[esp], 8u, 4);
        leave(0x3380f6u);
    }

    // 339870 registers the descriptor in each configured pool.
    template<class Dispatch>
    void register_class_descriptor(Dispatch &dispatch) {
        push(0x339870u, gp_[esi]);
        at(0x339871u);
        gp_[esi] = gp_[ecx];
        gp_[ecx] = load(0x339873u, gp_[esi] + 0x10u);
        at(0x339876u);
        flags_.logic(gp_[ecx], 4);
        push(0x339878u, gp_[edi]);
        gp_[edi] = load(0x339879u, stack(0xcu));
        at(0x33987du);
        if (!flags_.zf) {
            push(0x33987fu, gp_[edi]);
            push(0x339880u, 0x339885u);
            register_descriptor(dispatch);
        }
        gp_[ecx] = load(0x339885u, gp_[esi] + 0x14u);
        at(0x339888u);
        flags_.logic(gp_[ecx], 4);
        at(0x33988au);
        if (!flags_.zf) {
            push(0x33988cu, gp_[edi]);
            push(0x33988du, 0x339892u);
            register_descriptor(dispatch);
        }
        pop(0x339892u, edi);
        pop(0x339893u, esi);
        leave(0x339894u);
    }
};

} // namespace halo2::native_replication_pool_registration_detail
