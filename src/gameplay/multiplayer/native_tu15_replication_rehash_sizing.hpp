#pragma once

#include "halo2/native_tu15_replication_lookup_fields.hpp"
#include "physics/runtime/native_tu15_two_bone_solve.hpp"

namespace halo2::native_replication_rehash_sizing_detail {

using namespace native_object_tick_detail::boundary;

template<class State>
class RehashSizing {
    State &state_;
    decltype(State::gp) &gp_ = state_.gp;
    decltype(State::flags) &flags_ = state_.flags;

    void at(std::uint32_t site) { state_.instruction_literal(site); }
    std::uint32_t stack(unsigned offset) const { return gp_[esp] + offset; }

    std::uint32_t load(std::uint32_t site, std::uint32_t address) {
        at(site);
        return physics_step_detail::r(state_.memory, address);
    }

    void store(std::uint32_t site, std::uint32_t address, std::uint32_t value) {
        at(site);
        physics_step_detail::w(state_.memory, state_.observe, site, address, 4, value);
    }

    void push(std::uint32_t site, std::uint32_t value) {
        at(site);
        native_two_bone_solve::push_word(state_, site, value);
    }

    void leave(std::uint32_t site) {
        at(site);
        (void)state_.pop();
    }

    void remove_arguments(std::uint32_t site, unsigned bytes) {
        at(site);
        gp_[esp] = flags_.plus(gp_[esp], bytes, 4);
    }

    bool greater() const { return !flags_.zf && flags_.sf == flags_.of; }

public:
    explicit RehashSizing(State &state) : state_(state) {}

    // 1AB690 is the page granularity virtual method of the replication arena.
    void query_page_granularity() {
        at(0x1ab690u);
        gp_[eax] = native_replication_lookup_fields::arena_page_bytes;
        leave(0x1ab695u);
    }

    // 338EE0 tests the source alignment expression value & (value - 1).
    void test_power_of_two_bits() {
        gp_[eax] = load(0x338ee0u, stack(4u));
        at(0x338ee4u);
        gp_[ecx] = gp_[eax] - 1u;
        at(0x338ee7u);
        gp_[ecx] = flags_.logic(gp_[ecx] & gp_[eax], 4);
        at(0x338ee9u);
        gp_[ecx] = flags_.minus(0, gp_[ecx], 4);
        at(0x338eebu);
        state_.set(ecx, flags_.borrow(gp_[ecx], gp_[ecx], 1), 1, 0);
        at(0x338eedu);
        state_.set(ecx, flags_.increment(gp_[ecx], 1, false), 1, 0);
        at(0x338eefu);
        state_.set(eax, gp_[ecx], 1, 0);
        leave(0x338ef1u);
    }

    // 338EB0 reports the exponent of a positive power of two.
    void query_bucket_exponent() {
        gp_[eax] = load(0x338eb0u, stack(4u));
        at(0x338eb4u);
        flags_.logic(gp_[eax], 4);
        at(0x338eb6u);
        if (greater()) {
            at(0x338eb8u);
            gp_[ecx] = flags_.logic(0, 4);
            at(0x338ebau);
            flags_.logic(gp_[eax] & 1u, 1);
            at(0x338ebcu);
            if (flags_.zf) {
                at(0x338ebeu);
                do {
                    at(0x338ec0u);
                    gp_[eax] = flags_.right(gp_[eax], 1, 4, true);
                    at(0x338ec2u);
                    gp_[ecx] = flags_.increment(gp_[ecx], 4, false);
                    at(0x338ec3u);
                    flags_.logic(gp_[eax] & 1u, 1);
                    at(0x338ec5u);
                } while (flags_.zf);
            }
            at(0x338ec7u);
            flags_.minus(gp_[eax], 1, 4);
            at(0x338ecau);
            if (flags_.zf) {
                gp_[eax] = load(0x338eccu, stack(8u));
                store(0x338ed0u, gp_[eax], gp_[ecx]);
                at(0x338ed2u);
                state_.set(eax, 1, 1, 0);
                leave(0x338ed4u);
                return;
            }
        }
        at(0x338ed5u);
        state_.set(eax, flags_.logic(0, 1), 1, 0);
        leave(0x338ed7u);
    }

    // 337BA3 begins after the caller acquired the rehash lock. Prepare the
    // two table layouts and return the capacity decision made by 337B50.
    template<class Dispatch>
    bool prepare_after_lock(Dispatch &&dispatch) {
        gp_[ecx] = load(0x337ba3u, gp_[esi] + 0x38u);
        gp_[eax] = load(0x337ba6u, gp_[ecx]);
        push(0x337ba8u, gp_[ebx]);
        push(0x337ba9u, gp_[ebp]);
        push(0x337baau, gp_[edi]);
        const auto granularity_method = load(0x337babu, gp_[eax] + 4u);
        native_two_bone_solve::push_word(state_, 0x337babu, 0x337baeu);
        if (granularity_method == 0x1ab690u)
            query_page_granularity();
        else
            dispatch(state_, granularity_method, 0x337babu);
        gp_[ecx] = load(0x337baeu, gp_[esi] + 0x14u);
        at(0x337bb1u);
        gp_[edi] = gp_[eax];
        gp_[eax] = load(0x337bb3u, gp_[esi] + 4u);
        at(0x337bb6u);
        gp_[edx] = gp_[eax] * 2u;
        at(0x337bb9u);
        gp_[ebp] = gp_[ecx] * 2u;
        at(0x337bbcu);
        gp_[edi] = flags_.increment(gp_[edi], 4, true);
        store(0x337bbdu, stack(0x18u), gp_[edx]);
        at(0x337bc1u);
        gp_[ebx] = gp_[edx] * 8u;
        at(0x337bc8u);
        gp_[ecx] = flags_.shift(gp_[ecx], 3u, 4);
        at(0x337bcbu);
        gp_[edx] = gp_[edi] + 1u;
        at(0x337bceu);
        gp_[ecx] += gp_[eax] * 8u;
        push(0x337bd1u, gp_[edx]);
        store(0x337bd2u, stack(0x2cu), gp_[ecx]);
        push(0x337bd6u, 0x337bdbu);
        test_power_of_two_bits();
        remove_arguments(0x337bdbu, 4u);
        at(0x337bdeu);
        flags_.logic(gp_[eax], 1);
        at(0x337be0u);
        if (flags_.zf)
            return false;

        gp_[eax] = load(0x337be6u, stack(0x18u));
        at(0x337beau);
        flags_.logic(gp_[eax], 4);
        at(0x337becu);
        if (!greater())
            return false;
        at(0x337bf2u);
        gp_[ecx] = stack(0x14u);
        push(0x337bf6u, gp_[ecx]);
        push(0x337bf7u, gp_[eax]);
        push(0x337bf8u, 0x337bfdu);
        query_bucket_exponent();
        remove_arguments(0x337bfdu, 8u);
        at(0x337c00u);
        flags_.logic(gp_[eax], 1);
        at(0x337c02u);
        if (flags_.zf)
            return false;
        at(0x337c08u);
        flags_.logic(gp_[ebp], 4);
        at(0x337c0au);
        if (!greater())
            return false;
        at(0x337c10u);
        gp_[edx] = stack(0x10u);
        push(0x337c14u, gp_[edx]);
        push(0x337c15u, gp_[ebp]);
        push(0x337c16u, 0x337c1bu);
        query_bucket_exponent();
        remove_arguments(0x337c1bu, 8u);
        at(0x337c1eu);
        flags_.logic(gp_[eax], 1);
        at(0x337c20u);
        if (flags_.zf)
            return false;

        gp_[ecx] = load(0x337c26u, gp_[esi] + 4u);
        at(0x337c29u);
        gp_[eax] = gp_[ecx];
        at(0x337c2bu);
        gp_[edx] = 0u - (gp_[eax] >> 31u);
        at(0x337c2cu);
        gp_[edx] = flags_.logic(gp_[edx] & 3u, 4);
        at(0x337c2fu);
        gp_[eax] = flags_.plus(gp_[eax], gp_[edx], 4);
        gp_[edx] = load(0x337c31u, gp_[esi] + 0x78u);
        at(0x337c34u);
        gp_[eax] = flags_.right(gp_[eax], 2u, 4, true);
        at(0x337c37u);
        gp_[eax] = flags_.plus(gp_[eax], gp_[edx], 4);
        at(0x337c39u);
        flags_.minus(gp_[eax], gp_[ecx], 4);
        at(0x337c3bu);
        return greater();
    }
};

} // namespace halo2::native_replication_rehash_sizing_detail
