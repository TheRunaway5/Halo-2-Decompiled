#pragma once

#include "physics/runtime/physics_step_internal.hpp"

namespace halo2::native_campaign_resource_load_tu15 {

template<class State,class Dispatch>
class ResourceLoad {
public:
    ResourceLoad(State &state,Dispatch &dispatch):state_(state),dispatch_(dispatch) {}

    void run() {
        push(0x191890u,gp()[1]);
        push(0x191891u,gp()[3]);
        push(0x191892u,gp()[6]);
        mark(0x191893u);
        gp()[6]=gp()[0];
        mark(0x191895u);
        gp()[6]=flags().plus(gp()[6],0x1cu,4);
        mark(0x191898u);
        gp()[0]=gp()[6];
        put(0x19189au,gp()[4]+11u,0,1);
        call(0x19189fu,0x1a4320u,0x1918a4u);
        load_classified_map();
    }

    void load_classified_map() {
        mark(0x1918a4u);
        const auto kind=gp()[0];
        if(kind==4u) {
            publish_unavailable_map();
            return;
        }
        if(kind>4u)throw std::runtime_error("TU1.5 campaign map kind is outside the original loader table");
        if(kind!=3u) {
            push(0x1918abu,gp()[6]);
            call(0x1918acu,0x191ef0u,0x1918b1u);
            mark(0x1918b1u);
            const auto available=flags().logic(gp()[0]&0xffu,1)!=0;
            mark(0x1918b3u);
            if(!available) {
                publish_unavailable_map();
                return;
            }
        }
        begin_cache_load();
        finish_cache_load();
    }

    void begin_cache_load() {
        mark(0x1918b5u);
        state_.set(3,1,1,0);
        put(0x1918b7u,0x4f648cu,1,1);
        call(0x1918bdu,0x33b590u,0x1918c2u);
        put(0x1918c2u,0x4f6490u,gp()[0]);
        mark(0x1918c7u);
        state_.set(0,flags().logic(0,1),1,0);
        call(0x1918c9u,0x191a10u,0x1918ceu);
        mark(0x1918ceu);
        gp()[0]=gp()[6];
        call(0x1918d0u,0x1252e0u,0x1918d5u);
    }

    void finish_cache_load() {
        mark(0x1918d5u);
        const auto delivered=flags().logic(gp()[0]&0xffu,1)!=0;
        mark(0x1918d7u);
        if(!delivered) {
            mark(0x1918f7u);
            state_.set(0,flags().logic(0,1),1,0);
            call(0x1918f9u,0x191af0u,0x1918feu);
            mark(0x1918feu);
            state_.set(0,read(gp()[4]+11u,1),1,0);
            mark(0x191902u);
            gp()[6]=state_.pop();
            put(0x191903u,0x4f648cu,0,1);
            finish(0x19190au,0x19190bu,0x19190cu);
            return;
        }
        call(0x1918d9u,0x11ef70u,0x1918deu);
        push(0x1918deu,gp()[6]);
        mark(0x1918dfu);
        state_.set(0,flags().logic(0,1),1,0);
        call(0x1918e1u,0x191a50u,0x1918e6u);
        mark(0x1918e6u);
        gp()[6]=state_.pop();
        put(0x1918e7u,gp()[4]+7u,gp()[3],1);
        mark(0x1918ebu);
        state_.set(0,gp()[3]&0xffu,1,0);
        put(0x1918edu,0x4f648cu,0,1);
        finish(0x1918f4u,0x1918f5u,0x1918f6u);
    }

    void publish_unavailable_map() {
        mark(0x19190du);
        state_.set(3,1,1,0);
        put(0x19190fu,0x52bea4u,1,1);
        put(0x191915u,0x556db9u,1,1);
        put(0x19191bu,0x4f9c6eu,1,1);
        put(0x191921u,0x4f9c6du,1,1);
        call(0x191927u,0x33b590u,0x19192cu);
        put(0x19192cu,0x4f9c70u,gp()[0]);
        mark(0x191931u);
        const auto diagnostics=read(0x535f00u,1);
        state_.set(0,diagnostics,1,0);
        mark(0x191936u);
        flags().logic(diagnostics,1);
        mark(0x191938u);
        if(diagnostics) {
            mark(0x19193au);
            gp()[0]=read(0x535f04u);
            mark(0x19193fu);
            auto notify=flags().minus(gp()[0],3,4)==0;
            mark(0x191942u);
            if(!notify) {
                mark(0x191944u);
                notify=flags().minus(gp()[0],8,4)==0;
                mark(0x191947u);
            }
            if(notify)call(0x191949u,0x5a080u,0x19194eu);
        }
        mark(0x19194eu);
        state_.set(0,read(gp()[4]+11u,1),1,0);
        mark(0x191952u);
        gp()[6]=state_.pop();
        finish(0x191953u,0x191954u,0x191955u);
    }

    void probe_temporary_cache() {
        constexpr auto depth=0x4f2cf0u;
        mark(0x191ef0u);
        gp()[0]=read(depth);
        mark(0x191ef5u);
        gp()[2]=read(0x4f2cfcu+4u*gp()[0]);
        put(0x191efcu,0x4f2d00u+4u*gp()[0],gp()[2],4);
        mark(0x191f03u);
        gp()[1]=gp()[0]+1u;
        mark(0x191f06u);
        gp()[0]=read(depth);
        mark(0x191f0bu);
        gp()[2]=read(0x4f2d10u+4u*gp()[0]);
        put(0x191f12u,0x4f2d14u+4u*gp()[0],gp()[2],4);
        push(0x191f19u,gp()[3]);
        put(0x191f1au,depth,gp()[1],4);
        call(0x191f20u,0x12ecf0u,0x191f25u);
        query_temporary_cache();
        close_temporary_probe();
    }

    void query_temporary_cache() {
        mark(0x191f25u);
        gp()[0]=read(gp()[4]+8u);
        push(0x191f29u,2u);
        push(0x191f2bu,gp()[0]);
        put(0x191f2cu,0x4f9b64u,5u,4);
        call(0x191f36u,0x166770u,0x191f3bu);
        mark(0x191f3bu);
        state_.set(3,gp()[0]&0xffu,1,0);
        call(0x191f3du,0x12eda0u,0x191f42u);
    }

    void close_temporary_probe() {
        constexpr auto depth=0x4f2cf0u;
        mark(0x191f42u);
        const auto old_depth=read(depth);
        physics_step_detail::w(state_.memory,state_.observe,0x191f42u,depth,4,
                              flags().increment(old_depth,4,true));
        mark(0x191f48u);
        state_.set(0,gp()[3]&0xffu,1,0);
        put(0x191f4au,0x4f9b64u,0,4);
        mark(0x191f54u);
        gp()[3]=state_.pop();
        mark(0x191f55u);
        state_.pop();
        gp()[4]+=4u;
    }

private:
    State &state_;
    Dispatch &dispatch_;
    auto &gp() { return state_.gp; }
    auto &flags() { return state_.flags; }
    void mark(std::uint32_t pc) { state_.instruction_literal(pc); }
    std::uint32_t read(std::uint32_t address,unsigned width=4) {
        return physics_step_detail::r(state_.memory,address,width);
    }
    void put(std::uint32_t pc,std::uint32_t address,std::uint32_t value,unsigned width=4) {
        mark(pc);
        physics_step_detail::w(state_.memory,state_.observe,pc,address,width,value);
    }
    void push(std::uint32_t pc,std::uint32_t value) {
        mark(pc);
        state_.push(pc,value);
    }
    void call(std::uint32_t pc,std::uint32_t owner,std::uint32_t resume) {
        push(pc,resume);
        dispatch_(state_,owner,pc);
    }
    void finish(std::uint32_t pop_ebx,std::uint32_t pop_ecx,std::uint32_t ret) {
        mark(pop_ebx);
        gp()[3]=state_.pop();
        mark(pop_ecx);
        gp()[1]=state_.pop();
        mark(ret);
        state_.pop();
    }
};

} // namespace halo2::native_campaign_resource_load_tu15
