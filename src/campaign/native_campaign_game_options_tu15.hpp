#pragma once

#include "physics/runtime/physics_step_internal.hpp"

namespace halo2::native_campaign_game_options_tu15 {

template<class State,class Dispatch>
class GameOptions {
public:
    GameOptions(State &state,Dispatch &dispatch):state_(state),dispatch_(dispatch) {}

    void initialize() {
        mark(0x13abf0u);
        gp()[0]=flags().logic(0,4);
        push(0x13abf2u,gp()[7]);
        mark(0x13abf3u);
        gp()[1]=0x446u;
        mark(0x13abf8u);
        gp()[7]=gp()[6];
        const auto stride=state_.other_flags&0x400u?0xfffffffcu:4u;
        while(gp()[1]) {
            put(0x13abfau,gp()[7],4,gp()[0]);
            gp()[7]+=stride;
            --gp()[1];
        }
        mark(0x13abfcu);
        const auto flag=read(0x51df49u,1);
        state_.set(0,flag,1,0);
        mark(0x13ac01u);
        gp()[1]=1;
        put(0x13ac06u,gp()[6],4,gp()[1]);
        put(0x13ac08u,gp()[6]+0x128u,1,flag);
        put(0x13ac0eu,gp()[6]+4u,1,gp()[1]);
        put(0x13ac11u,gp()[6]+5u,1,0);

        mark(0x13ac15u);
        gp()[0]=std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(read(0x4922e0u,2))));
        mark(0x13ac1cu);
        flags().logic(gp()[0],4);
        mark(0x13ac1eu);
        if(flags().zf || flags().sf) {
            mark(0x13ac20u);
            gp()[0]=60u;
        }
        mark(0x13ac25u);
        gp()[2]=(gp()[0]&0x80000000u)?0xffffffffu:0u;
        mark(0x13ac26u);
        gp()[0]=flags().minus(gp()[0],gp()[2],4);
        mark(0x13ac28u);
        gp()[0]=flags().right(gp()[0],1,4,true);
        put(0x13ac2au,gp()[6]+0x12au,2,gp()[1]);
        put(0x13ac31u,gp()[6]+6u,2,gp()[0]);
        mark(0x13ac35u);
        gp()[0]=flags().logic(0xffffffffu,4);
        mark(0x13ac38u);
        gp()[1]=gp()[6]+8u;
        push(0x13ac3bu,gp()[1]);
        mark(0x13ac3cu);
        gp()[7]=8u;
        put(0x13ac41u,gp()[6]+0x14u,4,gp()[0]);
        put(0x13ac44u,gp()[6]+0x18u,4,gp()[0]);
        call(0x13ac47u,0x70ba0u,0x13ac4cu);
        complete();
    }

    void complete() {
        put(0x13ac4cu,gp()[6]+0x10u,4,0x78a8u);
        mark(0x13ac53u);
        gp()[7]=state_.pop();
        mark(0x13ac54u);
        state_.pop();
    }

    void create_session_bytes() {
        mark(0x70ba0u);
        const auto network=read(0x4dc3f0u,1);
        state_.set(0,network,1,0);
        mark(0x70ba5u);
        flags().logic(network,1);
        push(0x70ba7u,gp()[5]);
        mark(0x70ba8u);
        gp()[5]=read(gp()[4]+8u);
        mark(0x70bacu);
        if(network) {
            push(0x70baeu,gp()[7]);
            push(0x70bafu,gp()[5]);
            call(0x70bb0u,0x3d71a0u,0x70bb5u);
            finish_session_bytes(0x70bb5u,0x70bb6u);
            return;
        }
        push(0x70bb9u,gp()[3]);
        push(0x70bbau,gp()[6]);
        push(0x70bbbu,0);
        call(0x70bbdu,0x32bbaeu,0x70bc2u);
        mark(0x70bc2u);
        gp()[4]=flags().plus(gp()[4],4,4);
        mark(0x70bc5u);
        gp()[3]=gp()[0];
        call(0x70bc7u,0x32c075u,0x70bccu);
        mark(0x70bccu);
        gp()[6]=gp()[0];
        call(0x70bceu,0x33b590u,0x70bd3u);
        fill_from_local_entropy();
    }

    void fill_from_local_entropy() {
        mark(0x70bd3u);
        gp()[6]=flags().logic(gp()[6]^gp()[0],4);
        mark(0x70bd5u);
        gp()[6]=flags().logic(gp()[6]^gp()[3],4);
        mark(0x70bd7u);
        gp()[0]=flags().logic(0,4);
        mark(0x70bd9u);
        flags().logic(gp()[7],4);
        mark(0x70bdbu);
        if(!flags().zf && !flags().sf) {
            mark(0x70bddu);
            do {
                mark(0x70be0u);
                constexpr auto multiplier=0x19660d;
                const auto product=std::int64_t(std::bit_cast<std::int32_t>(gp()[6]))*multiplier;
                gp()[6]=std::uint32_t(product);
                flags().of=flags().cf=product!=std::bit_cast<std::int32_t>(gp()[6]);
                mark(0x70be6u);
                gp()[6]=flags().plus(gp()[6],0x3c6ef35fu,4);
                mark(0x70becu);
                gp()[1]=gp()[6];
                mark(0x70beeu);
                gp()[1]=flags().right(gp()[1],16,4,false);
                mark(0x70bf1u);
                gp()[1]=flags().shift(gp()[1],8,4);
                mark(0x70bf4u);
                gp()[1]=flags().right(gp()[1],16,4,false);
                put(0x70bf7u,gp()[5]+gp()[0],1,gp()[1]);
                mark(0x70bfau);
                gp()[0]=flags().increment(gp()[0],4,false);
                mark(0x70bfbu);
                flags().minus(gp()[0],gp()[7],4);
                mark(0x70bfdu);
            } while(flags().sf!=flags().of);
        }
        mark(0x70bffu);
        gp()[6]=state_.pop();
        mark(0x70c00u);
        gp()[3]=state_.pop();
        finish_session_bytes(0x70c01u,0x70c02u);
    }

private:
    State &state_;
    Dispatch &dispatch_;

    auto &gp() { return state_.gp; }
    auto &flags() { return state_.flags; }
    void mark(std::uint32_t site) { state_.instruction_literal(site); }
    std::uint32_t read(std::uint32_t address,unsigned width=4) {
        return physics_step_detail::r(state_.memory,address,width);
    }
    void put(std::uint32_t site,std::uint32_t address,unsigned width,std::uint32_t value) {
        mark(site);
        physics_step_detail::w(state_.memory,state_.observe,site,address,width,value);
    }
    void push(std::uint32_t site,std::uint32_t value) {
        mark(site);
        state_.push(site,value);
    }
    void call(std::uint32_t site,std::uint32_t entry,std::uint32_t resume) {
        push(site,resume);
        dispatch_(state_,entry,site);
    }
    void finish_session_bytes(std::uint32_t restore_ebp,std::uint32_t return_pc) {
        mark(restore_ebp);
        gp()[5]=state_.pop();
        mark(return_pc);
        state_.pop();
        gp()[4]+=4u;
    }
};

} // namespace halo2::native_campaign_game_options_tu15
