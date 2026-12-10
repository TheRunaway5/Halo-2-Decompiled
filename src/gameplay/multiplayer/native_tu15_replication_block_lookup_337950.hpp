#pragma once

#include "gameplay/multiplayer/native_tu15_replication_lock_abi.hpp"
#include "halo2/native_tu15_replication_lookup_fields.hpp"
#include <stdexcept>

namespace halo2::native_replication_block_lookup_detail {

using namespace native_object_tick_detail::boundary;

template<class State>
class BlockLookup {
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

    void enter_read_policy() {
        gp_[edi] = load(0x337957u, gp_[esi] + 0x3cu);
        state_.set(eax, load(0x33795au, gp_[edi] + 0x20u, 1), 1, 0);
        at(0x33795du);
        flags_.logic(gp_[eax], 1);
        at(0x33795fu);
        if (flags_.zf)
            return;
        native_replication_lock_detail::read_thread_id(state_, 0x337961u, 0x337966u);
        const auto owner = load(0x337966u, gp_[edi] + 4u);
        flags_.minus(gp_[eax], owner, 4);
        at(0x337969u);
        if (flags_.zf)
            return;

        at(0x33796bu);
        gp_[edx] = gp_[esi] + 0x44u;
        at(0x33796eu);
        gp_[edi] = gp_[edx] + 0xcu;
        store(0x337971u, stack(0x10u), gp_[edi]);
        gp_[ecx] = load(0x337975u, stack(0x10u));
        at(0x337979u);
        gp_[eax] = 1;
        at(0x33797eu);
        throw std::runtime_error("Replication block lookup requires the original 33797E atomic reader admission");
    }

    void leave_read_policy() {
        gp_[edi] = load(0x337a53u, gp_[esi] + 0x3cu);
        state_.set(eax, load(0x337a56u, gp_[edi] + 0x20u, 1), 1, 0);
        at(0x337a59u);
        flags_.logic(gp_[eax], 1);
        at(0x337a5bu);
        if (flags_.zf)
            return;
        native_replication_lock_detail::read_thread_id(state_, 0x337a5du, 0x337a62u);
        const auto owner = load(0x337a62u, gp_[edi] + 4u);
        flags_.minus(gp_[eax], owner, 4);
        at(0x337a65u);
        if (flags_.zf)
            return;

        at(0x337a67u);
        gp_[edx] = gp_[esi] + 0x44u;
        at(0x337a6au);
        gp_[eax] = gp_[edx] + 0xcu;
        store(0x337a6du, stack(0x1cu), gp_[eax]);
        gp_[ecx] = load(0x337a71u, stack(0x1cu));
        at(0x337a75u);
        gp_[eax] = 0xffffffffu;
        at(0x337a7au);
        throw std::runtime_error("Replication block lookup requires the original 337A7A atomic reader release");
    }

    void find_cached_descriptor() {
        gp_[eax] = load(0x33799au, gp_[esi] + 0x1cu);
        gp_[ebp] = load(0x33799du, stack(0x18u));
        gp_[ecx] = load(0x3379a1u, gp_[esi] + 0x20u);
        gp_[edx] = load(0x3379a4u, gp_[esi] + 0x2cu);
        at(0x3379a7u);
        gp_[eax] = ~gp_[eax];
        at(0x3379a9u);
        gp_[eax] = flags_.logic(gp_[eax] & gp_[ebp], 4);
        at(0x3379abu);
        flags_.minus(gp_[ecx], gp_[edx], 4);
        at(0x3379adu);
        if (flags_.sf != flags_.of) {
            at(0x3379d2u);
            gp_[ecx] = flags_.increment(gp_[ecx], 4, false);
            store(0x3379d3u, gp_[esi] + 0x20u, gp_[ecx]);
        } else {
            gp_[ecx] = load(0x3379afu, gp_[esi] + 0x28u);
            gp_[edi] = load(0x3379b2u, gp_[esi] + 0x24u);
            at(0x3379b5u);
            gp_[edx] = gp_[eax];
            at(0x3379b7u);
            gp_[edx] = flags_.product(gp_[edx], native_replication_lookup_fields::hash_multiplier);
            at(0x3379bdu);
            gp_[edx] = flags_.right(gp_[edx], gp_[ecx] & 0xffu, 4, false);
            gp_[ecx] = load(0x3379bfu, gp_[esi] + 0x34u);
            at(0x3379c2u);
            gp_[edx] = flags_.logic(gp_[edx] & gp_[edi], 4);
            at(0x3379c4u);
            gp_[ecx] += gp_[edx] * 8u;
            const auto key = load(0x3379c7u, gp_[ecx]);
            flags_.minus(gp_[eax], key, 4);
            at(0x3379c9u);
            if (flags_.zf) {
                gp_[edi] = load(0x3379cbu, gp_[ecx] + 4u);
                at(0x3379ceu);
                state_.set(eax, 1, 1, 0);
                at(0x3379d0u);
                return;
            }
        }
        gp_[edi] = load(0x3379d6u, stack(0x1cu));
        at(0x3379dau);
        state_.set(eax, flags_.logic(0, 1), 1, 0);
    }

    template<class Dispatch>
    void validate_descriptor(Dispatch &dispatch) {
        at(0x3379dcu);
        flags_.logic(gp_[eax], 1);
        at(0x3379deu);
        state_.set(eax, flags_.zf, 1, 0);
        at(0x3379e1u);
        flags_.logic(gp_[eax], 1);
        store(0x3379e3u, stack(0x18u), gp_[eax] & 0xffu, 1);
        at(0x3379e7u);
        if (!flags_.zf) {
            gp_[ecx] = load(0x3379e9u, stack(0x20u));
            push(0x3379edu, gp_[esi]);
            push(0x3379eeu, gp_[ebp]);
            push(0x3379efu, 0x3379f4u);
            dispatch(state_, 0x338420u, 0x3379efu);
            at(0x3379f4u);
            gp_[edi] = gp_[eax];
            at(0x3379f6u);
            flags_.logic(gp_[edi], 4);
            at(0x3379f8u);
            if (flags_.zf)
                return;
            gp_[edx] = load(0x3379fau, stack(0x1cu));
            push(0x3379feu, 1u);
            push(0x337a00u, gp_[esi]);
            push(0x337a01u, gp_[edx]);
            at(0x337a02u);
        } else {
            gp_[eax] = load(0x337a04u, stack(0x1cu));
            at(0x337a08u);
            flags_.logic(gp_[eax], 4);
            at(0x337a0au);
            if (flags_.zf) {
                at(0x337a1au);
                flags_.logic(gp_[edi], 4);
                return;
            }
            push(0x337a0cu, 1u);
            push(0x337a0eu, gp_[esi]);
            push(0x337a0fu, gp_[eax]);
        }
        at(0x337a10u);
        gp_[ecx] = gp_[edi];
        push(0x337a12u, gp_[ebp]);
        push(0x337a13u, 0x337a18u);
        dispatch(state_, 0x3393a0u, 0x337a13u);
        at(0x337a18u);
        gp_[edi] = gp_[eax];
        at(0x337a1au);
        flags_.logic(gp_[edi], 4);
    }

    void write_descriptor_size() {
        at(0x337a1cu);
        state_.set(ebx, !flags_.zf, 1, 0);
        at(0x337a1fu);
        flags_.logic(gp_[ebx], 1);
        at(0x337a21u);
        if (flags_.zf)
            return;
        at(0x337a23u);
        gp_[ecx] = gp_[edi];
        push(0x337a25u, 0x337a2au);
        bool direct{};
        gp_[eax] = native_replication_lookup_fields::descriptor_size(gp_[ecx],
            [&](auto site, auto address) {
                const auto value = load(site, address);
                if (site != 0x339240u)
                    gp_[eax] = value;
                return value;
            },
            [&](auto kind) {
                flags_.minus(kind, 0xffffffffu, 4);
                at(0x339244u);
                direct = flags_.zf;
                return direct;
            });
        at(direct ? 0x339249u : 0x339250u);
        (void)state_.pop();
        gp_[ecx] = load(0x337a2au, stack(0x24u));
        store(0x337a2eu, gp_[ecx], gp_[eax]);
    }

    void leave(std::uint32_t first) {
        pop(first, edi);
        pop(first + 1u, esi);
        pop(first + 2u, ebp);
        at(first + 3u);
        state_.set(eax, gp_[ebx] & 0xffu, 1, 0);
        pop(first + 5u, ebx);
        pop(first + 6u, ecx);
        at(first + 7u);
        (void)state_.pop();
        gp_[esp] += 16u;
    }

public:
    explicit BlockLookup(State &state) : state_(state) {}

    template<class Dispatch>
    void run(Dispatch dispatch) {
        push(0x337950u, gp_[ecx]);
        push(0x337951u, gp_[ebx]);
        push(0x337952u, gp_[ebp]);
        push(0x337953u, gp_[esi]);
        at(0x337954u);
        gp_[esi] = gp_[ecx];
        push(0x337956u, gp_[edi]);
        enter_read_policy();
        find_cached_descriptor();
        validate_descriptor(dispatch);
        write_descriptor_size();

        state_.set(eax, load(0x337a30u, stack(0x18u), 1), 1, 0);
        at(0x337a34u);
        flags_.logic(gp_[eax], 1);
        at(0x337a36u);
        if (!flags_.zf) {
            at(0x337a38u);
            flags_.logic(gp_[ebx], 1);
            at(0x337a3au);
            if (!flags_.zf) {
                gp_[edx] = load(0x337a3cu, gp_[edi] + 0x28u);
                push(0x337a3fu, gp_[edx]);
                push(0x337a40u, gp_[edi]);
                push(0x337a41u, gp_[ebp]);
                at(0x337a42u);
                gp_[ecx] = gp_[esi];
                push(0x337a44u, 0x337a49u);
                dispatch(state_, 0x3372d0u, 0x337a44u);
                leave(0x337a49u);
                return;
            }
        }
        leave_read_policy();
        leave(0x337a94u);
    }
};

} // namespace halo2::native_replication_block_lookup_detail
