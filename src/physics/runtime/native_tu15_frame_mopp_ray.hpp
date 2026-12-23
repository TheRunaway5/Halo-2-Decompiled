#pragma once
#include "physics/runtime/native_tu15_frame_collection.hpp"

namespace halo2::native_frame_mopp_ray {
using native_frame_collection::State;
using native_frame_collection::Word;

// 30B952 calls 30AA70 with three words. The opcode has already been
// checked against the same memory that will receive the prologue stores.
struct Program {
    Word variables, address, bounds, opcode;
};

// Only a bound, authenticated World supplies the cross-unit entries.
// The standalone Death and AI owners keep their own virtual dispatch.
struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    bool (*invoke)(const void *, State &, bool shape);
    bool (*launch)(const void *, State &){};
};
} // namespace halo2::native_frame_mopp_ray
