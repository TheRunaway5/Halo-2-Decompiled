#pragma once
#include "physics/runtime/native_tu15_frame_live_state.hpp"
#include "physics/runtime/native_tu15_contact_properties_frame.hpp"

namespace halo2::native_frame_vehicle_contact {
// Values sampled before the first 22DEF0 call. No borrowed memory
// crosses the predicate, which can replace both tables and the stack.
struct FirstMember {
    std::uint32_t descriptor, group, group_rows, effect_table, effect, effect_rows;
};

// The wheel owns the stores through CALL 22DEF0. Materialize just the
// predicate's live inputs. The outgoing arithmetic flags are those of
// ADD EBX,EDX, including wraparound for the 32-bit effect row address.
template<class Selected, class Predicate>
void resume_member(physics_world_runtime_detail::WorldState &parent, const FirstMember &input,
                   Predicate test) {
    Selected child{parent.memory,parent.observe,parent.services,parent.image};
    native_frame_tick::copy_live_state(child,parent);
    child.selected_observation_pcs = true;
    auto &[a,c,d,b,sp,bp,si,di] = child.gp;
    a = input.effect_table;
    c = input.group_rows;
    d = input.effect_rows;
    b = child.flags.plus((input.effect & 0xffffu)*160u,d,4);
    sp -= 36u;
    bp = input.group;
    si = input.descriptor;
    di = input.effect;
    native_contact_properties::Group<Selected> group{{child}};
    try {
        if (!group.match_member(test)) group.find_rows(test);
    } catch (...) {
        native_frame_tick::copy_live_state(parent,child);
        throw;
    }
    native_frame_tick::copy_live_state(parent,child);
}
} // namespace halo2::native_frame_vehicle_contact
