#pragma once

#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_replication_entity_detail {

// 8DA50 reserves one row in the authority's 1,024-entry entity slot bank.
// The cursor moves only when a slot is reserved. The wrapped scan reloads
// the cursor after each occupied slot, as the original does.
template<class State>
class Reservation {
    State &state_;
    decltype(State::gp) &gp_ = state_.gp;
    decltype(State::flags) &flags_ = state_.flags;

    static constexpr unsigned eax = 0, ecx = 1, edx = 2, esi = 6, edi = 7;
    static constexpr std::uint32_t slots = 0x44u, cursor = 0x2044u, capacity = 0x400u;
    static constexpr std::uint32_t none = 0xffffffffu;

    void at(std::uint32_t site) {
        if (state_.services.instruction)
            state_.services.instruction(site);
    }

    std::uint32_t load(std::uint32_t site, std::uint32_t address, unsigned bytes = 4) {
        at(site);
        return physics_step_detail::r(state_.memory, address, bytes);
    }

    void store(std::uint32_t site, std::uint32_t address, unsigned bytes, std::uint32_t value) {
        at(site);
        physics_step_detail::w(state_.memory, state_.observe, site, address, bytes, value);
    }

    bool less() const { return flags_.sf != flags_.of; }

    void leave(std::uint32_t site) {
        at(site);
        gp_[edi] = state_.pop();
        at(site + 1u);
        state_.pop();
    }

    bool find_forward() {
        at(0x8da64u);
        gp_[edx] = gp_[esi] + slots + gp_[ecx] * 8u;
        do {
            flags_.logic(load(0x8da68u, gp_[edx], 1) & 1u, 1);
            at(0x8da6bu);
            if (flags_.zf) {
                at(0x8da7bu);
                flags_.minus(gp_[ecx], none, 4);
                at(0x8da7eu);
                gp_[eax] = gp_[ecx];
                at(0x8da80u);
                return !flags_.zf;
            }
            at(0x8da6du);
            gp_[ecx] = flags_.increment(gp_[ecx], 4, false);
            at(0x8da6eu);
            gp_[edx] = flags_.plus(gp_[edx], 8u, 4);
            at(0x8da71u);
            flags_.minus(gp_[ecx], capacity, 4);
            at(0x8da77u);
        } while (less());
        at(0x8da79u);
        return false;
    }

    void reserve() {
        at(0x8daacu);
        gp_[ecx] = gp_[eax] + 1u;
        at(0x8daafu);
        gp_[ecx] = flags_.logic(gp_[ecx] & 0x800003ffu, 4);
        store(0x8dab5u, gp_[esi] + slots + gp_[eax] * 8u, 1, 1);
        at(0x8dabau);
        if (flags_.sf) {
            at(0x8dabcu);
            gp_[ecx] = flags_.increment(gp_[ecx], 4, true);
            at(0x8dabdu);
            gp_[ecx] = flags_.logic(gp_[ecx] | 0xfffffc00u, 4);
            at(0x8dac3u);
            gp_[ecx] = flags_.increment(gp_[ecx], 4, false);
        }
        store(0x8dac4u, gp_[esi] + cursor, 4, gp_[ecx]);
    }

public:
    explicit Reservation(State &state) : state_(state) {}

    void run() {
        at(0x8da50u);
        state_.push(0x8da50u, gp_[edi]);
        gp_[edi] = load(0x8da51u, gp_[esi] + cursor);
        at(0x8da57u);
        gp_[ecx] = gp_[edi];
        at(0x8da59u);
        gp_[eax] = flags_.logic(none, 4);
        at(0x8da5cu);
        flags_.minus(gp_[ecx], capacity, 4);
        at(0x8da62u);
        if (less() && find_forward()) {
            reserve();
            leave(0x8dacau);
            return;
        }

        at(0x8da82u);
        gp_[ecx] = flags_.logic(0, 4);
        at(0x8da84u);
        flags_.logic(gp_[edi], 4);
        at(0x8da86u);
        if (flags_.zf || less()) {
            leave(0x8dacau);
            return;
        }

        at(0x8da88u);
        gp_[edx] = gp_[esi] + slots;
        at(0x8da8bu);
        do {
            flags_.logic(load(0x8da90u, gp_[edx], 1) & 1u, 1);
            at(0x8da93u);
            if (flags_.zf) {
                at(0x8daa5u);
                flags_.minus(gp_[ecx], none, 4);
                at(0x8daa8u);
                gp_[eax] = gp_[ecx];
                at(0x8daaau);
                if (!flags_.zf)
                    reserve();
                leave(0x8dacau);
                return;
            }
            gp_[edi] = load(0x8da95u, gp_[esi] + cursor);
            at(0x8da9bu);
            gp_[ecx] = flags_.increment(gp_[ecx], 4, false);
            at(0x8da9cu);
            gp_[edx] = flags_.plus(gp_[edx], 8u, 4);
            at(0x8da9fu);
            flags_.minus(gp_[ecx], gp_[edi], 4);
            at(0x8daa1u);
        } while (less());
        leave(0x8daa3u);
    }
};

} // namespace halo2::native_replication_entity_detail
