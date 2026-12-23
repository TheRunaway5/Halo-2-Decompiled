#pragma once
#include "gameplay/objects/native_tu15_observed_wake_chain.hpp"
#include "gameplay/objects/native_tu15_wake_tree_systems.hpp"
#include "physics/runtime/native_tu15_observed_contact_frame.hpp"
#include <cstdlib>

namespace halo2::native_physics_wake {
using namespace physics_world_runtime_detail;
using Word = std::uint32_t;
namespace layout = native_wake_tree;

// Both complete wake ranges moved by exactly 0x1140.
template<class State> struct Wake : native_tu15_contact::Frame<State, 0x1140u> {
    using Base = native_tu15_contact::Frame<State, 0x1140u>;
    using Base::s, Base::gp, Base::flags, Base::at, Base::read, Base::push, Base::pop, Base::finish;
    explicit Wake(State &state) : Base{state} {}

    void ancestors() { native_tu15_observed_wake_chain::wake<State, Wake>(s); }

    void children() {
        auto &[object, child, rows, bx, sp, bp, owner, di] = gp;
        constexpr auto data = offsetof(layout::DataArray, data);
        constexpr auto body = offsetof(layout::ObjectHeader, object);
        constexpr auto type = offsetof(layout::ObjectHeader, type);
        constexpr auto words = sizeof(layout::ObjectHeader) / 4u;
        object = read(0xbe7e0u, sp + 4);
        rows = read(0xbe7e4u, layout::globals::object_headers);
        rows = read(0xbe7eau, rows + data);
        at(0xbe7edu); child = object;
        at(0xbe7efu); child = flags.logic(layout::handle_index(child), 4);
        at(0xbe7f5u); child *= words;
        at(0xbe7f8u); child = rows + child * 4;
        push(0xbe7fbu, owner);
        owner = read(0xbe7fcu, child + body);
        s.set(1, read(0xbe7ffu, child + type, 1), 1);
        at(0xbe802u); rows = 1;
        at(0xbe807u); rows = flags.shift(rows, s.reg(1, 1), 4);
        at(0xbe809u); flags.logic(rows & layout::woken_types, 4);
        at(0xbe80fu);
        if (!flags.zf) {
            push(0xbe811u, 0xbe816u);
            ancestors();
        }

        child = read(0xbe816u, owner + layout::first_child);
        at(0xbe819u); flags.minus(child, layout::none, 4);
        at(0xbe81cu);
        if (!flags.zf) {
            at(0xbe81eu);
            do {
                rows = read(0xbe820u, layout::globals::object_headers);
                rows = read(0xbe826u, rows + data);
                at(0xbe829u); object = child;
                at(0xbe82bu); object = flags.logic(layout::handle_index(object), 4);
                at(0xbe830u); object *= words;
                push(0xbe833u, child);
                at(0xbe834u); owner = rows + object * 4;
                push(0xbe837u, 0xbe83cu);
                children();
                // The child may have woken a parent and changed the table.
                // ESI survives the call. Reload both links from its row.
                object = read(0xbe83cu, owner + body);
                child = read(0xbe83fu, object + layout::next_sibling);
                at(0xbe842u); flags.minus(child, layout::none, 4);
                at(0xbe845u);
            } while (!flags.zf);
        }
        pop(0xbe847u, 6);
        finish(0xbe848u, 4);
    }
};

inline bool admitted(SourcePhysicsContactImage image) {
    static const bool reference = std::getenv("HALO2_REFERENCE_PHYSICS_WAKE") != nullptr;
    return image == SourcePhysicsContactImage::TitleUpdate15 && !reference;
}
} // namespace halo2::native_physics_wake
