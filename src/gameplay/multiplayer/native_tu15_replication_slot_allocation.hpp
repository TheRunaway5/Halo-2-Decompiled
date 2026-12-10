#pragma once

#include "gameplay/multiplayer/native_tu15_replication_descriptor_reclamation.hpp"

namespace halo2::native_replication_slot_allocation_detail {

using namespace native_object_tick_detail::boundary;

template<class State>
class SlotAllocation {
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

    void leave(std::uint32_t site, unsigned arguments) {
        at(site);
        (void)state_.pop();
        gp_[esp] += arguments;
    }

    bool greater() const { return !flags_.zf && flags_.sf == flags_.of; }

    void adjust_short(std::uint32_t site, std::uint32_t address, bool decrement) {
        const auto current = load(site, address, 2);
        const auto next = flags_.increment(current, 2, decrement);
        physics_step_detail::w(state_.memory, state_.observe, site, address, 2, next);
    }

    void return_unallocated() {
        pop(0x339671u, edi);
        pop(0x339672u, esi);
        pop(0x339673u, ebp);
        at(0x339674u);
        gp_[eax] = flags_.logic(0, 4);
        pop(0x339676u, ebx);
        leave(0x339677u, 4u);
    }

    template<class Dispatch>
    bool select_slot(Dispatch &dispatch) {
        const auto hint = std::uint16_t(load(0x339600u, gp_[esi] + 0x30u, 2));
        gp_[ebx] = std::uint32_t(std::bit_cast<std::int16_t>(hint));
        gp_[eax] = load(0x339604u, gp_[esi] + gp_[ebx] * 4u + 0x3cu);
        at(0x339608u);
        gp_[ecx] = gp_[eax];
        at(0x33960au);
        gp_[ecx] = flags_.logic(gp_[ecx] & 0xaaaaaaaau, 4);
        at(0x339610u);
        flags_.minus(gp_[ecx], 0xaaaaaaaau, 4);
        at(0x339616u);
        if (flags_.zf)
            return false;
        at(0x339618u);
        gp_[ecx] = flags_.logic(0, 4);
        at(0x33961au);
        flags_.logic(gp_[eax], 4);
        at(0x33961cu);
        gp_[edx] = 0x80000000u;
        at(0x339621u);
        if (flags_.sf) {
            do {
                at(0x339623u);
                gp_[edx] = flags_.right(gp_[edx], 2u, 4, false);
                at(0x339626u);
                gp_[ecx] = flags_.increment(gp_[ecx], 4, false);
                at(0x339627u);
                flags_.logic(gp_[edx] & gp_[eax], 4);
                at(0x339629u);
            } while (!flags_.zf);
            at(0x33962bu);
            flags_.minus(gp_[ecx], 16u, 4);
            at(0x33962eu);
            if (flags_.sf == flags_.of) {
                push(0x339658u, 1u);
                push(0x33965au, 0x420d68u);
                push(0x33965fu, 0x339664u);
                dispatch(state_, 0x334f40u, 0x33965fu);
                at(0x339664u);
                gp_[esp] = flags_.plus(gp_[esp], 8u, 4);
                return false;
            }
        }
        gp_[eax] = load(0x339630u, gp_[esi] + 0x34u);
        at(0x339633u);
        gp_[edi] = gp_[ebx];
        at(0x339635u);
        gp_[edi] = flags_.shift(gp_[edi], 4u, 4);
        at(0x339638u);
        gp_[edi] = flags_.plus(gp_[edi], gp_[ecx], 4);
        const auto slots = std::uint16_t(load(0x33963au, gp_[eax] + 0x50u, 2));
        gp_[ecx] = std::uint32_t(std::bit_cast<std::int16_t>(slots));
        at(0x33963eu);
        flags_.minus(gp_[edi], gp_[ecx], 4);
        at(0x339640u);
        return flags_.sf != flags_.of;
    }

    template<class Dispatch>
    void commit_slot(Dispatch &dispatch) {
        adjust_short(0x339642u, gp_[esi] + 0x2cu, false);
        state_.set(eax, load(0x339646u, stack(0x14u), 1), 1, 0);
        adjust_short(0x33964au, gp_[esi] + 0x2eu, true);
        at(0x33964eu);
        flags_.logic(gp_[eax], 1);
        at(0x339650u);
        if (flags_.zf) {
            at(0x33967au);
            gp_[eax] = flags_.logic(0, 4);
        } else {
            at(0x339652u);
            gp_[eax] = gp_[edx];
            at(0x339654u);
            gp_[eax] = flags_.right(gp_[eax], 1u, 4, false);
            at(0x339656u);
        }
        const auto bitmap = gp_[esi] + gp_[ebx] * 4u + 0x3cu;
        gp_[ecx] = load(0x33967cu, bitmap);
        at(0x339680u);
        gp_[eax] = flags_.logic(gp_[eax] | gp_[edx], 4);
        at(0x339682u);
        gp_[ecx] = flags_.logic(gp_[ecx] | gp_[eax], 4);
        store(0x339684u, bitmap, gp_[ecx]);
        const auto remaining = load(0x339688u, gp_[esi] + 0x2eu, 2);
        flags_.minus(remaining, 0, 2);
        at(0x33968du);
        if (!greater()) {
            gp_[ecx] = load(0x33968fu, gp_[esi] + 0x34u);
            push(0x339692u, gp_[esi]);
            push(0x339693u, 0x339698u);
            native_replication_descriptor_reclamation_detail::DescriptorReclamation{state_}.detach_from_class(dispatch);
        }
    }

    template<class Dispatch>
    void place_slot(Dispatch &dispatch) {
        gp_[eax] = load(0x339698u, gp_[esi] + 0x20u);
        gp_[esi] = load(0x33969bu, gp_[esi] + 0x34u);
        gp_[ecx] = load(0x33969eu, gp_[esi] + 0x44u);
        push(0x3396a1u, gp_[edi]);
        push(0x3396a2u, gp_[eax]);
        at(0x3396a3u);
        gp_[ecx] = flags_.plus(gp_[ecx], gp_[esi], 4);
        const auto method = load(0x3396a5u, gp_[esi] + 0x40u);
        native_two_bone_solve::push_word(state_, 0x3396a5u, 0x3396a8u);
        switch (method) {
        case 0x339920u: place_shifted(); break;
        case 0x339930u: place_contiguous(); break;
        case 0x339940u: place_grouped(); break;
        default: dispatch(state_, method, 0x3396a5u); break;
        }
        pop(0x3396a8u, edi);
        pop(0x3396a9u, esi);
        pop(0x3396aau, ebp);
        pop(0x3396abu, ebx);
        leave(0x3396acu, 4u);
    }

public:
    explicit SlotAllocation(State &state) : state_(state) {}

    void place_shifted() {
        gp_[ecx] = load(0x339920u, gp_[ecx] + 0x38u);
        gp_[eax] = load(0x339923u, stack(8u));
        at(0x339927u);
        gp_[eax] = flags_.shift(gp_[eax], gp_[ecx] & 0xffu, 4);
        const auto base = load(0x339929u, stack(4u));
        gp_[eax] = flags_.plus(gp_[eax], base, 4);
        leave(0x33992du, 8u);
    }

    void place_contiguous() {
        gp_[eax] = load(0x339930u, gp_[ecx] + 0x1cu);
        const auto index = load(0x339933u, stack(8u));
        gp_[eax] = flags_.product(gp_[eax], index);
        const auto base = load(0x339938u, stack(4u));
        gp_[eax] = flags_.plus(gp_[eax], base, 4);
        leave(0x33993cu, 8u);
    }

    void place_grouped() {
        push(0x339940u, gp_[esi]);
        gp_[esi] = load(0x339941u, stack(0xcu));
        at(0x339945u);
        gp_[eax] = gp_[esi];
        push(0x339947u, gp_[edi]);
        const auto group_size = std::uint16_t(load(0x339948u, gp_[ecx] + 0x52u, 2));
        gp_[edi] = std::uint32_t(std::bit_cast<std::int16_t>(group_size));
        at(0x33994cu);
        gp_[edx] = 0u - (gp_[eax] >> 31);
        at(0x33994du);
        const auto division = native_replication_lookup_fields::divide_class_displacement(
            std::bit_cast<std::int32_t>(gp_[eax]), std::bit_cast<std::int32_t>(gp_[edi]));
        if (!division)
            throw std::runtime_error("Replication slot allocation requires a representable signed division");
        gp_[eax] = std::uint32_t(division->quotient);
        gp_[edx] = std::uint32_t(division->remainder);
        gp_[edx] = load(0x33994fu, stack(0xcu));
        at(0x339953u);
        gp_[edi] = flags_.product(gp_[edi], gp_[eax]);
        at(0x339956u);
        gp_[esi] = flags_.minus(gp_[esi], gp_[edi], 4);
        const auto stride = load(0x339958u, gp_[ecx] + 0x1cu);
        gp_[esi] = flags_.product(gp_[esi], stride);
        gp_[ecx] = load(0x33995cu, gp_[ecx] + 0x3cu);
        at(0x33995fu);
        gp_[eax] = flags_.shift(gp_[eax], gp_[ecx] & 0xffu, 4);
        at(0x339961u);
        gp_[esi] = flags_.plus(gp_[esi], gp_[edx], 4);
        pop(0x339963u, edi);
        at(0x339964u);
        gp_[eax] = flags_.plus(gp_[eax], gp_[esi], 4);
        pop(0x339966u, esi);
        leave(0x339967u, 8u);
    }

    // 3395E0 selects the first available bitmap slot, then places it
    // through the original class's address method.
    template<class Dispatch>
    void run(Dispatch &dispatch) {
        push(0x3395e0u, gp_[ebx]);
        push(0x3395e1u, gp_[ebp]);
        push(0x3395e2u, gp_[esi]);
        at(0x3395e3u);
        gp_[esi] = gp_[ecx];
        const auto available = load(0x3395e5u, gp_[esi] + 0x2eu, 2);
        flags_.minus(available, 0, 2);
        push(0x3395eau, gp_[edi]);
        at(0x3395ebu);
        if (!greater()) {
            return_unallocated();
            return;
        }
        gp_[eax] = load(0x3395f1u, gp_[esi] + 0x34u);
        state_.set(ebp, load(0x3395f4u, gp_[eax] + 0x54u, 2), 2, 0);
        const auto first = load(0x3395f8u, gp_[esi] + 0x30u, 2);
        flags_.minus(first, gp_[ebp] & 0xffffu, 2);
        at(0x3395fcu);
        if (flags_.sf != flags_.of) {
            at(0x3395feu);
            do {
                if (select_slot(dispatch)) {
                    commit_slot(dispatch);
                    place_slot(dispatch);
                    return;
                }
                adjust_short(0x339667u, gp_[esi] + 0x30u, false);
                const auto next = load(0x33966bu, gp_[esi] + 0x30u, 2);
                flags_.minus(next, gp_[ebp] & 0xffffu, 2);
                at(0x33966fu);
            } while (flags_.sf != flags_.of);
        }
        return_unallocated();
    }
};

} // namespace halo2::native_replication_slot_allocation_detail
