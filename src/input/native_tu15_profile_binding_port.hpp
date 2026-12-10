#pragma once

#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_profile_binding_detail {

template<class State, bool PublishInstructions>
struct Port : native_object_tick_detail::boundary::Port<State, PublishInstructions> {
    using Base = native_object_tick_detail::boundary::Port<State, PublishInstructions>;
    using Base::Base;

    // An authored read/modify/write, memory PUSH, or memory CALL has already
    // published its instruction when reading the operand.
    void store_after_read(std::uint32_t pc, std::uint32_t address, unsigned width, std::uint32_t value) {
        if constexpr (PublishInstructions)
            physics_step_detail::w(this->s.memory, this->s.observe, pc, address, width, value);
        else
            this->store(pc, address, width, value);
    }
    void push_after_read(std::uint32_t pc, std::uint32_t value) {
        if constexpr (PublishInstructions)
            this->s.push(pc, value);
        else
            this->push(pc, value);
    }
    void leave(std::uint32_t pc) {
        if constexpr (PublishInstructions)
            this->at(pc);
        this->gp[native_object_tick_detail::boundary::esp] =
            this->gp[native_object_tick_detail::boundary::ebp];
        if constexpr (PublishInstructions)
            this->gp[native_object_tick_detail::boundary::ebp] = this->s.pop();
        else
            this->gp[native_object_tick_detail::boundary::ebp] = this->pop(pc);
    }
};

} // namespace halo2::native_profile_binding_detail
