#pragma once

#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "physics/runtime/native_tu15_census_admission.hpp"
#include <cstdlib>

namespace halo2::native_command_detail {
using Word=std::uint32_t;
using physics_step_detail::r;
using physics_step_detail::w;
using physics_world_runtime_detail::WorldState;

template<class State> bool enabled(const State& state) {
    static const bool reference=[] {
        const auto* value=std::getenv("HALO2_REFERENCE_WORLD_COMMAND");
        return value && *value && *value!='0';
    }();
    return !reference && state.image==SourcePhysicsContactImage::TitleUpdate15;
}

// A native call keeps the incoming ABI visible at stores, faults and child
// entries. All sites in one owner have the same observation displacement,
// verified against the canonical source by native_frame_world_command.py.
template<class State,Word Begin,Word End,Word Delta=0>
struct Frame {
    State& s;
    decltype(WorldState::gp)& gp=s.gp;
    decltype(WorldState::flags)& flags=s.flags;
    const bool report=!native_census_detail::uncursored(s,Begin-Delta,End) ||
                      native_census_detail::count_native_reports();

    Word pc(Word site) const {
        if constexpr(Delta!=0)if(!s.selected_observation_pcs)return site-Delta;
        return site;
    }
    // A view never crosses a store, child or possible arbitrary callback.
    bool ordinary() const {
        if(!report || !s.services.instruction)return true;
        const auto* cursor=s.live_instruction_cursor();
        return cursor && State::has_literal_service_sites(*cursor) &&
            !(cursor->first_trace && *cursor->first_trace) &&
            !(cursor->second_trace && *cursor->second_trace);
    }
    void at(Word site) const {if(report)s.instruction_literal(pc(site));}
    Word read(Word site,Word address,unsigned width=4) const {
        at(site);
        return r(s.memory,address,width);
    }
    void store(Word site,Word address,unsigned width,Word value) const {
        at(site);
        w(s.memory,s.observe,pc(site),address,width,value);
    }
    void push(Word site,Word value) const {
        at(site);
        s.push(pc(site),value);
    }
    void pop(Word site,unsigned reg) const {
        at(site);
        gp[reg]=s.pop();
    }
    void finish(Word site,Word arguments) const {
        at(site);
        s.pop();
        gp[4]+=arguments;
    }
    template<class Dispatch>
    void call(Word site,Word next,Word target,Dispatch dispatch) const {
        push(site,next);
        dispatch(s,target,site-Delta,false);
    }
};
}
