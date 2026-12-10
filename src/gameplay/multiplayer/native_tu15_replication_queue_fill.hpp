#pragma once

#include "gameplay/multiplayer/native_tu15_replication_slot_allocation.hpp"
#include "gameplay/multiplayer/native_tu15_replication_store.hpp"

#include <bit>

namespace halo2::native_replication_queue_fill_detail {

using namespace native_object_tick_detail::boundary;

template<class State>
class QueueFill {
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

    void leave(std::uint32_t site) {
        at(site);
        (void)state_.pop();
        gp_[esp] += 12u;
    }

    static std::uint32_t sign_extend_short(std::uint32_t value) {
        return std::uint32_t(std::bit_cast<std::int16_t>(std::uint16_t(value)));
    }

    bool greater() const { return !flags_.zf && flags_.sf == flags_.of; }
    bool less() const { return flags_.sf != flags_.of; }

    void increment_memory(std::uint32_t site, std::uint32_t address, bool decrement) {
        const auto value = load(site, address, 2);
        auto next_flags = flags_;
        const auto next = next_flags.increment(value, 2, decrement);
        native_replication_store_detail::store_and_commit(
            state_, site, address, 2u, next, [&] { flags_ = next_flags; });
    }

    std::uint32_t descriptor_word() const { return gp_[esi] + gp_[ebx] * 4u + 0x3cu; }

    template<class Dispatch>
    void append_slot(Dispatch &dispatch) {
        increment_memory(0x339536u, gp_[esi] + 0x2cu, false);
        increment_memory(0x33953au, gp_[esi] + 0x2eu, true);
        const auto bitmap = load(0x33953eu, descriptor_word());
        auto next_flags = flags_;
        const auto occupied = next_flags.logic(bitmap | gp_[ebp], 4);
        native_replication_store_detail::store_and_commit(
            state_, 0x33953eu, descriptor_word(), 4u, occupied, [&] { flags_ = next_flags; });
        const auto free_slots = load(0x339542u, gp_[esi] + 0x2eu, 2);
        flags_.minus(free_slots, 0, 2);
        at(0x339547u);
        if (!greater()) {
            gp_[ecx] = load(0x339549u, gp_[esi] + 0x34u);
            push(0x33954cu, gp_[esi]);
            push(0x33954du, 0x339552u);
            native_replication_descriptor_reclamation_detail::DescriptorReclamation{state_}.detach_from_class(dispatch);
            gp_[edx] = load(0x339552u, stack(0x14u));
        }
        gp_[ecx] = load(0x339556u, gp_[esi] + 0x20u);
        gp_[eax] = load(0x339559u, gp_[esi] + 0x34u);
        push(0x33955cu, gp_[edx]);
        push(0x33955du, gp_[ecx]);
        gp_[ecx] = load(0x33955eu, gp_[eax] + 0x44u);
        at(0x339561u);
        gp_[ecx] = flags_.plus(gp_[ecx], gp_[eax], 4);
        const auto method = load(0x339563u, gp_[eax] + 0x40u);
        native_two_bone_solve::push_word(state_, 0x339563u, 0x339566u);
        native_replication_slot_allocation_detail::SlotAllocation placement{state_};
        switch (method) {
        case 0x339920u: placement.place_shifted(); break;
        case 0x339930u: placement.place_contiguous(); break;
        case 0x339940u: placement.place_grouped(); break;
        default: dispatch(state_, method, 0x339563u); break;
        }
        gp_[edx] = load(0x339566u, gp_[edi]);
        gp_[ecx] = load(0x339568u, stack(0x28u));
        at(0x33956cu);
        gp_[ecx] = flags_.minus(gp_[ecx], gp_[edx], 4);
        gp_[edx] = load(0x33956eu, stack(0x24u));
        store(0x339572u, gp_[edx] + gp_[ecx] * 4u - 4u, gp_[eax]);
        gp_[edx] = load(0x339576u, gp_[edi]);
        gp_[eax] = load(0x339578u, stack(0x28u));
        at(0x33957cu);
        gp_[edx] = flags_.increment(gp_[edx], 4, false);
        at(0x33957du);
        gp_[ecx] = gp_[edx];
        at(0x33957fu);
        flags_.minus(gp_[ecx], gp_[eax], 4);
        store(0x339581u, gp_[edi], gp_[edx]);
        at(0x339583u);
    }

    void leave_descriptor_batch(bool filled) {
        if (filled) {
            pop(0x339585u, edi);
            pop(0x339586u, esi);
            pop(0x339587u, ebp);
            at(0x339588u);
            state_.set(eax, 1u, 1, 0);
            pop(0x33958au, ebx);
            at(0x33958bu);
            gp_[esp] = flags_.plus(gp_[esp], 0xcu, 4);
            leave(0x33958eu);
            return;
        }
        gp_[ecx] = load(0x3395c9u, gp_[edi]);
        gp_[eax] = load(0x3395cbu, stack(0x28u));
        pop(0x3395cfu, edi);
        pop(0x3395d0u, esi);
        at(0x3395d1u);
        flags_.minus(gp_[ecx], gp_[eax], 4);
        pop(0x3395d3u, ebp);
        at(0x3395d4u);
        state_.set(eax, unsigned(!less()), 1, 0);
        pop(0x3395d7u, ebx);
        at(0x3395d8u);
        gp_[esp] = flags_.plus(gp_[esp], 0xcu, 4);
        leave(0x3395dbu);
    }

    bool begin_descriptor_batch() {
        at(0x339490u);
        gp_[esp] = flags_.minus(gp_[esp], 0xcu, 4);
        push(0x339493u, gp_[ebx]);
        push(0x339494u, gp_[ebp]);
        push(0x339495u, gp_[esi]);
        at(0x339496u);
        gp_[esi] = gp_[ecx];
        const auto available = load(0x339498u, gp_[esi] + 0x2eu, 2);
        flags_.minus(available, 0, 2);
        push(0x33949du, gp_[edi]);
        gp_[edi] = load(0x33949eu, stack(0x20u));
        at(0x3394a2u);
        if (!greater())
            return false;
        gp_[eax] = load(0x3394a8u, gp_[edi]);
        const auto wanted = load(0x3394aau, stack(0x28u));
        flags_.minus(gp_[eax], wanted, 4);
        at(0x3394aeu);
        if (!less())
            return false;
        gp_[ecx] = load(0x3394b4u, gp_[esi] + 0x34u);
        at(0x3394b7u);
        gp_[eax] = flags_.logic(0, 4);
        state_.set(eax, load(0x3394b9u, gp_[ecx] + 0x54u, 2), 2, 0);
        const auto word = load(0x3394bdu, gp_[esi] + 0x30u, 2);
        flags_.minus(word, gp_[eax], 2);
        store(0x3394c1u, stack(0x18u), gp_[eax]);
        at(0x3394c5u);
        if (!less())
            return false;
        at(0x3394cbu);
        return true;
    }

    bool begin_bitmap_word() {
        gp_[ebx] = sign_extend_short(load(0x3394d0u, gp_[esi] + 0x30u, 2));
        gp_[eax] = load(0x3394d4u, descriptor_word());
        at(0x3394d8u);
        gp_[edx] = gp_[ebx];
        at(0x3394dau);
        gp_[edx] = flags_.shift(gp_[edx], 4u, 4);
        at(0x3394ddu);
        gp_[ecx] = flags_.logic(0, 4);
        at(0x3394dfu);
        gp_[eax] = flags_.logic(gp_[eax] & 0xaaaaaaaau, 4);
        at(0x3394e4u);
        flags_.minus(gp_[eax], 0xaaaaaaaau, 4);
        store(0x3394e9u, stack(0x10u), gp_[edx]);
        at(0x3394edu);
        gp_[ebp] = 0x80000000u;
        store(0x3394f2u, stack(0x20u), gp_[ecx]);
        at(0x3394f6u);
        if (flags_.zf)
            return false;
        at(0x3394fcu);
        return true;
    }

    void find_free_bit() {
        gp_[eax] = load(0x339506u, descriptor_word());
        at(0x33950au);
        flags_.logic(gp_[ebp] & gp_[eax], 4);
        at(0x33950cu);
        if (flags_.zf)
            return;
        at(0x33950eu);
        do {
            at(0x339510u);
            gp_[ebp] = flags_.right(gp_[ebp], 2u, 4, false);
            at(0x339513u);
            gp_[ecx] = flags_.increment(gp_[ecx], 4, false);
            at(0x339514u);
            flags_.logic(gp_[ebp] & gp_[eax], 4);
            at(0x339516u);
        } while (!flags_.zf);
        store(0x339518u, stack(0x20u), gp_[ecx]);
    }

    template<class Dispatch>
    bool fill_bitmap_word(Dispatch &dispatch) {
        for (;;) {
            find_free_bit();
            at(0x33951cu);
            flags_.minus(gp_[ecx], 16u, 4);
            at(0x33951fu);
            if (less()) {
                at(0x339521u);
                gp_[edx] = flags_.plus(gp_[edx], gp_[ecx], 4);
                gp_[ecx] = load(0x339523u, gp_[esi] + 0x34u);
                gp_[eax] = sign_extend_short(load(0x339526u, gp_[ecx] + 0x50u, 2));
                at(0x33952au);
                flags_.minus(gp_[edx], gp_[eax], 4);
                store(0x33952cu, stack(0x14u), gp_[edx]);
                at(0x339530u);
                if (!less())
                    return false;
                append_slot(dispatch);
                if (!less())
                    return true;
            } else {
                push(0x339591u, 1u);
                push(0x339593u, 0x420d40u);
                push(0x339598u, 0x33959du);
                dispatch(state_, 0x334f40u, 0x339598u);
                at(0x33959du);
                gp_[esp] = flags_.plus(gp_[esp], 8u, 4);
            }
            gp_[ecx] = load(0x3395a0u, descriptor_word());
            at(0x3395a4u);
            gp_[ecx] = flags_.logic(gp_[ecx] & 0xaaaaaaaau, 4);
            at(0x3395aau);
            flags_.minus(gp_[ecx], 0xaaaaaaaau, 4);
            at(0x3395b0u);
            if (flags_.zf)
                return false;
            gp_[ecx] = load(0x3394feu, stack(0x20u));
            gp_[edx] = load(0x339502u, stack(0x10u));
        }
    }

    template<class Dispatch>
    bool walk_available_descriptors(Dispatch &dispatch) {
        gp_[ecx] = load(0x339c24u, gp_[ebp] + 0x30u);
        at(0x339c27u);
        flags_.logic(gp_[ecx], 4);
        at(0x339c29u);
        if (flags_.zf)
            return false;
        at(0x339c2bu);
        do {
            gp_[eax] = load(0x339c30u, gp_[ecx] + 0x24u);
            at(0x339c33u);
            flags_.minus(gp_[eax], 0xffffffffu, 4);
            gp_[esi] = load(0x339c36u, gp_[ecx] + 4u);
            at(0x339c39u);
            if (!flags_.zf) {
                const auto requested_class = load(0x339c3bu, gp_[ebp] + 0x24u);
                flags_.minus(gp_[eax], requested_class, 4);
                at(0x339c3eu);
            }
            if (flags_.zf) {
                gp_[eax] = load(0x339c40u, stack(0x18u));
                push(0x339c44u, gp_[edi]);
                push(0x339c45u, gp_[eax]);
                push(0x339c46u, gp_[ebx]);
                push(0x339c47u, 0x339c4cu);
                reserve_descriptor_batch(dispatch);
                at(0x339c4cu);
                flags_.logic(gp_[eax], 1);
                at(0x339c4eu);
                if (!flags_.zf)
                    return true;
            }
            at(0x339c50u);
            flags_.logic(gp_[esi], 4);
            at(0x339c52u);
            gp_[ecx] = gp_[esi];
            at(0x339c54u);
        } while (!flags_.zf);
        return false;
    }

    bool compact_partial_batch() {
        gp_[ecx] = load(0x339c65u, gp_[ebx]);
        at(0x339c67u);
        flags_.minus(gp_[ecx], gp_[edi], 4);
        at(0x339c69u);
        if (!less())
            return true;
        at(0x339c6bu);
        flags_.logic(gp_[ecx], 4);
        at(0x339c6du);
        if (!greater())
            return false;
        at(0x339c6fu);
        gp_[edi] = flags_.minus(gp_[edi], gp_[ecx], 4);
        at(0x339c71u);
        flags_.logic(gp_[ecx], 4);
        at(0x339c73u);
        if (!greater())
            return true;
        gp_[edx] = load(0x339c75u, stack(0x18u));
        at(0x339c79u);
        gp_[ecx] = gp_[edx] + gp_[edi] * 4u;
        at(0x339c7cu);
        do {
            gp_[esi] = load(0x339c80u, gp_[ecx]);
            store(0x339c82u, gp_[edx] + gp_[eax] * 4u, gp_[esi]);
            gp_[esi] = load(0x339c85u, gp_[ebx]);
            at(0x339c87u);
            gp_[eax] = flags_.increment(gp_[eax], 4, false);
            at(0x339c88u);
            gp_[ecx] = flags_.plus(gp_[ecx], 4u, 4);
            at(0x339c8bu);
            flags_.minus(gp_[eax], gp_[esi], 4);
            at(0x339c8du);
        } while (less());
        return true;
    }

public:
    explicit QueueFill(State &state) : state_(state) {}

    // 339490 fills the requested tail of the output array from one descriptor.
    template<class Dispatch>
    void reserve_descriptor_batch(Dispatch &dispatch) {
        if (begin_descriptor_batch()) {
            do {
                if (begin_bitmap_word() && fill_bitmap_word(dispatch)) {
                    leave_descriptor_batch(true);
                    return;
                }
                increment_memory(0x3395b6u, gp_[esi] + 0x30u, false);
                state_.set(edx, load(0x3395bau, gp_[esi] + 0x30u, 2), 2, 0);
                const auto words = load(0x3395beu, stack(0x18u), 2);
                flags_.minus(gp_[edx], words, 2);
                at(0x3395c3u);
            } while (less());
        }
        leave_descriptor_batch(false);
    }

    // 339C10 walks the class's descriptor list and requests new backing if needed.
    template<class Dispatch>
    void reserve_class_batch(Dispatch &&dispatch) {
        push(0x339c10u, gp_[ebx]);
        gp_[ebx] = load(0x339c11u, stack(8u));
        push(0x339c15u, gp_[ebp]);
        push(0x339c16u, gp_[esi]);
        push(0x339c17u, gp_[edi]);
        gp_[edi] = load(0x339c18u, stack(0x1cu));
        at(0x339c1cu);
        gp_[ebp] = gp_[ecx];
        store(0x339c1eu, gp_[ebx], 0);
        bool filled;
        for (;;) {
            filled = walk_available_descriptors(dispatch);
            if (filled)
                break;
            gp_[ecx] = load(0x339c56u, gp_[ebp] + 8u);
            push(0x339c59u, 0xffffffffu);
            push(0x339c5bu, gp_[ebp]);
            push(0x339c5cu, 0x339c61u);
            dispatch(state_, 0x3355a0u, 0x339c5cu);
            at(0x339c61u);
            flags_.logic(gp_[eax], 4);
            at(0x339c63u);
            if (flags_.zf) {
                filled = compact_partial_batch();
                break;
            }
        }
        const auto first = filled ? 0x339c8fu : 0x339c98u;
        pop(first, edi);
        pop(first + 1u, esi);
        pop(first + 2u, ebp);
        at(first + 3u);
        state_.set(eax, filled ? 1u : flags_.logic(0, 1), 1, 0);
        pop(first + 5u, ebx);
        leave(first + 6u);
    }
};

} // namespace halo2::native_replication_queue_fill_detail
