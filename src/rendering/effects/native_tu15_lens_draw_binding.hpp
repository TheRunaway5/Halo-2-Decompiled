#pragma once

#include "halo2/physics_contact_record.hpp"
#include <cstdlib>

namespace halo2::native_lens_frame_draw {
// Only the synchronous lens executor supplies this callback policy. The
// planning pass may throw a world-pass boundary. Nesting and that unwind
// must both restore the previous memory owner.
class Binding final {
    inline static thread_local const SourcePhysicsContactMemory* active_{};
    const SourcePhysicsContactMemory* previous_=active_;
public:
    explicit Binding(const SourcePhysicsContactMemory& memory) {
        static const bool reference=[]{
            const auto *v=std::getenv("HALO2_REFERENCE_LENS_FRAME_DRAW");
            return v && *v && *v!='0';
        }();
        active_=reference?nullptr:&memory;
    }
    ~Binding(){active_=previous_;}
    Binding(const Binding&)=delete;
    Binding& operator=(const Binding&)=delete;
    static bool owns(const SourcePhysicsContactMemory& memory){return &memory==active_;}
};
}
