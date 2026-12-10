#pragma once

#include "campaign/native_campaign_feedback_retirement_tu15.hpp"
#include "campaign/native_campaign_loop_sound_retirement_tu15.hpp"
#include "campaign/native_campaign_map_callbacks_tu15.hpp"
#include "campaign/native_campaign_map_geometry_retirement_tu15.hpp"
#include "campaign/native_campaign_map_object_retirement_tu15.hpp"
#include "campaign/native_campaign_map_rule_retirement_tu15.hpp"
#include "campaign/native_campaign_map_session_retirement_tu15.hpp"
#include "campaign/native_campaign_map_user_retirement_tu15.hpp"
#include "campaign/native_campaign_presentation_retirement_tu15.hpp"
#include "campaign/native_campaign_script_retirement_tu15.hpp"
#include "campaign/native_campaign_source_audio_retirement_tu15.hpp"
#include "campaign/native_campaign_spatial_retirement_tu15.hpp"
#include "campaign/native_campaign_view_retirement_tu15.hpp"
#include "physics/runtime/physics_step_internal.hpp"

namespace halo2::native_campaign_map_retirement_tu15 {

// The call-free new-map shutdown callbacks return with the caller's
// nonvolatile values intact. Keep the retained stores and volatile frame
// visible to the following original callback on the same dispatcher.
template<class State>
bool retire_leaf(State &s,std::uint32_t target) {
    using physics_step_detail::r;
    using physics_step_detail::w;
    auto &g=s.gp;
    const auto store=[&](auto pc,auto address) {
        s.instruction_literal(pc);
        w(s.memory,s.observe,pc,address,1,0);
    };
    const auto clear_al=[&] {
        g[0]&=0xffffff00u;
        s.flags.logic(0,1);
    };
    switch(target) {
    case 0x31d400u: // Empty table callback, a single RET.
        break;
    case 0x11e570u:
        store(0x11e570u,0x505e90u);
        break;
    case 0x2282f0u:
        store(0x2282f0u,0x50ebf4u);
        break;
    case 0x149110u:
        s.instruction_literal(0x149110u);
        g[0]=r(s.memory,0x51df54u,4);
        s.flags.logic(g[0],4);
        if(g[0]) {
            const auto enabled=r(s.memory,g[0],1);
            s.flags.minus(enabled,0,1);
            if(enabled)store(0x14911eu,g[0]);
        }
        break;
    case 0x13eaa0u: {
        g[0]=r(s.memory,0x4f3218u,4);
        const auto mode=r(s.memory,g[0]+8u,4);
        s.flags.minus(mode,1u,4);
        g[0]=r(s.memory,0x51df50u,4);
        g[1]&=0xffffff00u;
        s.flags.logic(0,1);
        if(mode==1u) {
            store(0x13eabeu,g[0]+5u);
            store(0x13eac1u,g[0]+0x22u);
        } else {
            store(0x13eab2u,g[0]+4u);
            store(0x13eab5u,g[0]+5u);
            store(0x13eab8u,g[0]+0x22u);
        }
        break;
    }
    case 0x10e430u:
        g[0]=r(s.memory,0x51daf0u,4);
        store(0x10e435u,g[0]+0x1d84u);
        break;
    case 0x203610u:
        g[0]=r(s.memory,0x5021fcu,4);
        store(0x203615u,g[0]+0x29u);
        break;
    case 0x1a5a10u:
        g[1]=r(s.memory,0x4fafbcu,4);
        g[2]=r(s.memory,0x4fafb8u,4);
        clear_al();
        store(0x1a5a1eu,g[1]+0x29u);
        store(0x1a5a21u,g[2]+0x29u);
        break;
    case 0x178b10u:
        g[1]=r(s.memory,0x52d71cu,4);
        g[2]=r(s.memory,0x52d718u,4);
        clear_al();
        store(0x178b1eu,g[1]+0x29u);
        g[1]=r(s.memory,0x52d714u,4);
        store(0x178b27u,g[2]+0x29u);
        g[2]=r(s.memory,0x51df74u,4);
        store(0x178b30u,g[1]+0x29u);
        g[1]=r(s.memory,0x4f720cu,4);
        store(0x178b39u,g[2]+0x29u);
        g[2]=r(s.memory,0x4f7208u,4);
        store(0x178b42u,g[1]+0x29u);
        store(0x178b45u,g[2]+0x29u);
        break;
    default:
        return false;
    }
    s.pop();
    return true;
}

// 13A7E0 closes map activity before calling the registered owners in
// descending table order. It reacquires the game descriptor at completion
// because the teardown callbacks can replace its publication.
template<class State,class Retire>
void retire_map(State &s,Retire retire) {
    using physics_step_detail::r;
    using physics_step_detail::w;
    auto &g=s.gp;
    constexpr auto game=0x4f3218u;
    s.instruction_literal(0x13a7e0u);
    g[0]=r(s.memory,game,4);
    s.instruction_literal(0x13a7e5u);
    s.push(0x13a7e5u,g[6]);
    s.instruction_literal(0x13a7e6u);
    w(s.memory,s.observe,0x13a7e6u,g[0]+0x1120u,1,0);
    g[6]=0x44b848u;
    do {
        s.instruction_literal(0x13a7f2u);
        const auto owner=g[0]=r(s.memory,g[6],4);
        s.flags.logic(owner,4);
        if(owner) {
            s.instruction_literal(0x13a7f8u);
            s.push(0x13a7f8u,0x13a7fau);
            if(owner==0x1cfdd0u)retire_spatial_pools(s,retire);
            else if(owner==0x212aa0u)ScriptRetirement(s).run();
            else if(owner==0x1410f0u)ViewRetirement(s,retire).run();
            else if(owner==0x14a45du)PresentationRetirement(s,retire).run();
            else if(owner==0x229470u)retire_controller_feedback(s);
            else if(owner==0x18b730u)LoopSoundRetirement(s).run();
            else if(owner==0x1801c0u) {
                if(!MapGeometryRetirement(s).run())retire(s,owner,0x13a7f8u);
            }
            else if(owner==0xb8ae0u) {
                if(!MapObjectRetirement(s).run())retire(s,owner,0x13a7f8u);
            }
            else if(owner==0x15a630u) {
                if(!retire_rules(s))retire(s,owner,0x13a7f8u);
            }
            else if(owner==0x1eed90u) {
                if(!MapUserRetirement(s).run())retire(s,owner,0x13a7f8u);
            }
            else if(owner==0x69350u) {
                if(!MapSessionRetirement(s).run())retire(s,owner,0x13a7f8u);
            }
            else if(owner==0x1282c0u) {
                if(!retire_source_audio(s,retire))retire(s,owner,0x13a7f8u);
            }
            else if(!MapCallbacks(s).retire(owner) && !retire_leaf(s,owner))retire(s,owner,0x13a7f8u);
        }
        g[6]-=0x24u;
        s.flags.minus(g[6],0x44aedcu,4);
    } while(s.flags.sf==s.flags.of);
    s.instruction_literal(0x13a805u);
    g[1]=r(s.memory,game,4);
    s.instruction_literal(0x13a80bu);
    w(s.memory,s.observe,0x13a80bu,g[1]+1u,1,0);
    s.instruction_literal(0x13a80fu);
    g[6]=s.pop();
    s.instruction_literal(0x13a810u);
    s.pop();
}

} // namespace halo2::native_campaign_map_retirement_tu15
