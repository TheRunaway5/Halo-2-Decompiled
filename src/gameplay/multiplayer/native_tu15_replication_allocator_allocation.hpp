#pragma once

#include "gameplay/multiplayer/native_tu15_replication_allocator_method_frame.hpp"
#include "gameplay/multiplayer/native_tu15_replication_class_allocation.hpp"
#include "gameplay/multiplayer/native_tu15_replication_size_class.hpp"
#include "gameplay/multiplayer/native_tu15_replication_store.hpp"

namespace halo2::native_replication_allocator_allocation_detail {

using namespace native_object_tick_detail::boundary;

template<class State>
class AllocatorAllocation {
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
        gp_[esp] += 12u;
    }

    bool greater() const { return !flags_.zf && flags_.sf == flags_.of; }

    void clear_units(std::uint32_t site, unsigned width) {
        at(site);
        while (gp_[ecx]) {
            const auto step = (state_.other_flags & 0x400u) ? 0u - width : width;
            native_replication_store_detail::store_and_commit(state_, site, gp_[edi], width, 0, [&] {
                gp_[edi] += step;
                --gp_[ecx];
            });
            at(site);
        }
    }

    void report_allocation() {
        at(0x33621bu);
        flags_.logic(gp_[edx], 4);
        at(0x33621du);
        if (!flags_.zf) {
            gp_[eax] = load(0x33621fu, stack(0xcu));
            at(0x336223u);
            flags_.logic(gp_[eax], 4);
            at(0x336225u);
            if (!flags_.zf)
                store(0x336227u, gp_[eax], gp_[esi]);
            state_.set(eax, load(0x336229u, stack(0x10u), 1), 1, 0);
            at(0x33622du);
            flags_.logic(gp_[eax], 1);
            at(0x33622fu);
            if (!flags_.zf) {
                push(0x336231u, gp_[edi]);
                at(0x336232u);
                gp_[ecx] = gp_[esi];
                at(0x336234u);
                gp_[ecx] = flags_.right(gp_[ecx], 2u, 4, false);
                at(0x336237u);
                gp_[eax] = flags_.logic(0, 4);
                at(0x336239u);
                gp_[edi] = gp_[edx];
                clear_units(0x33623bu, 4u);
                at(0x33623du);
                gp_[ecx] = gp_[esi];
                at(0x33623fu);
                gp_[ecx] = flags_.logic(gp_[ecx] & 3u, 4);
                clear_units(0x336242u, 1u);
                pop(0x336244u, edi);
            }
        }
        at(0x336245u);
        gp_[eax] = gp_[edx];
        pop(0x336247u, esi);
        leave(0x336248u);
    }

public:
    explicit AllocatorAllocation(State &state) : state_(state) {}

    // 3361F0 selects a pooled or direct class and publishes the true size.
    template<class Dispatch>
    void allocate_from_state(Dispatch &dispatch, std::uint32_t allocator_return_slot) {
        state_.set(edx, load(0x3361f0u, gp_[ecx] + 1u, 1), 1, 0);
        at(0x3361f3u);
        gp_[eax] = flags_.logic(0, 4);
        at(0x3361f5u);
        flags_.logic(gp_[edx], 1);
        at(0x3361f7u);
        if (flags_.zf) {
            leave(0x336248u);
            return;
        }
        push(0x3361f9u, gp_[esi]);
        gp_[esi] = load(0x3361fau, stack(8u));
        at(0x3361feu);
        flags_.logic(gp_[esi], 4);
        at(0x336200u);
        if (!greater()) {
            at(0x336259u);
            gp_[eax] = flags_.logic(0, 4);
            pop(0x33625bu, esi);
            leave(0x33625cu);
            return;
        }
        const auto limit = load(0x336202u, gp_[ecx] + 0x18u);
        flags_.minus(gp_[esi], limit, 4);
        push(0x336205u, gp_[esi]);
        at(0x336206u);
        if (greater()) {
            gp_[ecx] = load(0x33624bu, gp_[ecx] + 0x38u);
            push(0x33624eu, 0);
            push(0x336250u, 0x336255u);
            native_replication_class_allocation_detail::ClassAllocation{state_, allocator_return_slot}
                .allocate_direct(dispatch);
            at(0x336255u);
            gp_[edx] = gp_[eax];
            at(0x336257u);
        } else {
            push(0x336208u, 0x33620du);
            native_replication_size_class_detail::select(state_);
            at(0x33620du);
            gp_[esi] = gp_[eax];
            at(0x33620fu);
            gp_[ecx] = gp_[esi];
            push(0x336211u, 0x336216u);
            native_replication_class_allocation_detail::ClassAllocation{state_, allocator_return_slot}
                .allocate_pooled(dispatch);
            gp_[esi] = load(0x336216u, gp_[esi] + 0x1cu);
            at(0x336219u);
            gp_[edx] = gp_[eax];
        }
        report_allocation();
    }

    // 3343C0 owns the normal allocator method and original size checks.
    template<class Dispatch>
    void run(Dispatch &&dispatch) {
        const auto allocator_return_slot = gp_[esp];
        native_replication_allocator_frame_detail::enter(state_, 0x3343c0u, 0x420788u);
        const auto magic = load(0x3343f0u, gp_[ecx] + 0x28u);
        flags_.minus(magic, 0xdeadbeefu, 4);
        at(0x3343f7u);
        if (flags_.zf) {
            gp_[eax] = load(0x3343f9u, gp_[ebp] + 8u);
            at(0x3343fcu);
            flags_.logic(gp_[eax], 4);
            at(0x3343feu);
            if (flags_.sf == flags_.of) {
                at(0x334400u);
                if (flags_.zf) {
                    at(0x334402u);
                    gp_[eax] = 1u;
                }
                gp_[edx] = load(0x334407u, gp_[ebp] + 0x10u);
                push(0x33440au, gp_[edx]);
                gp_[edx] = load(0x33440bu, gp_[ebp] + 0xcu);
                push(0x33440eu, gp_[edx]);
                push(0x33440fu, gp_[eax]);
                gp_[ecx] = load(0x334410u, gp_[ecx] + 0xcu);
                push(0x334413u, 0x334418u);
                allocate_from_state(dispatch, allocator_return_slot);
                store(0x334418u, gp_[ebp] - 4u, 0xffffffffu);
                native_replication_allocator_frame_detail::leave(state_, 0x33441fu, 12u);
                return;
            }
        }
        store(0x33444fu, gp_[ebp] - 4u, 0xffffffffu);
        at(0x334456u);
        gp_[eax] = flags_.logic(0, 4);
        native_replication_allocator_frame_detail::leave(state_, 0x334458u, 12u);
    }
};

} // namespace halo2::native_replication_allocator_allocation_detail
