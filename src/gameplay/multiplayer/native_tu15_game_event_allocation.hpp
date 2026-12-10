#pragma once

#include "gameplay/multiplayer/native_tu15_replication_store.hpp"
#include "physics/runtime/native_tu15_two_bone_solve.hpp"

namespace halo2::native_game_event_allocation_detail {

using namespace native_object_tick_detail::boundary;

template<class State>
class EventAllocation {
    State &state_;
    decltype(State::gp) &gp_ = state_.gp;
    decltype(State::flags) &flags_ = state_.flags;
    decltype(State::observe) &observer_ = state_.observe;
    static constexpr std::uint32_t allocator_global = 0x4e5458u;
    static constexpr std::uint32_t none = 0xffffffffu;

    void at(std::uint32_t site) { state_.instruction_literal(site); }
    std::uint32_t local(unsigned offset) const { return gp_[esp] + offset; }

    std::uint32_t load(std::uint32_t site, std::uint32_t address, unsigned width = 4) {
        at(site);
        return physics_step_detail::r(state_.memory, address, width);
    }

    void store(std::uint32_t site, std::uint32_t address, std::uint32_t value) {
        at(site);
        physics_step_detail::w(state_.memory, observer_, site, address, 4, value);
    }

    void push(std::uint32_t site, std::uint32_t value) {
        at(site);
        native_two_bone_solve::push_word(state_, site, value);
    }

    void pop(std::uint32_t site, unsigned reg) {
        at(site);
        gp_[reg] = state_.pop();
    }

    template<class Dispatch>
    void call_allocator(Dispatch &dispatch, std::uint32_t site, unsigned vtable_register,
                        unsigned slot) {
        const auto target = load(site, gp_[vtable_register] + slot);
        native_two_bone_solve::push_word(state_, site, site + 3u);
        dispatch(state_, target, site);
    }

    void initialize_record() {
        at(0x8dc3bu);
        gp_[ecx] = flags_.logic(none, 4);
        store(0x8dc3eu, gp_[eax] + 4u, gp_[ecx]);
        store(0x8dc41u, gp_[eax] + 0xcu, gp_[ecx]);
        store(0x8dc44u, gp_[eax], gp_[edi]);
        store(0x8dc46u, gp_[eax] + 0x10u, gp_[ecx]);
        store(0x8dc49u, gp_[eax] + 0x14u, gp_[ecx]);
        at(0x8dc4cu);
        gp_[ecx] = gp_[ebx] + 0x4cu;
        store(0x8dc4fu, gp_[eax] + 0x18u, gp_[edi]);
        store(0x8dc52u, gp_[eax] + 0x1cu, gp_[edi]);
        store(0x8dc55u, gp_[eax] + 0x20u, gp_[edi]);
        store(0x8dc58u, gp_[eax] + 0x24u, gp_[edi]);

        const auto list_head = load(0x8dc5bu, gp_[ecx]);
        flags_.minus(list_head, gp_[edi], 4);
        at(0x8dc5du);
        if (!flags_.zf) {
            at(0x8dc5fu);
            do {
                gp_[ecx] = load(0x8dc60u, gp_[ecx]);
                gp_[edx] = load(0x8dc62u, gp_[ecx] + 0x28u);
                at(0x8dc65u);
                gp_[ecx] = flags_.plus(gp_[ecx], 0x28u, 4);
                at(0x8dc68u);
                flags_.minus(gp_[edx], gp_[edi], 4);
                at(0x8dc6au);
            } while (!flags_.zf);
        }
        store(0x8dc6cu, gp_[ecx], gp_[eax]);
        store(0x8dc6eu, gp_[eax] + 0x28u, gp_[edi]);
        gp_[ecx] = load(0x8dc71u, gp_[ebx] + 0x48u);
        at(0x8dc74u);
        gp_[ecx] = flags_.increment(gp_[ecx], 4, false);
        pop(0x8dc75u, edi);
        store(0x8dc76u, gp_[ebx] + 0x48u, gp_[ecx]);
        pop(0x8dc79u, esi);
        at(0x8dc7au);
        (void)state_.pop();
    }

    void copy_units(std::uint32_t site, unsigned width) {
        at(site);
        while (gp_[ecx]) {
            const auto source = gp_[esi];
            const auto destination = gp_[edi];
            const auto delta = (state_.other_flags & 0x400u) ? 0u - width : width;
            const auto value = physics_step_detail::r(state_.memory, source, width);
            native_replication_store_detail::store_and_commit(state_, site, destination, width, value, [&] {
                gp_[esi] += delta;
                gp_[edi] += delta;
                --gp_[ecx];
            });
            at(site);
        }
    }

    void finish_payload() {
        at(0x8ef2bu);
        gp_[ecx] = gp_[esi];
        at(0x8ef2du);
        gp_[edx] = gp_[ecx];
        store(0x8ef2fu, gp_[ebx] + 0x1cu, gp_[esi]);
        gp_[esi] = load(0x8ef32u, local(0xcu));
        at(0x8ef36u);
        gp_[ecx] = flags_.right(gp_[ecx], 2u, 4, false);
        store(0x8ef39u, gp_[ebx] + 0x18u, gp_[eax]);
        at(0x8ef3cu);
        gp_[edi] = gp_[eax];
        copy_units(0x8ef3eu, 4);
        at(0x8ef40u);
        gp_[ecx] = gp_[edx];
        at(0x8ef42u);
        gp_[ecx] = flags_.logic(gp_[ecx] & 3u, 4);
        copy_units(0x8ef45u, 1);
        pop(0x8ef47u, edi);
        at(0x8ef48u);
        state_.set(eax, 1, 1, 0);
        pop(0x8ef4au, esi);
        at(0x8ef4bu);
        (void)state_.pop();
        gp_[esp] += 4;
    }

public:
    explicit EventAllocation(State &state) : state_(state) {}

    // 8DC00 acquires a 44-byte record and links it to the pending event list.
    template<class Dispatch>
    void allocate_record(Dispatch dispatch) {
        push(0x8dc00u, gp_[esi]);
        gp_[esi] = load(0x8dc01u, allocator_global);
        gp_[ecx] = load(0x8dc07u, gp_[esi]);
        gp_[eax] = load(0x8dc09u, gp_[ecx]);
        push(0x8dc0bu, gp_[edi]);
        at(0x8dc0cu);
        gp_[edi] = flags_.logic(0, 4);
        push(0x8dc0eu, gp_[edi]);
        push(0x8dc0fu, gp_[edi]);
        push(0x8dc10u, 0x2cu);
        call_allocator(dispatch, 0x8dc12u, eax, 0x14u);
        at(0x8dc15u);
        flags_.minus(gp_[eax], gp_[edi], 4);
        at(0x8dc17u);
        if (flags_.zf) {
            gp_[ecx] = load(0x8dc19u, gp_[esi]);
            gp_[edx] = load(0x8dc1bu, gp_[ecx]);
            push(0x8dc1du, gp_[edi]);
            call_allocator(dispatch, 0x8dc1eu, edx, 0x28u);
            gp_[ecx] = load(0x8dc21u, gp_[esi]);
            gp_[eax] = load(0x8dc23u, gp_[ecx]);
            push(0x8dc25u, gp_[edi]);
            push(0x8dc26u, gp_[edi]);
            push(0x8dc27u, 0x2cu);
            call_allocator(dispatch, 0x8dc29u, eax, 0x14u);
            at(0x8dc2cu);
            flags_.minus(gp_[eax], gp_[edi], 4);
            at(0x8dc2eu);
        }

        if (!flags_.zf) {
            gp_[edx] = load(0x8dc30u, gp_[esi] + 4u);
            at(0x8dc33u);
            gp_[edx] = flags_.increment(gp_[edx], 4, false);
            at(0x8dc34u);
            flags_.minus(gp_[eax], gp_[edi], 4);
            store(0x8dc36u, gp_[esi] + 4u, gp_[edx]);
            at(0x8dc39u);
            if (!flags_.zf) {
                initialize_record();
                return;
            }
        }
        pop(0x8dc7bu, edi);
        at(0x8dc7cu);
        gp_[eax] = flags_.logic(0, 4);
        pop(0x8dc7eu, esi);
        at(0x8dc7fu);
        (void)state_.pop();
    }

    // 8EEF0 acquires space for the exact requested payload and attaches it
    // to the record. The original allocator owns the allocation and retry.
    template<class Dispatch>
    void copy_payload(Dispatch dispatch) {
        push(0x8eef0u, gp_[esi]);
        push(0x8eef1u, gp_[edi]);
        gp_[edi] = load(0x8eef2u, allocator_global);
        gp_[ecx] = load(0x8eef8u, gp_[edi]);
        push(0x8eefau, 0);
        at(0x8eefcu);
        gp_[esi] = gp_[eax];
        gp_[eax] = load(0x8eefeu, gp_[ecx]);
        push(0x8ef00u, 0);
        push(0x8ef02u, gp_[esi]);
        call_allocator(dispatch, 0x8ef03u, eax, 0x14u);
        at(0x8ef06u);
        flags_.logic(gp_[eax], 4);
        at(0x8ef08u);
        if (flags_.zf) {
            gp_[ecx] = load(0x8ef0au, gp_[edi]);
            gp_[edx] = load(0x8ef0cu, gp_[ecx]);
            push(0x8ef0eu, gp_[eax]);
            call_allocator(dispatch, 0x8ef0fu, edx, 0x28u);
            gp_[ecx] = load(0x8ef12u, gp_[edi]);
            gp_[eax] = load(0x8ef14u, gp_[ecx]);
            push(0x8ef16u, 0);
            push(0x8ef18u, 0);
            push(0x8ef1au, gp_[esi]);
            call_allocator(dispatch, 0x8ef1bu, eax, 0x14u);
            at(0x8ef1eu);
            flags_.logic(gp_[eax], 4);
            at(0x8ef20u);
        }
        if (!flags_.zf) {
            const auto counter = gp_[edi] + 4u;
            const auto old = load(0x8ef22u, counter);
            auto committed = flags_;
            const auto next = committed.increment(old, 4, false);
            native_replication_store_detail::store_and_commit(state_, 0x8ef22u, counter, 4, next,
                [&] { flags_ = committed; });
        }
        at(0x8ef25u);
        state_.set(ecx, flags_.logic(0, 1), 1, 0);
        at(0x8ef27u);
        flags_.logic(gp_[eax], 4);
        at(0x8ef29u);
        if (!flags_.zf) {
            finish_payload();
            return;
        }
        pop(0x8ef4eu, edi);
        at(0x8ef4fu);
        state_.set(eax, gp_[ecx] & 0xffu, 1, 0);
        pop(0x8ef51u, esi);
        at(0x8ef52u);
        (void)state_.pop();
        gp_[esp] += 4;
    }
};

} // namespace halo2::native_game_event_allocation_detail
