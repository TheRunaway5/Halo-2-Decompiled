#pragma once

#include "gameplay/weapons/native_tu15_weapon_reload.hpp"
#include "physics/runtime/native_tu15_first_person_transfer.hpp"

namespace halo2::native_tu15_first_person_activity {
using native_tu15_weapon_reload::Frame;
using native_world_leaves_detail::ebp;
using native_world_leaves_detail::esi;
using native_world_leaves_detail::edi;
using physics_step_detail::f;
using physics_step_detail::si;
using physics_step_detail::u;

constexpr std::uint32_t none = 0xffffffffu;

template<class State,class Animate>
void enter_state(Frame<State>& frame,Animate&& animate) {
    auto& state=frame.state;
    if (native_first_person_transfer::state(state,state.services.instruction_cursor.position,
                                            native_first_person_transfer::Caller::activity)) return;
    const auto& base=frame.gp[ebp];
    frame.push(0x16b7ecu,physics_step_detail::r(state.memory,base + 0xcu,4));
    frame.push(0x16b7efu,physics_step_detail::r(state.memory,base + 0x10u,4));
    frame.push(0x16b7f2u,physics_step_detail::r(state.memory,base + 8u,4));
    frame.child(0x16b7f5u,0x16b7fau,animate);
}

// Request the mapped animation for a rendered hand, or update the weapon's
// fallback animation when no local view is assigned.
template<class State,class Symbol,class Rebuild,class Animate,class Fallback>
void request(State& state,Symbol&& symbol,Rebuild&& rebuild,Animate&& animate,Fallback&& fallback) {
    Frame frame{state};
    auto& [value, hand, unused, activity, stack, base, animation, view_slot] = frame.gp;
    auto& flags = frame.flags;
    frame.push(0x16b736u,base);
    frame.at(0x16b737u); base = stack;
    frame.push(0x16b739u,hand);
    frame.at(0x16b73au); hand = activity;
    frame.child(0x16b73cu,0x16b741u,symbol);
    flags.minus(frame.read(0x16b741u,base + 8u),none,4);
    frame.store(0x16b745u,base - 4u,4,value);
    frame.at(0x16b748u);
    if (flags.zf) {
        flags.minus(frame.read(0x16b7fcu,base + 0xcu),none,4);
        frame.at(0x16b800u);
        if (!flags.zf) {
            frame.push(0x16b802u,value);
            frame.push(0x16b803u,physics_step_detail::r(state.memory,base + 0xcu,4));
            frame.child(0x16b806u,0x16b80bu,fallback);
        }
    } else {
        value = frame.read(0x16b74eu,base + 8u);
        hand = frame.read(0x16b751u,base + 0x10u);
        constexpr auto view_stride = 0x20ccu, hand_stride = 0x1010u;
        frame.at(0x16b754u); value = flags.product(value,view_stride);
        value = flags.plus(value,frame.read(0x16b75au,0x4f6498u),4);
        frame.at(0x16b760u); hand = flags.product(hand,hand_stride);
        frame.at(0x16b766u); flags.minus(activity,1,4);
        frame.push(0x16b769u,animation);
        frame.at(0x16b76au); animation = hand + value + 0xcu;
        frame.at(0x16b76eu);
        if (activity == 1u) {
            frame.at(0x16b799u); value = animation + 0xe8u;
            auto& recoil = state.xmm[0];
            recoil = _mm_set_ss(f(frame.read(0x16b79fu,value)));
            recoil = _mm_add_ss(recoil,_mm_set_ss(f(frame.read(0x16b7a3u,0x46a12cu))));
            frame.store(0x16b7abu,animation + 0xf2u,2,4);
            frame.store(0x16b7b4u,value,4,u(_mm_cvtss_f32(recoil)));
        } else {
            const auto needs_rebuild = [&] {
                frame.at(0x16b770u); flags.minus(activity,0x13u,4);
                frame.at(0x16b773u);
                if (si(activity) <= 0x13) return false;
                frame.at(0x16b775u); flags.minus(activity,0x15u,4);
                frame.at(0x16b778u);
                if (si(activity) <= 0x15) return true;
                frame.at(0x16b77au); flags.minus(activity,0x17u,4);
                frame.at(0x16b77du);
                if (si(activity) <= 0x17) return false;
                frame.at(0x16b77fu); flags.minus(activity,0x19u,4);
                frame.at(0x16b782u);
                return si(activity) <= 0x19;
            };
            if (needs_rebuild()) {
                frame.push(0x16b784u,view_slot);
                frame.at(0x16b785u); view_slot = flags.logic(0,4);
                do {
                    frame.push(0x16b787u,view_slot);
                    frame.push(0x16b788u,physics_step_detail::r(state.memory,base + 8u,4));
                    frame.child(0x16b78bu,0x16b790u,rebuild);
                    frame.at(0x16b790u); view_slot = flags.increment(view_slot,4,false);
                    frame.at(0x16b791u); flags.minus(view_slot,2,4);
                    frame.at(0x16b794u);
                } while (si(view_slot) < 2);
                frame.pop(0x16b796u,edi);
                frame.at(0x16b797u);
            }
        }

        flags.minus(frame.read(0x16b7b8u,animation + 0x1008u),none,4);
        frame.at(0x16b7bfu);
        if (!flags.zf) {
            value = std::uint32_t(std::int32_t(std::int16_t(frame.read(0x16b7c1u,animation + 0x100cu,2))));
            flags.minus(value,frame.read(0x16b7c8u,base - 4u),4);
            frame.store(0x16b7cbu,base + 0xcu,1,1);
            frame.at(0x16b7cfu);
        }
        if (flags.zf) frame.store(0x16b7d1u,base + 0xcu,1,0);
        frame.at(0x16b7d5u); flags.minus(activity,0xau,4);
        frame.pop(0x16b7d8u,esi);
        frame.at(0x16b7d9u);
        if (si(activity) >= 0xa) {
            frame.at(0x16b7dbu); flags.minus(activity,0xcu,4);
            frame.at(0x16b7deu);
            if (si(activity) <= 0xc) frame.store(0x16b7e0u,base + 0xcu,1,0);
        }
        value = frame.read(0x16b7e4u,base - 4u);
        frame.at(0x16b7e7u); flags.minus(value,none,4);
        frame.at(0x16b7eau);
        if (value != none) {
            enter_state(frame,animate);
            frame.at(0x16b7fau);
        }
    }
    frame.at(0x16b80bu); stack = base; base = state.pop();
    frame.finish(0x16b80cu,12);
}

}
