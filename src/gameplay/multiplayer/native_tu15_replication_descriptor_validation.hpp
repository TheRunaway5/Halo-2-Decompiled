#pragma once

#include "gameplay/multiplayer/native_tu15_replication_descriptor_hash.hpp"
#include <bit>
#include <stdexcept>

namespace halo2::native_replication_descriptor_validation_detail {

using namespace native_object_tick_detail::boundary;

template<class State>
class DescriptorValidation {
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

    void leave(std::uint32_t site, unsigned argument_bytes) {
        at(site);
        (void)state_.pop();
        gp_[esp] += argument_bytes;
    }

    void restore_frame(std::uint32_t site) {
        pop(site, edi);
        pop(site + 1u, esi);
        pop(site + 2u, ebp);
        pop(site + 3u, ebx);
        pop(site + 4u, ecx);
        leave(site + 5u, 16u);
    }

    void extend_displacement(std::uint32_t site) {
        at(site);
        gp_[edx] = 0u - (gp_[eax] >> 31);
    }

    void divide_displacement(std::uint32_t site) {
        at(site);
        const auto division = native_replication_lookup_fields::divide_class_displacement(
            std::bit_cast<std::int32_t>(gp_[eax]), std::bit_cast<std::int32_t>(gp_[ecx]));
        if (!division)
            throw std::runtime_error("Replication placement requires a representable signed division");
        gp_[eax] = std::uint32_t(division->quotient);
        gp_[edx] = std::uint32_t(division->remainder);
    }

    template<class Dispatch>
    void block_position(Dispatch &dispatch) {
        gp_[ebp] = load(0x3393bdu, gp_[edi] + 0x20u);
        gp_[eax] = load(0x3393c0u, stack(0x18u));
        at(0x3393c4u);
        gp_[ecx] = stack(0x1cu);
        push(0x3393c8u, gp_[ecx]);
        gp_[ecx] = load(0x3393c9u, gp_[edx] + 0x4cu);
        at(0x3393ccu);
        gp_[eax] = flags_.minus(gp_[eax], gp_[ebp], 4);
        push(0x3393ceu, gp_[eax]);
        at(0x3393cfu);
        gp_[ecx] = flags_.plus(gp_[ecx], gp_[edx], 4);
        const auto method = load(0x3393d1u, gp_[edx] + 0x48u);
        native_two_bone_solve::push_word(state_, 0x3393d1u, 0x3393d4u);
        dispatch(state_, method, 0x3393d1u);
        at(0x3393d4u);
        gp_[ebx] = gp_[eax];
    }

    void locate_status_bits() {
        // Signed division by sixteen rounds toward zero. The two masks use
        // the original modulo-32 shifts and the same signed word index.
        extend_displacement(0x3393d6u);
        at(0x3393d7u);
        gp_[edx] = flags_.logic(gp_[edx] & 0xfu, 4);
        at(0x3393dau);
        gp_[eax] = flags_.plus(gp_[eax], gp_[edx], 4);
        at(0x3393dcu);
        gp_[eax] = flags_.right(gp_[eax], 4u, 4, true);
        at(0x3393dfu);
        gp_[edx] = gp_[eax];
        at(0x3393e1u);
        gp_[edx] = flags_.shift(gp_[edx], 4u, 4);
        at(0x3393e4u);
        gp_[ecx] = gp_[edx];
        at(0x3393e6u);
        gp_[ecx] = flags_.minus(gp_[ecx], gp_[ebx], 4);
        at(0x3393e8u);
        gp_[ecx] = gp_[ecx] * 2u + 0x1eu;
        at(0x3393ecu);
        gp_[edx] = 2u;
        at(0x3393f1u);
        gp_[ebp] = 1u;
        at(0x3393f6u);
        gp_[edx] = flags_.shift(gp_[edx], gp_[ecx] & 0xffu, 4);
        at(0x3393f8u);
        gp_[ebp] = flags_.shift(gp_[ebp], gp_[ecx] & 0xffu, 4);
        store(0x3393fau, stack(0x10u), gp_[ecx]);
    }

    bool needs_backing_descriptor() {
        state_.set(ecx, load(0x3393feu, stack(0x24u), 1), 1, 0);
        at(0x339402u);
        flags_.logic(gp_[ecx], 1);
        at(0x339404u);
        if (flags_.zf)
            return false;
        gp_[ecx] = load(0x339406u, gp_[edi] + gp_[eax] * 4u + 0x3cu);
        at(0x33940au);
        flags_.logic(gp_[edx] & gp_[ecx], 4);
        at(0x33940cu);
        if (flags_.zf)
            return false;
        at(0x33940eu);
        flags_.logic(gp_[ebp] & gp_[ecx], 4);
        at(0x339410u);
        return !flags_.zf;
    }

    bool enter_backing_descriptor() {
        gp_[ebx] = load(0x339412u, stack(0x20u));
        gp_[ebp] = load(0x339416u, stack(0x18u));
        gp_[ecx] = load(0x33941au, gp_[edi] + 0x34u);
        push(0x33941du, gp_[ebx]);
        push(0x33941eu, gp_[ebp]);
        push(0x33941fu, 0x339424u);
        native_replication_descriptor_hash_detail::DescriptorHash{state_}.find_backing_descriptor();
        at(0x339424u);
        flags_.logic(gp_[eax], 4);
        at(0x339426u);
        if (flags_.zf) {
            pop(0x33943fu, edi);
            pop(0x339440u, esi);
            pop(0x339441u, ebp);
            at(0x339442u);
            gp_[eax] = flags_.logic(0, 4);
            pop(0x339444u, ebx);
            pop(0x339445u, ecx);
            leave(0x339446u, 16u);
            return false;
        }
        gp_[ecx] = load(0x339428u, stack(0x24u));
        push(0x33942cu, gp_[ecx]);
        push(0x33942du, gp_[ebx]);
        push(0x33942eu, gp_[esi]);
        push(0x33942fu, gp_[ebp]);
        at(0x339430u);
        gp_[ecx] = gp_[eax];
        push(0x339432u, 0x339437u);
        return true;
    }

    void publish_descriptor() {
        gp_[ecx] = load(0x33944du, stack(0x18u));
        store(0x339451u, gp_[esi], gp_[ecx]);
        gp_[ecx] = load(0x339453u, gp_[edi] + 0x34u);
        store(0x339456u, gp_[esi] + 4u, gp_[ecx]);
        state_.set(ecx, load(0x339459u, stack(0x1cu), 1), 1, 0);
        store(0x33945du, gp_[esi] + 8u, gp_[ecx] & 0xffu, 1);
        store(0x339460u, gp_[esi] + 0x10u, gp_[edx]);
        gp_[edx] = load(0x339463u, stack(0x10u));
        at(0x339467u);
        gp_[ecx] = gp_[edi] + gp_[eax] * 4u + 0x3cu;
        store(0x33946bu, gp_[esi] + 0xcu, gp_[edi]);
        store(0x33946eu, gp_[esi] + 0x14u, gp_[ebp]);
        store(0x339471u, gp_[esi] + 0x18u, gp_[ecx]);
        store(0x339474u, gp_[esi] + 0x1cu, gp_[ebx]);
        store(0x339477u, gp_[esi] + 0x20u, gp_[eax]);
        store(0x33947au, gp_[esi] + 0x24u, gp_[edx]);
    }

    template<class Dispatch>
    bool validate_frame(Dispatch &dispatch) {
        push(0x3393a0u, gp_[ecx]);
        push(0x3393a1u, gp_[ebx]);
        push(0x3393a2u, gp_[ebp]);
        push(0x3393a3u, gp_[esi]);
        gp_[esi] = load(0x3393a4u, stack(0x18u));
        push(0x3393a8u, gp_[edi]);
        at(0x3393a9u);
        gp_[edi] = gp_[ecx];
        gp_[edx] = load(0x3393abu, gp_[edi] + 0x34u);
        const auto class_flags = load(0x3393aeu, gp_[edx] + 0x5eu, 2);
        flags_.minus(class_flags, 0, 2);
        at(0x3393b3u);
        const bool check_status = !flags_.zf && flags_.sf == flags_.of;
        if (!check_status) {
            at(0x3393b5u);
            flags_.logic(gp_[esi], 4);
            at(0x3393b7u);
        }
        if (check_status || !flags_.zf) {
            block_position(dispatch);
            locate_status_bits();
            if (needs_backing_descriptor())
                return enter_backing_descriptor();
            at(0x339449u);
            flags_.logic(gp_[esi], 4);
            at(0x33944bu);
            if (!flags_.zf)
                publish_descriptor();
        }
        at(0x33947du);
        gp_[eax] = gp_[edi];
        restore_frame(0x33947fu);
        return false;
    }

public:
    explicit DescriptorValidation(State &state) : state_(state) {}

    // 3399A0 handles size classes whose stride is a power of two.
    void find_block_position() {
        gp_[edx] = load(0x3399a0u, stack(4u));
        gp_[ecx] = load(0x3399a4u, gp_[ecx] + 0x38u);
        at(0x3399a7u);
        gp_[eax] = gp_[edx];
        at(0x3399a9u);
        gp_[eax] = flags_.right(gp_[eax], gp_[ecx] & 0xffu, 4, true);
        push(0x3399abu, gp_[esi]);
        at(0x3399acu);
        gp_[esi] = gp_[eax];
        at(0x3399aeu);
        gp_[esi] = flags_.shift(gp_[esi], gp_[ecx] & 0xffu, 4);
        at(0x3399b0u);
        flags_.minus(gp_[edx], gp_[esi], 4);
        gp_[edx] = load(0x3399b2u, stack(0xcu));
        at(0x3399b6u);
        state_.set(ecx, flags_.zf, 1, 0);
        store(0x3399b9u, gp_[edx], gp_[ecx] & 0xffu, 1);
        pop(0x3399bbu, esi);
        leave(0x3399bcu, 8u);
    }

    // 3399C0 divides a contiguous displacement by the class stride.
    void find_divided_block_position() {
        gp_[ecx] = load(0x3399c0u, gp_[ecx] + 0x1cu);
        push(0x3399c3u, gp_[esi]);
        gp_[esi] = load(0x3399c4u, stack(8u));
        at(0x3399c8u);
        gp_[eax] = gp_[esi];
        extend_displacement(0x3399cau);
        divide_displacement(0x3399cbu);
        gp_[edx] = load(0x3399cdu, stack(0xcu));
        at(0x3399d1u);
        gp_[ecx] = flags_.product(gp_[ecx], gp_[eax]);
        at(0x3399d4u);
        flags_.minus(gp_[esi], gp_[ecx], 4);
        at(0x3399d6u);
        state_.set(ecx, flags_.zf, 1, 0);
        store(0x3399d9u, gp_[edx], gp_[ecx] & 0xffu, 1);
        pop(0x3399dbu, esi);
        leave(0x3399dcu, 8u);
    }

    // 3399E0 splits the displacement into a group and a position within it.
    void find_grouped_block_position() {
        push(0x3399e0u, gp_[ebx]);
        push(0x3399e1u, gp_[ebp]);
        gp_[ebp] = load(0x3399e2u, stack(0xcu));
        at(0x3399e6u);
        gp_[ebx] = gp_[ecx];
        gp_[ecx] = load(0x3399e8u, gp_[ebx] + 0x3cu);
        push(0x3399ebu, gp_[esi]);
        at(0x3399ecu);
        gp_[esi] = gp_[ebp];
        at(0x3399eeu);
        gp_[esi] = flags_.right(gp_[esi], gp_[ecx] & 0xffu, 4, true);
        push(0x3399f0u, gp_[edi]);
        at(0x3399f1u);
        gp_[eax] = gp_[ebp];
        at(0x3399f3u);
        gp_[edi] = gp_[esi];
        at(0x3399f5u);
        gp_[edi] = flags_.shift(gp_[edi], gp_[ecx] & 0xffu, 4);
        gp_[ecx] = load(0x3399f7u, gp_[ebx] + 0x1cu);
        at(0x3399fau);
        gp_[eax] = flags_.minus(gp_[eax], gp_[edi], 4);
        extend_displacement(0x3399fcu);
        divide_displacement(0x3399fdu);
        at(0x3399ffu);
        gp_[edx] = gp_[eax];
        const auto per_group = std::uint16_t(load(0x339a01u, gp_[ebx] + 0x52u, 2));
        gp_[eax] = std::uint32_t(std::bit_cast<std::int16_t>(per_group));
        at(0x339a05u);
        gp_[ecx] = flags_.product(gp_[ecx], gp_[edx]);
        at(0x339a08u);
        gp_[eax] = flags_.product(gp_[eax], gp_[esi]);
        at(0x339a0bu);
        gp_[ecx] = flags_.plus(gp_[ecx], gp_[edi], 4);
        pop(0x339a0du, edi);
        at(0x339a0eu);
        gp_[eax] = flags_.plus(gp_[eax], gp_[edx], 4);
        gp_[edx] = load(0x339a10u, stack(0x14u));
        at(0x339a14u);
        flags_.minus(gp_[ebp], gp_[ecx], 4);
        pop(0x339a16u, esi);
        at(0x339a17u);
        state_.set(ecx, flags_.zf, 1, 0);
        pop(0x339a1au, ebp);
        store(0x339a1bu, gp_[edx], gp_[ecx] & 0xffu, 1);
        pop(0x339a1du, ebx);
        leave(0x339a1eu, 8u);
    }

    template<class Dispatch>
    void run(Dispatch &&dispatch) {
        // The recursive return only restores its caller's frame. Keep the
        // original call frames and ordered writes without host recursion.
        std::size_t frames = 0;
        while (validate_frame(dispatch))
            ++frames;
        for (; frames; --frames)
            restore_frame(0x339437u);
    }
};

} // namespace halo2::native_replication_descriptor_validation_detail
