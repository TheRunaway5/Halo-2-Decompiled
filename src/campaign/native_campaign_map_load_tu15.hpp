#pragma once

#include "physics/runtime/physics_step_internal.hpp"

namespace halo2::native_campaign_map_load_tu15 {

template<class State,class Dispatch>
class MapLoad {
public:
    MapLoad(State &state,Dispatch &dispatch):state_(state),dispatch_(dispatch) {}

    void run() {
        open_new_map();
        push(0x191dfcu,0);
        call(0x191dfeu,0xd7aa0u,0x191e03u);
        mark(0x191e03u);
        gp()[0]=read(game_cell);
        mark(0x191e08u);
        gp()[0]=read(gp()[0]+8u);
        call(0x191e0bu,0xc29f0u,0x191e10u);
        call(0x191e10u,0x13a920u,0x191e15u);
        activate_bsp();
        if(publish_readiness()) {
            call(0x191e53u,0x13b9f0u,0x191e58u);
            finish_started_map();
        }
    }

    void open_new_map() {
        push(0x191df0u,gp()[3]);
        push(0x191df1u,gp()[6]);
        mark(0x191df2u);
        gp()[6]=gp()[0];
        push(0x191df4u,gp()[6]);
        mark(0x191df5u);
        state_.set(3,state_.flags.logic(0u,1),1,0);
        call(0x191df7u,0x13a780u,0x191dfcu);
    }

    void activate_bsp() {
        mark(0x191e15u);
        const auto ordinal=static_cast<std::int16_t>(read(gp()[6]+0x120u,2));
        gp()[6]=static_cast<std::uint32_t>(ordinal);
        push(0x191e1cu,1);
        push(0x191e1eu,gp()[6]);
        call(0x191e1fu,0x11e8e0u,0x191e24u);
    }

    bool publish_readiness() {
        mark(0x191e24u);
        const bool active=state_.flags.logic(gp()[0]&0xffu,1)!=0;
        mark(0x191e26u);
        if(!active) {
            call(0x191e7bu,0x13a7e0u,0x191e80u);
            restore_frame(0x191e80u,0x191e81u,0x191e83u,0x191e84u,gp()[3]&0xffu);
            return false;
        }

        mark(0x191e28u);
        gp()[1]=read(game_cell);
        write_flag(0x191e2eu,gp()[1]+0x1120u);
        mark(0x191e35u);
        const auto session_active=read(0x4dc040u,1);
        state_.set(0,session_active,1,0);
        mark(0x191e3au);
        state_.flags.logic(session_active,1);
        mark(0x191e3cu);
        if(session_active) {
            mark(0x191e3eu);
            gp()[0]=read(0x4dc04cu);
            mark(0x191e43u);
            const auto session_ready=read(gp()[0]+0x2fu,1);
            state_.set(1,session_ready,1,0);
            mark(0x191e46u);
            state_.flags.logic(session_ready,1);
            mark(0x191e48u);
            if(!session_ready)write_flag(0x191e4au,gp()[0]+0x2fu);
        }
        call(0x191e4eu,0x15afb0u,0x191e53u);
        return true;
    }

    void finish_started_map() {
        mark(0x191e58u);
        gp()[1]=read(game_cell);
        mark(0x191e5eu);
        const bool suppress_checkpoint=state_.flags.minus(read(gp()[1]+0xcu,1),4u,1)==0;
        mark(0x191e62u);
        gp()[0]=read(gp()[1]+8u);
        mark(0x191e65u);
        if(!suppress_checkpoint) {
            mark(0x191e67u);
            bool checkpoint=state_.flags.minus(gp()[0],1u,4)==0;
            mark(0x191e6au);
            if(!checkpoint) {
                mark(0x191e6cu);
                checkpoint=state_.flags.minus(gp()[0],2u,4)==0;
                mark(0x191e6fu);
            }
            if(checkpoint)call(0x191e71u,0x209040u,0x191e76u);
        }
        restore_frame(0x191e76u,0x191e77u,0x191e79u,0x191e7au,1u);
    }

private:
    static constexpr auto game_cell=0x4f3218u;
    State &state_;
    Dispatch &dispatch_;

    auto &gp() { return state_.gp; }
    void mark(std::uint32_t site) { state_.instruction_literal(site); }
    std::uint32_t read(std::uint32_t address,unsigned width=4) {
        return physics_step_detail::r(state_.memory,address,width);
    }
    void write_flag(std::uint32_t site,std::uint32_t address) {
        mark(site);
        physics_step_detail::w(state_.memory,state_.observe,site,address,1,1u);
    }
    void push(std::uint32_t site,std::uint32_t value) {
        mark(site);
        state_.push(site,value);
    }
    void call(std::uint32_t site,std::uint32_t address,std::uint32_t return_address) {
        push(site,return_address);
        dispatch_(state_,address,site);
    }
    void restore_frame(std::uint32_t pop_esi,std::uint32_t result,
                       std::uint32_t pop_ebx,std::uint32_t ret,std::uint32_t value) {
        mark(pop_esi);
        gp()[6]=state_.pop();
        mark(result);
        state_.set(0,value,1,0);
        mark(pop_ebx);
        gp()[3]=state_.pop();
        mark(ret);
        state_.pop();
    }
};

} // namespace halo2::native_campaign_map_load_tu15
