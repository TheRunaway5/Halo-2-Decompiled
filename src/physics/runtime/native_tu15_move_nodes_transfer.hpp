#pragma once

#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <type_traits>

namespace halo2::native_move_nodes {
using Word = std::uint32_t;
using State = physics_world_runtime_detail::WorldState;
using Registers = std::array<Word, 8>;
using Flags = physics_contact_runtime_detail::Flags;
enum class Operation { matrices, bounds };
struct Result {
    bool direct{}, changed{};
};
struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    Result (*call)(const void *, State &, Word *, const Registers &, const Flags &, Word, Operation);
};

// EDI is the live post-child handle. BE850 can run type and cluster
// callbacks between the two operations, so admit each CALL independently.
template<class Frame>
Result update(Frame &frame, Word object, Operation operation) {
    if constexpr (std::is_base_of_v<State, std::remove_cvref_t<decltype(frame.s)>>) {
        const auto *provider = Provider::current;
        if (provider && !frame.trace && frame.cursor) {
            const auto result = provider->call(provider->context, frame.s, frame.cursor, frame.gp,
                                                frame.flags, object, operation);
            if (result.direct) {
                frame.gp = frame.s.gp;
                frame.flags = frame.s.flags;
            }
            return result;
        }
    }
    return {};
}
} // namespace halo2::native_move_nodes
