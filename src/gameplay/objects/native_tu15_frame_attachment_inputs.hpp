#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <type_traits>

namespace halo2::physics_contact_runtime_detail { struct Flags; }
namespace halo2::physics_world_runtime_detail { struct WorldState; }

namespace halo2::native_frame_attachment_inputs {
using Word = std::uint32_t;
using Registers = std::array<Word, 8>;
using Flags = physics_contact_runtime_detail::Flags;
using State = physics_world_runtime_detail::WorldState;

// 16B567 tests the animation manager at slot + 14h. The 16B574
// duration test dominates 16B587 with no intervening callback.
struct Manager { Word address; };
struct Transition { Word address, duration; };
struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    std::optional<Word> (*present)(const void *, State &, Word *, Registers &, Flags &, Manager);
    std::optional<Word> (*weight)(const void *, State &, Word *, Registers &, Flags &, Transition);
};

template<class Caller, class Query>
std::optional<Word> evaluate(Caller &caller, Query query) {
    if constexpr (std::is_convertible_v<decltype(&caller.s), State *>) {
        const auto *p = Provider::current;
        if (!p || caller.trace || !caller.cursor) return {};
        if constexpr (std::is_same_v<Query, Manager>)
            return p->present(p->context, caller.s, caller.cursor, caller.gp, caller.flags, query);
        else
            return p->weight(p->context, caller.s, caller.cursor, caller.gp, caller.flags, query);
    }
    return {};
}
} // namespace halo2::native_frame_attachment_inputs
