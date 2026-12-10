#pragma once

#include "physics/runtime/physics_step_internal.hpp"

namespace halo2::native_campaign_cache_signature_sdk_tu15 {

template<class State,class Dispatch>
class SignatureSdk {
public:
    SignatureSdk(State &state,Dispatch &dispatch):state_(state),dispatch_(dispatch) {}

    void begin() {
        mark(0x2e07e5u);
        gp()[0]=read(0x10118u);
        push_word(0x2e07eau,gp()[0]+8u);
        push_word(0x2e07edu,gp()[4]+8u);
        call(0x2e07f1u,0x2e07a4u,0x2e07f6u);
        ret(0x2e07f6u,4);
    }

    void update() {
        push(0x2e07f9u,gp()[5]);
        mark(0x2e07fau);
        gp()[5]=gp()[4];
        mark(0x2e07fcu);
        gp()[1]=read(gp()[5]+8u);
        mark(0x2e07ffu);
        gp()[0]=read(gp()[1]);
        compare_kind(0x2e0801u,0x2e0804u,1);
        if(flags().cf || flags().zf)update_sha(0x2e0832u,0x2e0835u,0x2e0838u,0x2e0839u,0x2e083eu);
        else if(compare_kind(0x2e0806u,0x2e0809u,2) || compare_kind(0x2e080bu,0x2e080eu,4))
            update_sha(0x2e0824u,0x2e0827u,0x2e082au,0x2e082bu,0x2e0830u);
        else if(compare_kind(0x2e0810u,0x2e0813u,8)) {
            update_arguments(0x2e0815u,0x2e0818u,0x2e081bu);
            indirect_call(0x2e081cu,0x48c930u,0x2e0822u);
            mark(0x2e0822u);
        } else {
            push(0x2e0840u,0x32u);
            pop(0x2e0842u,0);
        }
        pop(0x2e0843u,5);
        ret(0x2e0844u,12);
    }

    void close() {
        mark(0x2e0847u);
        gp()[1]=read(gp()[4]+4u);
        mark(0x2e084bu);
        gp()[0]=read(gp()[1]);
        compare_kind(0x2e084du,0x2e0850u,1);
        if(flags().cf || flags().zf)close_provider(0x2e087au,0x2e087eu,0x2e087fu,0x2e06a7u,0x2e0884u);
        else if(compare_kind(0x2e0852u,0x2e0855u,2) || compare_kind(0x2e0857u,0x2e085au,4))
            close_provider(0x2e086eu,0x2e0872u,0x2e0873u,0x2e0759u,0x2e0878u);
        else if(compare_kind(0x2e085cu,0x2e085fu,8)) {
            push_word(0x2e0861u,gp()[4]+8u);
            push(0x2e0865u,gp()[1]);
            indirect_call(0x2e0866u,0x48c934u,0x2e086cu);
            mark(0x2e086cu);
        } else {
            push(0x2e0886u,0x32u);
            pop(0x2e0888u,0);
        }
        ret(0x2e0889u,8);
    }

    void update_sha1() {
        push_word(0x2e073fu,gp()[4]+12u);
        mark(0x2e0743u);
        gp()[0]=read(gp()[4]+8u);
        push_word(0x2e0747u,gp()[4]+12u);
        mark(0x2e074bu);
        gp()[0]=flags().plus(gp()[0],8u,4);
        push(0x2e074eu,gp()[0]);
        call(0x2e074fu,0x2e100au,0x2e0754u);
        mark(0x2e0754u);
        gp()[0]=flags().logic(0,4);
        ret(0x2e0756u,12);
    }

    void close_sha1() {
        mark(0x2e0759u);
        flags().minus(read(gp()[4]+8u),0,4);
        push(0x2e075eu,gp()[6]);
        mark(0x2e075fu);
        gp()[6]=read(gp()[4]+8u);
        mark(0x2e0763u);
        if(!flags().zf) {
            push_word(0x2e0765u,gp()[4]+12u);
            mark(0x2e0769u);
            gp()[0]=gp()[6]+8u;
            push(0x2e076cu,gp()[0]);
            call(0x2e076du,0x2e1004u,0x2e0772u);
        }
        push(0x2e0772u,0x24830000u);
        push(0x2e0777u,gp()[6]);
        call(0x2e0778u,0x122c0u,0x2e077du);
        mark(0x2e077du);
        gp()[0]=flags().logic(0,4);
        pop(0x2e077fu,6);
        ret(0x2e0780u,8);
    }

private:
    State &state_;
    Dispatch &dispatch_;
    auto &gp() { return state_.gp; }
    auto &flags() { return state_.flags; }
    void mark(std::uint32_t pc) { state_.instruction_literal(pc); }
    std::uint32_t read(std::uint32_t address) { return physics_step_detail::r(state_.memory,address,4); }
    void push(std::uint32_t pc,std::uint32_t value) {
        mark(pc);
        state_.push(pc,value);
    }
    void push_word(std::uint32_t pc,std::uint32_t address) {
        mark(pc);
        state_.push(pc,read(address));
    }
    void pop(std::uint32_t pc,unsigned reg) {
        mark(pc);
        gp()[reg]=state_.pop();
    }
    void call(std::uint32_t pc,std::uint32_t owner,std::uint32_t resume) {
        push(pc,resume);
        dispatch_(state_,owner,pc);
    }
    void indirect_call(std::uint32_t pc,std::uint32_t cell,std::uint32_t resume) {
        mark(pc);
        const auto owner=read(cell);
        state_.push(pc,resume);
        dispatch_(state_,owner,pc);
    }
    void ret(std::uint32_t pc,unsigned argument_bytes) {
        mark(pc);
        state_.pop();
        gp()[4]+=argument_bytes;
    }
    bool compare_kind(std::uint32_t compare,std::uint32_t branch,std::uint32_t kind) {
        mark(compare);
        flags().minus(gp()[0],kind,4);
        mark(branch);
        return flags().zf;
    }
    void update_arguments(std::uint32_t size,std::uint32_t bytes,std::uint32_t type) {
        push_word(size,gp()[5]+16u);
        push_word(bytes,gp()[5]+12u);
        push(type,gp()[1]);
    }
    void update_sha(std::uint32_t size,std::uint32_t bytes,std::uint32_t type,std::uint32_t site,std::uint32_t resume) {
        update_arguments(size,bytes,type);
        call(site,0x2e073fu,resume);
        mark(resume);
    }
    void close_provider(std::uint32_t output,std::uint32_t type,std::uint32_t site,
                        std::uint32_t owner,std::uint32_t resume) {
        push_word(output,gp()[4]+8u);
        push(type,gp()[1]);
        call(site,owner,resume);
        mark(resume);
    }
};

} // namespace halo2::native_campaign_cache_signature_sdk_tu15
