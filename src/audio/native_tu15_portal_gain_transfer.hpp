#pragma once

#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <array>
#include <cstdint>
#include <type_traits>

namespace halo2::native_portal_gain_transfer {
using Word = std::uint32_t;
using State = physics_world_runtime_detail::WorldState;
using Registers = std::array<Word, 8>;
using Flags = physics_contact_runtime_detail::Flags;

// The same selection sort is used by several unrelated systems. Only
// 18EE50's live audio frame can supply the 18DC40 comparator here.
struct Inputs { Word gains, best, candidate; };
struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    bool (*enter)(const void *, State &, Word *, const Registers &, const Flags &, Inputs);
};

template<class Frame>
bool compare(Frame &frame, Inputs args) {
    if constexpr (std::is_base_of_v<State, std::remove_cvref_t<decltype(frame.s)>>) {
        const auto *p = Provider::current;
        if (p && !frame.trace && frame.cursor &&
            p->enter(p->context, frame.s, frame.cursor, frame.gp, frame.flags, args)) {
            frame.gp = frame.s.gp;
            frame.previous = 0x140bebu;
            return true;
        }
    }
    return false;
}
} // namespace halo2::native_portal_gain_transfer
