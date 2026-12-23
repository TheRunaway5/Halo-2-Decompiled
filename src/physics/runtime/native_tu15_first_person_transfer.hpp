#pragma once

#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <array>
#include <cstdint>
#include <type_traits>

namespace halo2::native_first_person_transfer {
using Word = std::uint32_t;
using State = physics_world_runtime_detail::WorldState;
using Registers = std::array<Word, 8>;
using Flags = physics_contact_runtime_detail::Flags;

// 168D55 receives an already loaded user index. LiveSupport and Death
// Inventory both own 16B7F5, with different cursor and resume contracts.
enum class Caller { update, activity, inventory };
struct Arguments {
    Caller caller;
    Word user, slot{}, stop{};
};
struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    bool (*enter)(const void *, State &, Word *, const Registers &, const Flags &, Caller, Word);
};

template<class Frame>
bool update(Frame &frame, Word index) {
    if constexpr (std::is_base_of_v<State, std::remove_cvref_t<decltype(frame.s)>>) {
        const auto *p = Provider::current;
        if (p && !frame.trace && frame.cursor && p->enter(p->context, frame.s, frame.cursor,
                frame.gp, frame.flags, Caller::update, index)) {
            frame.gp = frame.s.gp;
            frame.flags = frame.s.flags;
            frame.previous = 0x168d55u;
            return true;
        }
    }
    return false;
}

template<class Parent>
bool state(Parent &s, Word *cursor, Caller caller) {
    if constexpr (std::is_base_of_v<State, Parent>) {
        const auto *p = Provider::current;
        if (p && cursor) return p->enter(p->context, s, cursor, s.gp, s.flags, caller, 0);
    }
    return false;
}
} // namespace halo2::native_first_person_transfer
