#pragma once

#include "physics/runtime/native_crt_stack_store.hpp"
#include "rendering/native_tu15_object_hierarchy_root_systems.hpp"
#include <optional>
#include <stdexcept>

namespace halo2::native_observed_object_hierarchy_root {
using native_object_hierarchy_root::Access;

// The shared hierarchy walk supplies the object rows and decisions. This
// adapter publishes BBD10's mapped operands and live ABI at each access.
template<bool Literal, class State>
class HierarchyFrame {
    using Word = std::uint32_t;
    enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };
    State &state;
    std::optional<Word> continuation;
    decltype(State::gp) &gp = state.gp;
    decltype(State::flags) &flags = state.flags;

    void at(Word pc) {
        if constexpr (Literal) state.instruction_literal(pc);
        else if (state.services.instruction) state.services.instruction(pc);
    }
    Word read(Word pc, Word address, unsigned width = 4) {
        at(pc);
        return physics_step_detail::r(state.memory, address, width);
    }

public:
    explicit HierarchyFrame(State &state, std::optional<Word> continuation)
        : state(state), continuation(continuation) {}
    Word entry_handle() const { return gp[ecx]; }
    void begin_walk(Word) {
        at(0xbbd19u);
        state.set(eax, 1u, 1u);
        at(0xbbd1bu);
    }
    void begin_object() {
        at(0xbbd20u);
        gp[ecx] = flags.logic(gp[ecx] & 0xffffu, 4u);
        at(0xbbd26u);
        gp[ecx] *= 3u;
    }
    void step_header(Word row, Word, Word) {
        at(0xbbd32u);
        gp[ecx] = row;
        at(0xbbd35u);
    }
    void inspect_object() { at(0xbbd3au); }
    void advance_parent() {
        at(0xbbd3fu);
        flags.minus(gp[ecx], native_object_hierarchy_root::none, 4u);
        at(0xbbd42u);
    }
    Word load32(Access access, Word address) {
        using enum Access;
        switch (access) {
        case table_pointer: return gp[eax] = read(0xbbd10u, address);
        case table_data:
            at(0xbbd15u);
            native_crt_stack::push(state, 0xbbd15u, gp[esi]);
            return gp[esi] = read(0xbbd16u, address);
        case header_object: return gp[edx] = read(0xbbd2eu, address);
        case parent_handle: return gp[ecx] = read(0xbbd3cu, address);
        default: throw std::logic_error("Invalid BBD10 word access");
        }
    }
    Word load8(Access access, Word address) {
        using namespace native_object_hierarchy_root;
        if (access == Access::header_flags) {
            const auto value = read(0xbbd29u, address, 1u);
            flags.logic(value & header_flags::parent_flagged_bit, 1u);
            return value;
        }
        const auto value = read(0xbbd37u, address, 1u);
        flags.logic(value & (gp[eax] & 0xffu), 1u);
        return value;
    }
    void restore(bool result) {
        if (!result) {
            at(0xbbd44u);
            state.set(eax, flags.logic(0u, 1u), 1u);
        }
        at(0xbbd46u);
        gp[esi] = state.pop();
    }
    void finish(bool result) {
        restore(result);
        const auto target = read(0xbbd47u, gp[esp]);
        if (continuation && target != *continuation)
            throw std::runtime_error("Native hierarchy check has a different actual return word");
        gp[esp] += 4u;
    }
};

template<bool Literal, class State>
void run(State &state, std::optional<std::uint32_t> continuation = std::nullopt) {
    HierarchyFrame<Literal, State> frame(state, continuation);
    native_object_hierarchy_root::object_hierarchy_root::check(frame, frame);
}
} // namespace halo2::native_observed_object_hierarchy_root
