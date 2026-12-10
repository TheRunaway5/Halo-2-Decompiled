#pragma once

#include "physics/runtime/physics_step_internal.hpp"

namespace halo2::native_campaign_bsp_cache_load_tu15 {

// 1255C0 reads a selected BSP and publishes the two resident tag entries.
template<class State,class Dispatch>
class BspCacheLoad {
public:
    BspCacheLoad(State& state,Dispatch& dispatch):state_(state),dispatch_(dispatch) {}

    void run() {
        mark(0x1255c0u);
        gp()[esp]=flags().minus(gp()[esp],0x120u,4);
        push(0x1255c6u,gp()[ebx]);
        push(0x1255c7u,gp()[esi]);
        push(0x1255c8u,gp()[edi]);
        mark(0x1255c9u);
        gp()[edi]=gp()[eax];
        gp()[esi]=read(0x1255cbu,gp()[edi]+4u);
        mark(0x1255ceu);
        state_.set(ebx,flags().logic(0,1),1,0);
        mark(0x1255d0u);
        flags().logic(gp()[esi]&0x1ffu,4);
        mark(0x1255d6u);
        if(!flags().zf) {
            mark(0x1255d8u);
            gp()[esi]=flags().logic(gp()[esi]|0x1ffu,4);
            mark(0x1255deu);
            gp()[esi]=flags().increment(gp()[esi],4,false);
        }
        gp()[eax]=read(0x1255dfu,gp()[edi]);
        gp()[edx]=read(0x1255e1u,gp()[edi]+8u);
        push(0x1255e4u,gp()[eax]);
        push(0x1255e5u,0xffffffffu);
        call(0x1255e7u,0x125870u,0x1255ecu);
        after_read();
    }

    void after_read() {
        if(!test(0x1255ecu,0x1255eeu,eax,1)) {
            finish(false);
            return;
        }
        load_byte(0x1255f4u,edx,signature_enabled);
        mark(0x1255fau);
        flags().logic(gp()[edx]&0xffu,1);
        gp()[eax]=read(0x1255fcu,gp()[edi]+4u);
        gp()[ecx]=read(0x1255ffu,gp()[edi]+8u);
        mark(0x125602u);
        if(!flags().zf) {
            load_byte(0x125604u,edx,signature_failed);
            if(!test(0x12560au,0x12560cu,edx,1)) {
                push(0x12560eu,gp()[eax]);
                push(0x12560fu,gp()[ecx]);
                gp()[ecx]=read(0x125610u,signature_handle);
                push(0x125616u,gp()[ecx]);
                call(0x125617u,0x2e07f9u,0x12561cu);
                after_update();
                return;
            }
            close_signature();
            return;
        }
        verify_signature();
    }

    void after_update() {
        if(test(0x12561cu,0x12561eu,eax,4)) {
            call(0x125620u,0x21b5f0u,0x125625u);
            put(0x125625u,signature_failed,1,1);
        }
        close_signature();
    }

    void after_close() {
        mark(0x12564au);
        flags().logic(gp()[eax],4);
        put(0x12564cu,signature_handle,0xffffffffu);
        mark(0x125656u);
        if(!flags().zf)put(0x125658u,signature_failed,1,1);
        verify_signature();
    }

    void after_verification() {
        if(!test(0x125669u,0x12566bu,eax,1)) {
            mark(0x12566du);
            gp()[eax]=0x120u;
            mark(0x125672u);
            gp()[edx]=gp()[esp]+0xcu;
            call(0x125676u,0x9b3c0u,0x12567bu);
        }
        publish_bsp();
    }

    void publish_bsp() {
        gp()[eax]=read(0x12567bu,gp()[edi]+8u);
        flags().minus(read(0x12567eu,gp()[eax]+0xcu),0x73627370u,4);
        mark(0x125685u);
        if(!flags().zf) {
            finish(false);
            return;
        }
        put(0x125687u,0x556d94u,gp()[eax]);
        gp()[ecx]=signed_index(read(0x12568cu,gp()[edi]+0x14u,2));
        gp()[edx]=read(0x125690u,gp()[eax]+4u);
        gp()[eax]=read(0x125693u,0x4f0414u);
        mark(0x125698u);
        gp()[ecx]=flags().shift(gp()[ecx],4,4);
        put(0x12569bu,gp()[ecx]+gp()[eax]+8u,gp()[edx]);
        gp()[edi]=read(0x12569fu,gp()[edi]+0x1cu);
        mark(0x1256a2u);
        flags().minus(gp()[edi],0xffffffffu,4);
        mark(0x1256a5u);
        if(!flags().zf) {
            gp()[edx]=read(0x1256a7u,0x556d94u);
            gp()[edx]=read(0x1256adu,gp()[edx]+8u);
            mark(0x1256b0u);
            gp()[ecx]=signed_index(gp()[edi]);
            mark(0x1256b3u);
            gp()[ecx]=flags().shift(gp()[ecx],4,4);
            put(0x1256b6u,gp()[ecx]+gp()[eax]+8u,gp()[edx]);
        }
        finish(true);
    }

private:
    using Word=std::uint32_t;
    enum Register : unsigned {eax,ecx,edx,ebx,esp,ebp,esi,edi};
    static constexpr Word digest=0x47c714u;
    static constexpr Word signature_handle=0x47c728u;
    static constexpr Word signature_enabled=0x47c72cu;
    static constexpr Word signature_failed=0x47c72eu;
    State& state_;
    Dispatch& dispatch_;

    auto& gp() { return state_.gp; }
    auto& flags() { return state_.flags; }
    void mark(Word site) { state_.instruction_literal(site); }
    Word read(Word site,Word address,unsigned width=4) {
        mark(site);
        return physics_step_detail::r(state_.memory,address,width);
    }
    void put(Word site,Word address,Word value,unsigned width=4) {
        mark(site);
        physics_step_detail::w(state_.memory,state_.observe,site,address,width,value);
    }
    void load_byte(Word site,Register destination,Word address) {
        state_.set(destination,read(site,address,1),1,0);
    }
    bool test(Word site,Word branch,Register operand,unsigned width) {
        mark(site);
        flags().logic(gp()[operand]&(width==1?0xffu:0xffffffffu),width);
        mark(branch);
        return !flags().zf;
    }
    void push(Word site,Word value) {
        mark(site);
        state_.push(site,value);
    }
    void pop(Word site,Register destination) {
        mark(site);
        gp()[destination]=state_.pop();
    }
    void call(Word site,Word owner,Word resume) {
        push(site,resume);
        dispatch_(state_,owner,site);
    }
    static Word signed_index(Word value) {
        const auto low=value&0xffffu;
        return (low^0x8000u)-0x8000u;
    }

    void close_signature() {
        load_byte(0x12562cu,eax,signature_enabled);
        if(test(0x125631u,0x125633u,eax,1)) {
            gp()[eax]=read(0x125635u,signature_handle);
            mark(0x12563au);
            flags().minus(gp()[eax],0xffffffffu,4);
            mark(0x12563du);
            if(!flags().zf) {
                push(0x12563fu,digest);
                push(0x125644u,gp()[eax]);
                call(0x125645u,0x2e0847u,0x12564au);
                after_close();
                return;
            }
        }
        verify_signature();
    }

    void verify_signature() {
        mark(0x12565fu);
        gp()[edx]=gp()[esp]+0xcu;
        push(0x125663u,gp()[edx]);
        call(0x125664u,0x21b630u,0x125669u);
        after_verification();
    }

    void finish(bool success) {
        pop(success?0x1256bau:0x1256c6u,edi);
        pop(success?0x1256bbu:0x1256c7u,esi);
        mark(success?0x1256bcu:0x1256c8u);
        state_.set(eax,success?1u:gp()[ebx]&0xffu,1,0);
        pop(success?0x1256beu:0x1256cau,ebx);
        mark(success?0x1256bfu:0x1256cbu);
        gp()[esp]=flags().plus(gp()[esp],0x120u,4);
        mark(success?0x1256c5u:0x1256d1u);
        state_.pop();
    }
};

} // namespace halo2::native_campaign_bsp_cache_load_tu15
