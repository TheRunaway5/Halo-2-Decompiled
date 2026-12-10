#pragma once

#include "halo2/native_tu15_replication_lookup_fields.hpp"
#include "physics/runtime/native_tu15_two_bone_solve.hpp"

namespace halo2::native_replication_descriptor_hash_detail {

using namespace native_object_tick_detail::boundary;

template<class State>
class DescriptorHash {
    State &state_;
    decltype(State::gp) &gp_ = state_.gp;
    decltype(State::flags) &flags_ = state_.flags;

    void at(std::uint32_t site) { state_.instruction_literal(site); }
    std::uint32_t stack(unsigned offset) const { return gp_[esp] + offset; }

    std::uint32_t load(std::uint32_t site, std::uint32_t address, unsigned width = 4) {
        at(site);
        return physics_step_detail::r(state_.memory, address, width);
    }

    void push(std::uint32_t site, std::uint32_t value) {
        at(site);
        native_two_bone_solve::push_word(state_, site, value);
    }

    void leave(std::uint32_t site) {
        at(site);
        (void)state_.pop();
        gp_[esp] += 8u;
    }

    void restore(std::uint32_t site) {
        at(site);
        gp_[esi] = state_.pop();
        leave(site + 1u);
    }

    struct LinkSites {
        std::uint32_t test_link, branch_to_empty,
            subtract_offset, jump_to_test, zero, test_descriptor;
    };

    void resolve_link(LinkSites sites, std::uint32_t offset) {
        at(sites.test_link);
        flags_.logic(gp_[eax], 4);
        at(sites.branch_to_empty);
        if (flags_.zf) {
            at(sites.zero);
            gp_[eax] = flags_.logic(0, 4);
        } else {
            at(sites.subtract_offset);
            gp_[eax] = flags_.plus(gp_[eax], 0u - offset, 4);
            at(sites.jump_to_test);
        }
        at(sites.test_descriptor);
        flags_.logic(gp_[eax], 4);
    }

    template<bool Alternate>
    void descend_bucket() {
        if constexpr (Alternate) {
            at(0x337b00u);
            gp_[esi] = flags_.right(gp_[esi], gp_[ecx] & 0xffu, 4, false);
            const auto mask = load(0x337b02u, gp_[eax] + 8u);
            gp_[esi] = flags_.logic(gp_[esi] & mask, 4);
            gp_[ecx] = load(0x337b05u, gp_[eax] + 0x30u);
            gp_[eax] = load(0x337b08u, gp_[ecx] + gp_[esi] * 8u + 4u);
        } else {
            at(0x337ab9u);
            gp_[esi] = flags_.right(gp_[esi], gp_[ecx] & 0xffu, 4, false);
            gp_[ecx] = load(0x337abbu, gp_[eax] + 8u);
            gp_[eax] = load(0x337abeu, gp_[eax] + 0x30u);
            at(0x337ac1u);
            gp_[esi] = flags_.logic(gp_[esi] & gp_[ecx], 4);
            gp_[eax] = load(0x337ac3u, gp_[eax] + gp_[esi] * 8u + 4u);
        }
    }

    template<bool Alternate>
    void walk_descriptors() {
        constexpr auto offset = native_replication_lookup_fields::descriptor_link_offset(Alternate);
        constexpr LinkSites head = Alternate
            ? LinkSites{0x337b0cu, 0x337b0eu, 0x337b10u, 0x337b13u, 0x337b15u, 0x337b17u}
            : LinkSites{0x337ac7u, 0x337ac9u, 0x337acbu, 0x337aceu, 0x337ad0u, 0x337ad2u};
        constexpr LinkSites next = Alternate
            ? LinkSites{0x337b2du, 0x337b2fu, 0x337b31u, 0x337b34u, 0x337b36u, 0x337b38u}
            : LinkSites{0x337aedu, 0x337aefu, 0x337af1u, 0x337af4u, 0x337af6u, 0x337af8u};
        descend_bucket<Alternate>();
        resolve_link(head, offset);
        at(Alternate ? 0x337b19u : 0x337ad4u);
        if (!flags_.zf) {
            gp_[ecx] = load(Alternate ? 0x337b1bu : 0x337ad6u, stack(0xcu));
            at(Alternate ? 0x337b1fu : 0x337adau);
            const auto found = native_replication_lookup_fields::find_descriptor_link(gp_[eax],
                [&](auto descriptor) {
                    const auto key = load(Alternate ? 0x337b20u : 0x337ae0u, descriptor + 0x20u);
                    flags_.minus(gp_[edx], key, 4);
                    at(Alternate ? 0x337b23u : 0x337ae3u);
                    return flags_.zf;
                },
                [&](auto descriptor) {
                    const auto size_class = load(Alternate ? 0x337b25u : 0x337ae5u, descriptor + 0x38u);
                    flags_.minus(gp_[ecx], size_class, 4);
                    at(Alternate ? 0x337b28u : 0x337ae8u);
                    return flags_.zf;
                },
                [&](auto descriptor) {
                    gp_[eax] = load(Alternate ? 0x337b2au : 0x337aeau, descriptor + offset + 4u);
                    resolve_link(next, offset);
                    at(Alternate ? 0x337b3au : 0x337afau);
                    return gp_[eax];
                });
            if (found) {
                restore(0x337b3eu);
                return;
            }
            if constexpr (!Alternate) {
                restore(0x337afcu);
                return;
            }
        }
        at(0x337b3cu);
        gp_[eax] = flags_.logic(0, 4);
        restore(0x337b3eu);
    }

public:
    explicit DescriptorHash(State &state) : state_(state) {}

    // 337AA0 walks either the primary or alternate intrusive bucket chain.
    void find_descriptor() {
        gp_[edx] = load(0x337aa0u, stack(4u));
        push(0x337aa4u, gp_[esi]);
        at(0x337aa5u);
        gp_[eax] = gp_[ecx];
        state_.set(ecx, load(0x337aa7u, gp_[eax] + 0x10u, 1), 1, 0);
        at(0x337aaau);
        gp_[esi] = gp_[edx];
        at(0x337aacu);
        gp_[esi] = flags_.product(gp_[esi], native_replication_lookup_fields::hash_multiplier);
        at(0x337ab2u);
        flags_.logic(gp_[ecx], 1);
        gp_[ecx] = load(0x337ab4u, gp_[eax] + 0xcu);
        at(0x337ab7u);
        if (flags_.zf)
            walk_descriptors<false>();
        else
            walk_descriptors<true>();
    }

    // 338400 uses the current descriptor's size class for the backing key.
    void find_backing_descriptor() {
        gp_[eax] = load(0x338400u, gp_[ecx] + 0x1cu);
        gp_[edx] = load(0x338403u, stack(4u));
        at(0x338407u);
        gp_[eax] = flags_.increment(gp_[eax], 4, true);
        at(0x338408u);
        gp_[eax] = ~gp_[eax];
        push(0x33840au, gp_[ecx]);
        gp_[ecx] = load(0x33840bu, stack(0xcu));
        at(0x33840fu);
        gp_[eax] = flags_.logic(gp_[eax] & gp_[edx], 4);
        push(0x338411u, gp_[eax]);
        push(0x338412u, 0x338417u);
        find_descriptor();
        leave(0x338417u);
    }

    // 338420 aligns the block address to the search state's key and passes
    // the same key and size class to the original descriptor walk.
    void run() {
        gp_[eax] = load(0x338420u, gp_[ecx] + 0x24u);
        gp_[ecx] = load(0x338423u, gp_[ecx] + 0xcu);
        gp_[edx] = load(0x338426u, stack(4u));
        at(0x33842au);
        gp_[eax] = flags_.increment(gp_[eax], 4, true);
        at(0x33842bu);
        gp_[eax] = ~gp_[eax];
        push(0x33842du, gp_[ecx]);
        gp_[ecx] = load(0x33842eu, stack(0xcu));
        at(0x338432u);
        gp_[eax] = flags_.logic(gp_[eax] & gp_[edx], 4);
        push(0x338434u, gp_[eax]);
        push(0x338435u, 0x33843au);
        find_descriptor();
        leave(0x33843au);
    }
};

} // namespace halo2::native_replication_descriptor_hash_detail
