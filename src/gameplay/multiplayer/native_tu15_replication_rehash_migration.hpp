#pragma once

#include "gameplay/multiplayer/native_tu15_replication_descriptor_reclamation.hpp"

namespace halo2::native_replication_rehash_migration_detail {

using namespace native_object_tick_detail::boundary;

template<class State>
class RehashMigration {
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

    bool greater() const { return !flags_.zf && flags_.sf == flags_.of; }

    void publish_tables() {
        gp_[ebx] = load(0x337d7bu, gp_[esi] + 4u);
        gp_[ecx] = load(0x337d7eu, stack(0x18u));
        gp_[eax] = load(0x337d82u, gp_[esi] + 0x30u);
        store(0x337d85u, gp_[esi] + 4u, gp_[ecx]);
        gp_[ecx] = load(0x337d88u, stack(0x14u));
        at(0x337d8cu);
        gp_[edx] = 0x20u;
        at(0x337d91u);
        gp_[edx] = flags_.minus(gp_[edx], gp_[ecx], 4);
        store(0x337d93u, gp_[esi] + 0xcu, gp_[edx]);
        at(0x337d96u);
        gp_[edx] = 1u;
        at(0x337d9bu);
        gp_[edx] = flags_.shift(gp_[edx], gp_[ecx] & 0xffu, 4);
        gp_[ecx] = load(0x337d9du, stack(0x10u));
        store(0x337da1u, stack(0x24u), gp_[ebx]);
        store(0x337da5u, stack(0x20u), gp_[eax]);
        at(0x337da9u);
        gp_[edx] = flags_.increment(gp_[edx], 4, true);
        store(0x337daau, gp_[esi] + 8u, gp_[edx]);
        at(0x337dadu);
        gp_[edx] = 0x20u;
        at(0x337db2u);
        gp_[edx] = flags_.minus(gp_[edx], gp_[ecx], 4);
        store(0x337db4u, gp_[esi] + 0x28u, gp_[edx]);
        at(0x337db7u);
        gp_[edx] = 1u;
        at(0x337dbcu);
        gp_[edx] = flags_.shift(gp_[edx], gp_[ecx] & 0xffu, 4);
        gp_[ecx] = load(0x337dbeu, stack(0x1cu));
        store(0x337dc2u, gp_[esi] + 0x14u, gp_[ebp]);
        store(0x337dc5u, gp_[esi] + 0x30u, gp_[edi]);
        at(0x337dc8u);
        gp_[edx] = flags_.increment(gp_[edx], 4, true);
        at(0x337dc9u);
        flags_.logic(gp_[ebx], 4);
        store(0x337dcbu, gp_[esi] + 0x24u, gp_[edx]);
        store(0x337dceu, gp_[esi] + 0x34u, gp_[ecx]);
    }

    template<bool Alternate>
    void move_bucket_links() {
        constexpr std::uint32_t entry = Alternate ? 0x337e29u : 0x337deau;
        constexpr auto link = native_replication_lookup_fields::descriptor_link_offset(Alternate);
        at(entry);
        flags_.logic(gp_[eax], 4);
        at(entry + 2u);
        if (flags_.zf)
            return;

        native_replication_descriptor_reclamation_detail::DescriptorReclamation links{state_};
        do {
            gp_[edx] = load(entry + 4u, gp_[eax] + 0x20u - link);
            gp_[ecx] = load(entry + 7u, gp_[esi] + 0xcu);
            at(entry + 0xau);
            gp_[edx] = flags_.product(gp_[edx], native_replication_lookup_fields::hash_multiplier);
            gp_[edi] = load(entry + 0x10u, gp_[esi] + 8u);
            at(entry + 0x13u);
            gp_[eax] = flags_.plus(gp_[eax], 0u - link, 4);
            at(entry + 0x16u);
            gp_[edx] = flags_.right(gp_[edx], gp_[ecx] & 0xffu, 4, false);
            gp_[ecx] = load(entry + 0x18u, gp_[esi] + 0x30u);
            at(entry + 0x1bu);
            gp_[edx] = flags_.logic(gp_[edx] & gp_[edi], 4);
            at(entry + 0x1du);
            gp_[edi] = gp_[eax] + link;
            at(entry + 0x20u);
            gp_[eax] = gp_[ebp] - 4u;
            at(entry + 0x23u);
            gp_[ebx] = gp_[ecx] + gp_[edx] * 8u;
            push(entry + 0x26u, gp_[eax]);
            at(entry + 0x27u);
            gp_[ecx] = gp_[edi];
            push(entry + 0x29u, entry + 0x2eu);
            links.unlink_node();
            push(entry + 0x2eu, gp_[ebx]);
            at(entry + 0x2fu);
            gp_[ecx] = gp_[edi];
            push(entry + 0x31u, entry + 0x36u);
            links.append_node();
            gp_[eax] = load(entry + 0x36u, gp_[ebp]);
            at(entry + 0x39u);
            flags_.logic(gp_[eax], 4);
            at(entry + 0x3bu);
        } while (!flags_.zf);
        if constexpr (!Alternate)
            at(0x337e27u);
    }

    void migrate_old_buckets() {
        at(0x337dd1u);
        if (!greater())
            return;
        at(0x337dd7u);
        gp_[ebp] = gp_[eax] + 4u;
        store(0x337ddau, stack(0x1cu), gp_[ebx]);
        at(0x337ddeu);
        do {
            state_.set(eax, load(0x337de0u, gp_[esi] + 0x10u, 1), 1, 0);
            at(0x337de3u);
            flags_.logic(gp_[eax], 1);
            gp_[eax] = load(0x337de5u, gp_[ebp]);
            at(0x337de8u);
            if (flags_.zf)
                move_bucket_links<false>();
            else
                move_bucket_links<true>();
            gp_[eax] = load(0x337e66u, stack(0x1cu));
            at(0x337e6au);
            gp_[ebp] = flags_.plus(gp_[ebp], 8u, 4);
            at(0x337e6du);
            gp_[eax] = flags_.increment(gp_[eax], 4, true);
            store(0x337e6eu, stack(0x1cu), gp_[eax]);
            at(0x337e72u);
        } while (!flags_.zf);
        gp_[ebx] = load(0x337e78u, stack(0x24u));
    }

public:
    explicit RehashMigration(State &state) : state_(state) {}

    // 337D73 publishes the new tables after allocation and moves the live
    // links out of every old bucket. The caller owns lock and backing release.
    bool publish_and_migrate() {
        at(0x337d73u);
        flags_.logic(gp_[edi], 4);
        at(0x337d75u);
        if (flags_.zf)
            return false;
        publish_tables();
        migrate_old_buckets();
        return true;
    }
};

} // namespace halo2::native_replication_rehash_migration_detail
