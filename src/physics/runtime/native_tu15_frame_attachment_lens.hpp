#pragma once

#include <cstdint>

namespace halo2::physics_world_runtime_detail { struct WorldState; }

namespace halo2::native_frame_attachment {
using LensState = physics_world_runtime_detail::WorldState;
struct LensWindow;

// The eight words already present at CALL 3E9B0, plus its returned priority.
// All nine are consumed by CALL 2DB80. The position word is subsequently
// reused for the result byte, which always comes back through live memory.
struct LensInputs {
    std::uint32_t priority, category, owner, ordinal;
    std::uint32_t position, color, brightness, opacity, scale;
    const LensWindow &window;
};

struct LensChildren {
    void (*priority)(LensState &);
    void (*request)(LensState &, const LensInputs &);
};
extern const LensChildren submit_lens; // bound by the prepared lens unit

struct LensWindow {
    const LensChildren &children;
    std::uint64_t *reads;
    void *permission;
    void (*release)(void *);
    void finish() const { release(permission); }
};

// A synchronous call on the private World scope. No permission, memory
// borrow or argument block is published to other entries or later frames.
struct LensBinding {
    using Invoke = void (*)(void *, const LensWindow &);
    void *owner{};
    bool (*admit)(void *, const LensState &, std::uint32_t *, std::uint32_t, void *, Invoke){};
};
} // namespace halo2::native_frame_attachment
