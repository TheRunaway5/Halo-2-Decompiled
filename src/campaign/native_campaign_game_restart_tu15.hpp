#pragma once

#include "physics/runtime/physics_step_internal.hpp"

namespace halo2::native_campaign_game_restart_tu15 {

template<class State,class Dispatch>
class GameRestart {
public:
    GameRestart(State &state,Dispatch &dispatch):state_(state),dispatch_(dispatch) {}

    void run() {
        retire_previous_game();
        mark(0x1916d8u);
        const auto has_options=flags().minus(gp()[6],gp()[3],4)!=0;
        mark(0x1916dau);
        if(!has_options) {
            call(0x1916dcu,0x191c50u,0x1916e1u);
            finish(0x1916e1u,0x1916e2u,0x1916e4u,0x1916e5u,1u);
            return;
        }
        load_map_resources();
        mark(0x1916feu);
        const auto resources_ready=flags().logic(gp()[0]&0xffu,1)!=0;
        mark(0x191700u);
        gp()[7]=state_.pop();
        mark(0x191701u);
        if(!resources_ready) {
            recover();
            return;
        }
        mark(0x191703u);
        gp()[0]=gp()[6];
        call(0x191705u,0x191df0u,0x19170au);
        complete_map_start();
    }

    void retire_previous_game() {
        push(0x1916a0u,gp()[3]);
        push(0x1916a1u,gp()[6]);
        mark(0x1916a2u);
        gp()[3]=flags().logic(0,4);
        call(0x1916a4u,0x191970u,0x1916a9u);
        mark(0x1916a9u);
        gp()[6]=read(gp()[4]+0xcu);
        mark(0x1916adu);
        gp()[0]=gp()[6];
        write(0x1916afu,0x556e03u,gp()[3],1);
        write(0x1916b5u,0x556dfeu,gp()[3],1);
        write(0x1916bbu,0x556dffu,gp()[3],1);
        write(0x1916c1u,0x556e02u,gp()[3],1);
        write(0x1916c7u,0x556e00u,gp()[3],1);
        write(0x1916cdu,0x556e01u,gp()[3],1);
        call(0x1916d3u,0x191cf0u,0x1916d8u);
    }

    void load_map_resources() {
        push(0x1916e8u,gp()[7]);
        mark(0x1916e9u);
        gp()[0]=flags().logic(0,4);
        mark(0x1916ebu);
        gp()[1]=0x48u;
        mark(0x1916f0u);
        gp()[7]=0x4f2aacu;
        const auto stride=state_.other_flags&0x400u?0xfffffffcu:4u;
        while(gp()[1]) {
            write(0x1916f5u,gp()[7],gp()[0],4);
            gp()[7]+=stride;
            --gp()[1];
        }
        mark(0x1916f7u);
        gp()[0]=gp()[6];
        call(0x1916f9u,0x191890u,0x1916feu);
    }

    void complete_map_start() {
        mark(0x19170au);
        const auto map_ready=flags().logic(gp()[0]&0xffu,1)!=0;
        mark(0x19170cu);
        if(!map_ready) {
            recover();
            return;
        }

        mark(0x19170eu);
        gp()[0]=read(gp()[6]);
        mark(0x191710u);
        const auto campaign=flags().minus(gp()[0],1u,4)==0;
        mark(0x191713u);
        if(campaign) {
            push(0x191715u,gp()[6]);
            call(0x191716u,0x191e90u,0x19171bu);
            finish(0x19171bu,0x19171cu,0x19171eu,0x19171fu,1u);
            return;
        }

        mark(0x191722u);
        const auto menu=flags().minus(gp()[0],3u,4)==0;
        mark(0x191725u);
        if(menu) {
            call(0x191727u,0x12eaa0u,0x19172cu);
            mark(0x19172cu);
            const auto menu_loaded=flags().logic(gp()[0]&0xffu,1)!=0;
            mark(0x19172eu);
            if(!menu_loaded) {
                mark(0x191730u);
                gp()[0]=read(gp()[6]+0x264u);
                push(0x191736u,gp()[0]);
                call(0x191737u,0x14af00u,0x19173cu);
            }
        }
        finish(0x19173cu,0x19173du,0x19173fu,0x191740u,1u);
    }

private:
    State &state_;
    Dispatch &dispatch_;

    auto &gp() { return state_.gp; }
    auto &flags() { return state_.flags; }
    void mark(std::uint32_t site) { state_.instruction_literal(site); }
    std::uint32_t read(std::uint32_t address) { return physics_step_detail::r(state_.memory,address,4); }
    void write(std::uint32_t site,std::uint32_t address,std::uint32_t value,unsigned width) {
        mark(site);
        physics_step_detail::w(state_.memory,state_.observe,site,address,width,value);
    }
    void push(std::uint32_t site,std::uint32_t value) {
        mark(site);
        state_.push(site,value);
    }
    void call(std::uint32_t site,std::uint32_t owner,std::uint32_t resume) {
        push(site,resume);
        dispatch_(state_,owner,site);
    }
    void recover() {
        call(0x191743u,0x191d90u,0x191748u);
        finish(0x191748u,0x191749u,0x19174bu,0x19174cu,gp()[3]&0xffu);
    }
    void finish(std::uint32_t pop_esi,std::uint32_t result,std::uint32_t pop_ebx,std::uint32_t ret,std::uint32_t value) {
        mark(pop_esi);
        gp()[6]=state_.pop();
        mark(result);
        state_.set(0,value,1,0);
        mark(pop_ebx);
        gp()[3]=state_.pop();
        mark(ret);
        state_.pop();
        gp()[4]+=4u;
    }
};

} // namespace halo2::native_campaign_game_restart_tu15
