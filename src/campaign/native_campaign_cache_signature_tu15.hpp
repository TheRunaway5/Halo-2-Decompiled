#pragma once

#include "physics/runtime/physics_step_internal.hpp"

namespace halo2::native_campaign_cache_signature_tu15 {

template<class State,class Dispatch>
class CacheSignature {
public:
    CacheSignature(State &state,Dispatch &dispatch):state_(state),dispatch_(dispatch) {}

    void prepare_read() {
        push(0x21b540u,gp()[5]);
        mark(0x21b541u);
        gp()[5]=read(gp()[4]+8u);
        push(0x21b545u,gp()[6]);
        push(0x21b546u,gp()[7]);
        mark(0x21b547u);
        gp()[6]=gp()[0];
        mark(0x21b549u);
        gp()[0]=flags().logic(0,4);
        mark(0x21b54bu);
        gp()[1]=0x48u;
        mark(0x21b550u);
        gp()[7]=gp()[6];
        push(0x21b552u,gp()[5]);
        clear_words(0x21b553u);
        call(0x21b555u,0x21b7b0u,0x21b55au);
        prepare_after_lookup();
    }

    void prepare_after_lookup() {
        load_byte(0x21b55au,1,0x52d494u);
        if(!test_byte(0x21b560u,0x21b562u,1)) {
            pop(0x21b5a6u,7);
            pop(0x21b5a7u,6);
            mark(0x21b5a8u);
            state_.set(0,1,1,0);
            pop(0x21b5aau,5);
            finish(0x21b5abu,4);
            return;
        }

        mark(0x21b564u);
        flags().logic(gp()[0]&0xffu,1);
        push(0x21b566u,gp()[3]);
        mark(0x21b567u);
        state_.set(3,gp()[0]&0xffu,1,0);
        mark(0x21b569u);
        if(flags().zf) {
            mark(0x21b56bu);
            gp()[7]=gp()[5];
            call(0x21b56du,0x21b8e0u,0x21b572u);
            mark(0x21b572u);
            state_.set(3,gp()[0]&0xffu,1,0);
        }
        finish_prepare();
    }

    void finish_prepare() {
        if(!test_byte(0x21b574u,0x21b576u,3)) {
            push(0x21b578u,0x104u);
            put(0x21b57du,gp()[6],0);
            put(0x21b583u,gp()[6]+4u,0);
            mark(0x21b58au);
            gp()[6]=flags().plus(gp()[6],8u,4);
            push(0x21b58du,gp()[5]);
            push(0x21b58eu,gp()[6]);
            call(0x21b58fu,0x32a4e0u,0x21b594u);
            mark(0x21b594u);
            gp()[4]=flags().plus(gp()[4],12u,4);
            put(0x21b597u,gp()[6]+0x103u,gp()[3],1);
        }
        mark(0x21b59du);
        state_.set(0,gp()[3]&0xffu,1,0);
        pop(0x21b59fu,3);
        pop(0x21b5a0u,7);
        pop(0x21b5a1u,6);
        pop(0x21b5a2u,5);
        finish(0x21b5a3u,4);
    }

    void read_path_exception() {
        push(0x21b8e0u,gp()[3]);
        push(0x21b8e1u,gp()[6]);
        mark(0x21b8e2u);
        state_.set(3,flags().logic(0,1),1,0);
        mark(0x21b8e4u);
        gp()[6]=flags().logic(0,4);
        mark(0x21b8e6u);
        do {
            mark(0x21b8f0u);
            gp()[0]=read(0x47c730u+gp()[6]);
            mark(0x21b8f6u);
            gp()[1]=gp()[7];
            call(0x21b8f8u,0x11f2f0u,0x21b8fdu);
            mark(0x21b8fdu);
            flags().logic(gp()[0],4);
            mark(0x21b8ffu);
            if(flags().zf) {
                pop(0x21b90eu,6);
                mark(0x21b90fu);
                state_.set(0,1,1,0);
                pop(0x21b911u,3);
                finish(0x21b912u,0);
                return;
            }
            mark(0x21b901u);
            gp()[6]=flags().plus(gp()[6],4u,4);
            mark(0x21b904u);
            flags().minus(gp()[6],0x3cu,4);
            mark(0x21b907u);
        } while(flags().cf);
        pop(0x21b909u,6);
        mark(0x21b90au);
        state_.set(0,gp()[3]&0xffu,1,0);
        pop(0x21b90cu,3);
        finish(0x21b90du,0);
    }

    void update() {
        load_byte(0x21b5b0u,0,uses_signature);
        if(test_byte(0x21b5b5u,0x21b5b7u,0)) {
            load_byte(0x21b5b9u,0,signature_failed);
            if(!test_byte(0x21b5beu,0x21b5c0u,0)) {
                mark(0x21b5c2u);
                gp()[0]=read(gp()[4]+4u);
                mark(0x21b5c6u);
                gp()[2]=read(signature_handle);
                push(0x21b5ccu,gp()[0]);
                push(0x21b5cdu,gp()[1]);
                push(0x21b5ceu,gp()[2]);
                call(0x21b5cfu,0x2e07f9u,0x21b5d4u);
                finish_update();
                return;
            }
        }
        finish(0x21b5e4u,4);
    }

    void finish_update() {
        mark(0x21b5d4u);
        flags().logic(gp()[0],4);
        mark(0x21b5d6u);
        if(!flags().zf) {
            call(0x21b5d8u,0x21b5f0u,0x21b5ddu);
            put(0x21b5ddu,signature_failed,1,1);
        }
        finish(0x21b5e4u,4);
    }

    void commit() {
        load_byte(0x21b5f0u,0,uses_signature);
        if(test_byte(0x21b5f5u,0x21b5f7u,0)) {
            mark(0x21b5f9u);
            gp()[0]=read(signature_handle);
            mark(0x21b5feu);
            flags().minus(gp()[0],no_signature,4);
            mark(0x21b601u);
            if(!flags().zf) {
                push(0x21b603u,signature_digest);
                push(0x21b608u,gp()[0]);
                call(0x21b609u,0x2e0847u,0x21b60eu);
                finish_commit();
                return;
            }
        }
        finish(0x21b623u,0);
    }

    void finish_commit() {
        mark(0x21b60eu);
        flags().logic(gp()[0],4);
        put(0x21b610u,signature_handle,no_signature);
        mark(0x21b61au);
        if(!flags().zf)put(0x21b61cu,signature_failed,1,1);
        finish(0x21b623u,0);
    }

    void reset() {
        mark(0x21b710u);
        gp()[0]=read(signature_handle);
        mark(0x21b715u);
        flags().minus(gp()[0],no_signature,4);
        mark(0x21b718u);
        if(!flags().zf) {
            push(0x21b71au,0);
            push(0x21b71cu,gp()[0]);
            call(0x21b71du,0x2e0847u,0x21b722u);
        }
        mark(0x21b722u);
        gp()[0]=flags().logic(0,4);
        push(0x21b724u,gp()[7]);
        mark(0x21b725u);
        gp()[1]=0x41u;
        mark(0x21b72au);
        gp()[7]=0x47c610u;
        clear_words(0x21b72fu);
        put(0x21b731u,signature_failed,0,1);
        put(0x21b736u,signature_digest,0);
        put(0x21b73bu,signature_digest+4u,0);
        put(0x21b740u,signature_digest+8u,0);
        put(0x21b745u,signature_digest+12u,0);
        put(0x21b74au,signature_digest+16u,0);
        put(0x21b74fu,signature_handle,no_signature);
        put(0x21b759u,uses_signature,0,1);
        put(0x21b75eu,signature_initialized,0,1);
        pop(0x21b763u,7);
        finish(0x21b764u,0);
    }

private:
    static constexpr auto signature_handle=0x47c728u;
    static constexpr auto uses_signature=0x47c72cu;
    static constexpr auto signature_initialized=0x47c72du;
    static constexpr auto signature_failed=0x47c72eu;
    static constexpr auto signature_digest=0x47c714u;
    static constexpr auto no_signature=0xffffffffu;
    State &state_;
    Dispatch &dispatch_;

    auto &gp() { return state_.gp; }
    auto &flags() { return state_.flags; }
    void mark(std::uint32_t pc) { state_.instruction_literal(pc); }
    std::uint32_t read(std::uint32_t address,unsigned width=4) {
        return physics_step_detail::r(state_.memory,address,width);
    }
    void store(std::uint32_t site,std::uint32_t address,std::uint32_t value,unsigned width=4) {
        physics_step_detail::w(state_.memory,state_.observe,site,address,width,value);
    }
    void put(std::uint32_t site,std::uint32_t address,std::uint32_t value,unsigned width=4) {
        mark(site);
        store(site,address,value,width);
    }
    void load_byte(std::uint32_t site,unsigned reg,std::uint32_t address) {
        mark(site);
        state_.set(reg,read(address,1),1,0);
    }
    bool test_byte(std::uint32_t site,std::uint32_t branch,unsigned reg) {
        mark(site);
        flags().logic(gp()[reg]&0xffu,1);
        mark(branch);
        return !flags().zf;
    }
    void push(std::uint32_t site,std::uint32_t value) {
        mark(site);
        state_.push(site,value);
    }
    void pop(std::uint32_t site,unsigned reg) {
        mark(site);
        gp()[reg]=state_.pop();
    }
    void call(std::uint32_t site,std::uint32_t owner,std::uint32_t resume) {
        push(site,resume);
        dispatch_(state_,owner,site);
    }
    void finish(std::uint32_t site,unsigned argument_bytes) {
        mark(site);
        state_.pop();
        gp()[4]+=argument_bytes;
    }
    void clear_words(std::uint32_t site) {
        const auto stride=state_.other_flags&0x400u?0xfffffffcu:4u;
        while(gp()[1]) {
            put(site,gp()[7],gp()[0]);
            gp()[7]+=stride;
            --gp()[1];
        }
    }
};

} // namespace halo2::native_campaign_cache_signature_tu15
