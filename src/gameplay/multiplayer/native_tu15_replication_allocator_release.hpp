#pragma once

#include "gameplay/multiplayer/native_tu15_replication_allocator_method_frame.hpp"
#include "gameplay/multiplayer/native_tu15_replication_size_class.hpp"

namespace halo2::native_replication_allocator_release_detail {

using namespace native_object_tick_detail::boundary;

template<class State>
class AllocatorRelease {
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

    bool signed_greater() const { return !flags_.zf && flags_.sf == flags_.of; }

    bool has_size_class(std::uint32_t test, std::uint32_t below, std::uint32_t compare,
                        std::uint32_t above) {
        at(test);
        flags_.logic(gp_[edi], 4);
        at(below);
        if (!signed_greater())
            return false;
        const auto limit = load(compare, gp_[esi] + 0x18u);
        flags_.minus(gp_[edi], limit, 4);
        at(above);
        return !signed_greater();
    }

    bool low_byte_set(std::uint32_t test, std::uint32_t branch) {
        at(test);
        flags_.logic(gp_[eax], 1);
        at(branch);
        return !flags_.zf;
    }

    void return_released() {
        pop(0x336b68u, edi);
        pop(0x336b69u, esi);
        pop(0x336b6au, ebp);
        at(0x336b6bu);
        state_.set(eax, 1, 1, 0);
        pop(0x336b6du, ebx);
        leave(0x336b6eu, 8u);
    }

    void return_unreleased() {
        pop(0x336b85u, edi);
        pop(0x336b86u, esi);
        pop(0x336b87u, ebp);
        at(0x336b88u);
        state_.set(eax, flags_.logic(0, 1), 1, 0);
        pop(0x336b8au, ebx);
        leave(0x336b8bu, 8u);
    }

    template<class Dispatch>
    void release_secondary_pool(Dispatch &dispatch) {
        gp_[ebx] = load(0x336b43u, gp_[esi] + 0x48u);
        at(0x336b46u);
        flags_.logic(gp_[ebx], 4);
        at(0x336b48u);
        if (flags_.zf) {
            return_unreleased();
            return;
        }
        if (has_size_class(0x336b4au, 0x336b4cu, 0x336b4eu, 0x336b51u)) {
            push(0x336b53u, gp_[edi]);
            at(0x336b54u);
            gp_[ecx] = gp_[esi];
            push(0x336b56u, 0x336b5bu);
            native_replication_size_class_detail::select(state_);
            push(0x336b5bu, gp_[eax]);
            push(0x336b5cu, gp_[ebp]);
            at(0x336b5du);
            gp_[ecx] = gp_[ebx];
            push(0x336b5fu, 0x336b64u);
            dispatch(state_, 0x337780u, 0x336b5fu);
            if (low_byte_set(0x336b64u, 0x336b66u)) {
                return_released();
                return;
            }
        }
        gp_[ecx] = load(0x336b71u, gp_[esi] + 0x50u);
        push(0x336b74u, gp_[ecx]);
        gp_[ecx] = load(0x336b75u, gp_[esi] + 0x48u);
        push(0x336b78u, gp_[ebp]);
        push(0x336b79u, 0x336b7eu);
        dispatch(state_, 0x337780u, 0x336b79u);
        pop(0x336b7eu, edi);
        pop(0x336b7fu, esi);
        pop(0x336b80u, ebp);
        pop(0x336b81u, ebx);
        leave(0x336b82u, 8u);
    }

public:
    explicit AllocatorRelease(State &state) : state_(state) {}

    // 336B00 first uses a supplied size where valid. Each pool also gets
    // its default search if the size-specific candidate fails.
    template<class Dispatch>
    void release_active_pools(Dispatch &dispatch) {
        push(0x336b00u, gp_[ebx]);
        push(0x336b01u, gp_[ebp]);
        push(0x336b02u, gp_[esi]);
        at(0x336b03u);
        gp_[esi] = gp_[ecx];
        state_.set(eax, load(0x336b05u, gp_[esi] + 1u, 1), 1, 0);
        at(0x336b08u);
        flags_.logic(gp_[eax], 1);
        push(0x336b0au, gp_[edi]);
        at(0x336b0bu);
        if (flags_.zf) {
            return_unreleased();
            return;
        }
        gp_[edi] = load(0x336b0du, stack(0x18u));
        at(0x336b11u);
        flags_.logic(gp_[edi], 4);
        gp_[ebp] = load(0x336b13u, stack(0x14u));
        at(0x336b17u);
        if (signed_greater()) {
            const auto limit = load(0x336b19u, gp_[esi] + 0x18u);
            flags_.minus(gp_[edi], limit, 4);
            at(0x336b1cu);
            if (!signed_greater()) {
                push(0x336b1eu, gp_[edi]);
                push(0x336b1fu, 0x336b24u);
                native_replication_size_class_detail::select(state_);
                gp_[ecx] = load(0x336b24u, gp_[esi] + 0x44u);
                push(0x336b27u, gp_[eax]);
                push(0x336b28u, gp_[ebp]);
                push(0x336b29u, 0x336b2eu);
                dispatch(state_, 0x337780u, 0x336b29u);
                if (low_byte_set(0x336b2eu, 0x336b30u)) {
                    return_released();
                    return;
                }
            }
        }
        gp_[eax] = load(0x336b32u, gp_[esi] + 0x50u);
        gp_[ecx] = load(0x336b35u, gp_[esi] + 0x44u);
        push(0x336b38u, gp_[eax]);
        push(0x336b39u, gp_[ebp]);
        push(0x336b3au, 0x336b3fu);
        dispatch(state_, 0x337780u, 0x336b3au);
        if (low_byte_set(0x336b3fu, 0x336b41u)) {
            return_released();
            return;
        }
        release_secondary_pool(dispatch);
    }

    // 333F40 owns the normal public release ABI including its exception
    // frame. The filter and exception-handler entries have their own owners.
    template<class Dispatch>
    void run(Dispatch &&dispatch) {
        native_replication_allocator_frame_detail::enter(state_, 0x333f40u, 0x420718u);
        const auto magic = load(0x333f70u, gp_[ecx] + 0x28u);
        flags_.minus(magic, 0xdeadbeefu, 4);
        at(0x333f77u);
        if (flags_.zf) {
            gp_[eax] = load(0x333f79u, gp_[ebp] + 0xcu);
            push(0x333f7cu, gp_[eax]);
            gp_[edx] = load(0x333f7du, gp_[ebp] + 8u);
            push(0x333f80u, gp_[edx]);
            gp_[ecx] = load(0x333f81u, gp_[ecx] + 0xcu);
            push(0x333f84u, 0x333f89u);
            release_active_pools(dispatch);
            at(0x333f89u);
            flags_.logic(gp_[eax], 1);
            at(0x333f8bu);
            state_.set(eax, !flags_.zf, 1, 0);
            store(0x333f8eu, gp_[ebp] - 4u, 0xffffffffu);
            native_replication_allocator_frame_detail::leave(state_, 0x333f95u, 8u);
        } else {
            store(0x333fc5u, gp_[ebp] - 4u, 0xffffffffu);
            at(0x333fccu);
            state_.set(eax, flags_.logic(0, 1), 1, 0);
            native_replication_allocator_frame_detail::leave(state_, 0x333fceu, 8u);
        }
    }
};

} // namespace halo2::native_replication_allocator_release_detail
