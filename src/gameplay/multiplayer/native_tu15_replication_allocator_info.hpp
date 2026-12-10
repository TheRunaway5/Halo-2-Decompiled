#pragma once

#include "gameplay/multiplayer/native_tu15_replication_allocator_method_frame.hpp"

namespace halo2::native_replication_allocator_info_detail {

using namespace native_object_tick_detail::boundary;

template<class State>
class AllocatorInformation {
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

    void restore_exception_frame(bool valid_allocator) {
        if (valid_allocator) {
            store(0x3340c0u, gp_[ebp] - 4u, 0xffffffffu);
        } else {
            store(0x3340f7u, gp_[ebp] - 4u, 0xffffffffu);
            at(0x3340feu);
            state_.set(eax, flags_.logic(0, 1), 1, 0);
        }
        native_replication_allocator_frame_detail::leave(state_,
            valid_allocator ? 0x3340c7u : 0x334100u, 8u);
    }

public:
    explicit AllocatorInformation(State &state) : state_(state) {}

    // 335EF0 reads the enabled allocator state's active pools, writing
    // through the original output pointer or the caller's scratch slot.
    template<class Dispatch>
    void query_active_pools(Dispatch dispatch) {
        push(0x335ef0u, gp_[esi]);
        at(0x335ef1u);
        gp_[esi] = gp_[ecx];
        state_.set(eax, load(0x335ef3u, gp_[esi] + 1u, 1), 1, 0);
        at(0x335ef6u);
        flags_.logic(gp_[eax], 1);
        at(0x335ef8u);
        if (flags_.zf) {
            at(0x335f4du);
            state_.set(eax, flags_.logic(0, 1), 1, 0);
            pop(0x335f4fu, esi);
            leave(0x335f50u, 12u);
            return;
        }

        push(0x335efau, gp_[edi]);
        gp_[edi] = load(0x335efbu, stack(0x14u));
        at(0x335effu);
        flags_.logic(gp_[edi], 4);
        at(0x335f01u);
        if (flags_.zf) {
            at(0x335f03u);
            gp_[edi] = stack(0x14u);
        }
        gp_[eax] = load(0x335f07u, gp_[esi] + 0x50u);
        gp_[ecx] = load(0x335f0au, gp_[esi] + 0x44u);
        push(0x335f0du, gp_[ebx]);
        gp_[ebx] = load(0x335f0eu, stack(0x14u));
        push(0x335f12u, gp_[ebp]);
        gp_[ebp] = load(0x335f13u, stack(0x14u));
        push(0x335f17u, gp_[edi]);
        push(0x335f18u, gp_[eax]);
        push(0x335f19u, gp_[ebx]);
        push(0x335f1au, gp_[ebp]);
        push(0x335f1bu, 0x335f20u);
        dispatch(state_, 0x337950u, 0x335f1bu);
        at(0x335f20u);
        flags_.logic(gp_[eax], 1);
        at(0x335f22u);
        if (flags_.zf) {
            gp_[ecx] = load(0x335f24u, gp_[esi] + 0x48u);
            at(0x335f27u);
            flags_.logic(gp_[ecx], 4);
            at(0x335f29u);
            if (!flags_.zf) {
                gp_[edx] = load(0x335f2bu, gp_[esi] + 0x50u);
                push(0x335f2eu, gp_[edi]);
                push(0x335f2fu, gp_[edx]);
                push(0x335f30u, gp_[ebx]);
                push(0x335f31u, gp_[ebp]);
                push(0x335f32u, 0x335f37u);
                dispatch(state_, 0x337950u, 0x335f32u);
                at(0x335f37u);
                flags_.logic(gp_[eax], 1);
                at(0x335f39u);
            }
        }

        if (!flags_.zf) {
            pop(0x335f3bu, ebp);
            pop(0x335f3cu, ebx);
            pop(0x335f3du, edi);
            at(0x335f3eu);
            state_.set(eax, 1, 1, 0);
            pop(0x335f40u, esi);
            leave(0x335f41u, 12u);
        } else {
            pop(0x335f44u, ebp);
            pop(0x335f45u, ebx);
            pop(0x335f46u, edi);
            at(0x335f47u);
            state_.set(eax, flags_.logic(0, 1), 1, 0);
            pop(0x335f49u, esi);
            leave(0x335f4au, 12u);
        }
    }

    // 334070 owns the normal public information-method ABI. Its two
    // platform exception-handler entry points retain their own ownership.
    template<class Dispatch>
    void run(Dispatch dispatch) {
        native_replication_allocator_frame_detail::enter(state_, 0x334070u, 0x420738u);
        const auto magic = load(0x3340a0u, gp_[ecx] + 0x28u);
        flags_.minus(magic, 0xdeadbeefu, 4);
        at(0x3340a7u);
        const bool valid_allocator = flags_.zf;
        if (valid_allocator) {
            gp_[eax] = load(0x3340a9u, gp_[ebp] + 0xcu);
            push(0x3340acu, gp_[eax]);
            push(0x3340adu, 0);
            gp_[edx] = load(0x3340afu, gp_[ebp] + 8u);
            push(0x3340b2u, gp_[edx]);
            gp_[ecx] = load(0x3340b3u, gp_[ecx] + 0xcu);
            push(0x3340b6u, 0x3340bbu);
            query_active_pools(dispatch);
            at(0x3340bbu);
            flags_.logic(gp_[eax], 1);
            at(0x3340bdu);
            state_.set(eax, !flags_.zf, 1, 0);
        }
        restore_exception_frame(valid_allocator);
    }
};

} // namespace halo2::native_replication_allocator_info_detail
