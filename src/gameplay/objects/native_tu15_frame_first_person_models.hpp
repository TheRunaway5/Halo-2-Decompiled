#pragma once
#include <array>
#include <cstdint>

namespace halo2::physics_contact_runtime_detail { struct Flags; }
namespace halo2::physics_world_runtime_detail { struct WorldState; }

namespace halo2::native_frame_first_person_models {
using Word = std::uint32_t;
using State = physics_world_runtime_detail::WorldState;
using Registers = std::array<Word, 8>;
using Flags = physics_contact_runtime_detail::Flags;

// 3D2B0 chooses a local view and publishes the unit before 168DED. The
// caller's four arguments are also visible to nested model callbacks.
struct Input {
    Word view, unit, capacity, records;
};
// A standalone view publishes four words before the World binds its services.
struct DisplayCall {
    const Input input;
    std::uint64_t serial{};
    std::array<Word, 5> words() const noexcept {
        return {0x60300000u, input.view, input.unit, input.capacity, input.records};
    }
};
struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    bool (*collect)(const void *, State &, Word *, const Registers &, const Flags &, Input);
};

// Bound in the authenticated TU1.5 model owner, using its own child routes.
using Entry = void (*)(State &, Word *, const Input &);
void enter(State &, Word *, const Input &);
} // namespace halo2::native_frame_first_person_models
