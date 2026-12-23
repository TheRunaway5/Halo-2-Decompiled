#pragma once
#include <array>
#include <cstdint>

namespace halo2::physics_contact_runtime_detail { struct Flags; }
namespace halo2::physics_world_runtime_detail { struct WorldState; }

namespace halo2::native_frame_channel_seek {
using Word = std::uint32_t;
using State = physics_world_runtime_detail::WorldState;
using Flags = physics_contact_runtime_detail::Flags;
using Registers = std::array<Word, 8>;

// 1CEBD0 has clamped the frame and loaded the other three parameters.
// The variant is consumed only after the first event and must be reloaded.
struct Input {
    Word channel, frame, variant, owner, context;
    bool resources{};
};
struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    bool (*seek)(const void *, State &, Word *, const Registers &, const Flags &);
};

using Entry = void (*)(State &, Word *, const Input &);
void enter(State &, Word *, const Input &);
} // namespace halo2::native_frame_channel_seek
