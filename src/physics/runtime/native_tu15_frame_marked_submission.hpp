#pragma once

#include <array>
#include <cstdint>
#include <type_traits>

namespace halo2::physics_world_runtime_detail { struct WorldState; }

namespace halo2::native_frame_marked_submission {
using State = physics_world_runtime_detail::WorldState;
using Word = std::uint32_t;

struct HandleReads {
    std::uint64_t reads{}, fallback{};
};

// 179ABC / 179ABD push the salted index and datum. Only the datum is
// consumed before the first child. The later 17CB84 load must still see
// a replaced handle, a changed ESP or an inaccessible stack cell.
struct Inputs {
    Word effect, handle, entry_sp;
    HandleReads *handles;
    void *permission;
    void (*release)(void *);
    void finish() const { release(permission); }
    Word current_handle(Word address, Word current) const {
        const bool rebound = address != entry_sp + 8u || current != handle;
        if (handles) {
            ++handles->reads;
            handles->fallback += rebound;
        }
        return rebound ? current : handle;
    }
};

using Submit = void (*)(State &, const Inputs &);
struct Binding {
    bool (*enabled)();
    Submit run;
};
extern const Binding submit; // The same prepared Lens owner as the required route.

struct Provider {
    using Invoke = void (*)(void *, Submit, const Inputs &);
    inline static thread_local const Provider *current{};
    const void *context;
    bool (*admit)(const void *, const State &, Word *, const std::array<Word, 8> &, void *, Invoke);
};

template<class Port, class Call>
bool visit(Port &port, Call &call) {
    if constexpr (std::is_convertible_v<decltype(&port.s), State *>) {
        if (const auto *p = Provider::current; p && !port.trace)
            return p->admit(p->context, port.s, port.cursor, port.gp, &call,
                [](void *context, Submit run, const Inputs &input) {
                    (*static_cast<Call *>(context))([&](auto &state) { run(state, input); });
                });
    }
    return false;
}
} // namespace halo2::native_frame_marked_submission
