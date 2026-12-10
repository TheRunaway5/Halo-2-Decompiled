#pragma once
// Native TU1.5 startup no-op callback (31D400).
// Returns immediately with RET 0 without modifying any registers or memory.
#include <cstdint>

namespace halo2::native_render_object_noop_callback {

struct render_object_noop_callback {
    enum class Outcome : unsigned {
        returned,
    };

    template<class Port>
    static Outcome run(Port &port) {
        port.finish();
        return Outcome::returned;
    }
};

} // namespace halo2::native_render_object_noop_callback
