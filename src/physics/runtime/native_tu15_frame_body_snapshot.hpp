#pragma once

#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_frame_body_snapshot {
using Word=std::uint32_t;
using State=physics_world_runtime_detail::WorldState;

// 1D71E8 passes the component in EDI and the body index in EBP. Admission
// precedes the first PUSH. A declined call has not consumed either word.
struct Input {Word component,index;};
// After the last motion-type test, before the first row load at 1D7224.
struct Acceleration {Word component,index,delta;};
struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    bool (*invoke)(const void *, State &, Word *, Input);
    bool (*accelerate)(const void *, State &, Word *, Acceleration){};
};
inline bool accelerate(State &state, Word *cursor, Acceleration input) {
    const auto *owner=Provider::current;
    return owner && cursor && owner->accelerate && owner->accelerate(owner->context,state,cursor,input);
}
inline bool publish(State &state, Word *cursor, Input input) {
    const auto *owner=Provider::current;
    return owner && cursor && owner->invoke(owner->context,state,cursor,input);
}
} // namespace halo2::native_frame_body_snapshot
