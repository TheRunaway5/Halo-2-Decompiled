#pragma once

#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <array>
#include <cstdint>
#include <type_traits>

namespace halo2::native_node_rebuild_transfer {
using Word = std::uint32_t;
using State = physics_world_runtime_detail::WorldState;
using Registers = std::array<Word, 8>;
using Flags = physics_contact_runtime_detail::Flags;

// The same RET 4 owner serves these five callers. Each supplies its live
// handle immediately before the original PUSH, after any previous callback.
enum class Caller : Word {
    machine = 0x118096u, device = 0x10bdc7u, factory = 0xba295u, scale = 0xb9757u, attach = 0xbb808u
};

struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    bool (*call)(const void *, State &, Word *, Word);
    bool (*prepare)(const void *, State &, Word *, const Registers &, const Flags &, Caller, Word){};
};

template<class Frame>
bool submit(Frame &frame, Caller caller, Word object) {
    if constexpr (std::is_base_of_v<State, std::remove_cvref_t<decltype(frame.s)>>) {
        const auto *owner = Provider::current;
        if (owner && owner->prepare && !frame.trace && frame.cursor &&
            owner->prepare(owner->context, frame.s, frame.cursor, frame.gp, frame.flags, caller, object)) {
            frame.gp = frame.s.gp;
            frame.flags = frame.s.flags;
            return true;
        }
    }
    return false;
}

// Factory completion operates directly on the World register file.
template<class Parent>
bool complete(Parent &s, Word object) {
    if constexpr (std::is_base_of_v<State, Parent>) {
        const auto *owner = Provider::current;
        if (owner && owner->prepare)
            return owner->prepare(owner->context, s, s.services.instruction_cursor.position,
                                  s.gp, s.flags, Caller::factory, object);
    }
    return false;
}

// The B958F test and the B9597 load must happen after any physics notice.
// Port::call has already published both stores and the live register bank.
template<class Frame>
bool rebuild(Frame &frame, Word object) {
    if constexpr (std::is_base_of_v<State, std::remove_cvref_t<decltype(frame.s)>>) {
        const auto *owner = Provider::current;
        if (owner && !frame.trace && frame.cursor)
            return owner->call(owner->context, frame.s, frame.cursor, object);
    }
    return false;
}
} // namespace halo2::native_node_rebuild_transfer
