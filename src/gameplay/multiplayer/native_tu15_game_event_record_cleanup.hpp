#pragma once

#include "gameplay/multiplayer/native_tu15_replication_store.hpp"
#include "physics/runtime/native_tu15_two_bone_solve.hpp"

namespace halo2::native_game_event_record_cleanup_detail {

using namespace native_object_tick_detail::boundary;

template<class State>
class EventRecordCleanup {
    State &state_;
    decltype(State::gp) &gp_ = state_.gp;
    decltype(State::flags) &flags_ = state_.flags;

    static constexpr std::uint32_t allocator_global = 0x4e5458u;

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

    void leave(std::uint32_t site, unsigned arguments = 0) {
        at(site);
        (void)state_.pop();
        gp_[esp] += arguments;
    }

    template<class Dispatch>
    void call_virtual(Dispatch &dispatch, std::uint32_t site, std::uint32_t resume,
                      std::uint32_t slot) {
        const auto target = load(site, slot);
        native_two_bone_solve::push_word(state_, site, resume);
        dispatch(state_, target, site);
    }

    void decrement_allocations(std::uint32_t site, std::uint32_t allocator) {
        const auto address = allocator + 4u;
        const auto count = load(site, address);
        auto updated_flags = flags_;
        const auto next = updated_flags.increment(count, 4, true);
        native_replication_store_detail::store_and_commit(
            state_, site, address, 4, next, [&] { flags_ = updated_flags; });
    }

    void unlink_pending_record() {
        at(0x8dc8du);
        for (;;) {
            gp_[ecx] = load(0x8dc90u, gp_[eax]);
            at(0x8dc92u);
            flags_.minus(gp_[ecx], gp_[edi], 4);
            at(0x8dc94u);
            if (flags_.zf) {
                gp_[ecx] = load(0x8dca0u, gp_[edi] + 0x28u);
                store(0x8dca3u, gp_[eax], gp_[ecx]);
                return;
            }
            at(0x8dc96u);
            gp_[eax] = gp_[ecx] + 0x28u;
            const auto next = load(0x8dc99u, gp_[eax]);
            flags_.minus(next, 0, 4);
            at(0x8dc9cu);
            if (flags_.zf) {
                at(0x8dc9eu);
                return;
            }
        }
    }

    template<class Dispatch>
    void release_payload(Dispatch &dispatch) {
        gp_[eax] = load(0x8dcc9u, allocator_global);
        gp_[ecx] = load(0x8dcceu, gp_[eax]);
        gp_[edx] = load(0x8dcd0u, gp_[ecx]);
        push(0x8dcd2u, gp_[ebx]);
        at(0x8dcd3u);
        gp_[eax] = stack(8u);
        push(0x8dcd7u, gp_[eax]);
        push(0x8dcd8u, gp_[esi]);
        call_virtual(dispatch, 0x8dcd9u, 0x8dcdcu, gp_[edx] + 4u);

        gp_[eax] = load(0x8dcdcu, allocator_global);
        gp_[ecx] = load(0x8dce1u, gp_[eax]);
        gp_[edx] = load(0x8dce3u, gp_[ecx]);
        push(0x8dce5u, 0xffffffffu);
        push(0x8dce7u, gp_[esi]);
        at(0x8dce8u);
        gp_[ebx] = gp_[eax];
        call_virtual(dispatch, 0x8dceau, 0x8dcecu, gp_[edx]);
        at(0x8dcecu);
        flags_.logic(gp_[esi], 4);
        at(0x8dceeu);
        if (!flags_.zf)
            decrement_allocations(0x8dcf0u, gp_[ebx]);
        pop(0x8dcf3u, ebx);
    }

    template<class Dispatch>
    void release_record(Dispatch &dispatch) {
        gp_[eax] = load(0x8dcfbu, allocator_global);
        gp_[ecx] = load(0x8dd00u, gp_[eax]);
        gp_[edx] = load(0x8dd02u, gp_[ecx]);
        at(0x8dd04u);
        gp_[eax] = stack(0xcu);
        push(0x8dd08u, gp_[eax]);
        push(0x8dd09u, gp_[edi]);
        call_virtual(dispatch, 0x8dd0au, 0x8dd0du, gp_[edx] + 4u);

        gp_[esi] = load(0x8dd0du, allocator_global);
        gp_[ecx] = load(0x8dd13u, gp_[esi]);
        gp_[edx] = load(0x8dd15u, gp_[ecx]);
        push(0x8dd17u, 0xffffffffu);
        push(0x8dd19u, gp_[edi]);
        call_virtual(dispatch, 0x8dd1au, 0x8dd1cu, gp_[edx]);
        decrement_allocations(0x8dd1cu, gp_[esi]);
    }

public:
    explicit EventRecordCleanup(State &state) : state_(state) {}

    // 8DCC0 releases the attached payload and optionally the record.
    template<class Dispatch>
    void release_storage(Dispatch &&dispatch) {
        push(0x8dcc0u, gp_[ecx]);
        push(0x8dcc1u, gp_[esi]);
        gp_[esi] = load(0x8dcc2u, gp_[edi] + 0x18u);
        at(0x8dcc5u);
        flags_.logic(gp_[esi], 4);
        at(0x8dcc7u);
        if (!flags_.zf)
            release_payload(dispatch);
        const auto release = load(0x8dcf4u, stack(0xcu), 1);
        flags_.logic(release & 1u, 1);
        at(0x8dcf9u);
        if (!flags_.zf)
            release_record(dispatch);
        at(0x8dd1fu);
        gp_[eax] = gp_[edi];
        pop(0x8dd21u, esi);
        pop(0x8dd22u, ecx);
        leave(0x8dd23u, 4u);
    }

    // 8DC80 discards an unpublished packet record from the pending list.
    template<class Dispatch>
    void discard(Dispatch &&dispatch) {
        gp_[ecx] = load(0x8dc80u, gp_[edx] + 0x4cu);
        at(0x8dc83u);
        flags_.logic(gp_[ecx], 4);
        push(0x8dc85u, gp_[edi]);
        at(0x8dc86u);
        gp_[edi] = gp_[eax];
        at(0x8dc88u);
        gp_[eax] = gp_[edx] + 0x4cu;
        at(0x8dc8bu);
        if (!flags_.zf)
            unlink_pending_record();
        gp_[ecx] = load(0x8dca5u, gp_[edx] + 0x48u);
        at(0x8dca8u);
        gp_[ecx] = flags_.increment(gp_[ecx], 4, true);
        at(0x8dca9u);
        flags_.logic(gp_[edi], 4);
        store(0x8dcabu, gp_[edx] + 0x48u, gp_[ecx]);
        at(0x8dcaeu);
        if (!flags_.zf) {
            push(0x8dcb0u, 1u);
            push(0x8dcb2u, 0x8dcb7u);
            release_storage(dispatch);
        }
        pop(0x8dcb7u, edi);
        leave(0x8dcb8u);
    }
};

} // namespace halo2::native_game_event_record_cleanup_detail
