#pragma once

#include "physics/vehicles/native_tu15_motion_contact_setup.hpp"
#include "physics/runtime/physics_solver_internal.hpp"

namespace halo2::native_motion_transforms {
// Map Pack 2090A0, TU1.5 20D9A0. The child calls can replace the results
// and all volatile registers. Reload the original stack slots after each
// call, and preserve their physical order even for overlapping operands.
template<class State,class Route> struct MotionIntegration:Access<State,setup_delta> {
    using Base=Access<State,setup_delta>;
    using Base::state;
    using Base::at;
    using Base::word;
    using Base::scalar;
    using Base::write;
    using Base::store;
    using Base::push;
    using Base::pop;
    Route route;
    void call(Word pc,Word target=0)const {
        push(pc,pc+setup_delta+(pc==0x2091d2u?3:5));
        route(state,pc,target);
    }
    Word read_small(Word pc,Word address,unsigned size=1)const {
        at(pc);
        return physics_step_detail::r(state.memory,address,size);
    }

    void inputs()const {
        auto& [a,c,d,b,sp,p,i,j]=state.gp;
        auto& flags=state.flags;
        auto& x=state.xmm;
        push(0x2090a0u,p);
        p=sp;sp=flags.logic(sp&~15u,4);sp=flags.minus(sp,0xc4,4);
        a=word(0x2090acu,0x51df54u);
        x[0]=scalar(0x2090b1u,a+4);
        a=word(0x2090b6u,p+8);d=word(0x2090b9u,0x4ecbd0u);
        a=flags.logic(a&0xffffu,4);c=3*a;
        a=word(0x2090c7u,d+0x44);push(0x2090cau,b);
        b=word(0x2090cbu,a+4*c+8);
        a=word(0x2090cfu,b+0xb4);
        c=word(0x2090d5u,0x52be5cu);d=word(0x2090dbu,c+0x44);
        push(0x2090deu,i);
        a=flags.logic(a&0xffffu,4);i=5*a;
        push(0x2090e7u,j);j=word(0x2090e8u,p+12);
        i=flags.shift(i,5,4);i=flags.plus(i,d,4);
        d=sp+0x24;push(0x2090f4u,d);
        a=sp+0x1c;push(0x2090f9u,a);push(0x2090fau,j);
        store(0x2090fbu,sp+0x3c,x[0]);
        call(0x209101u);
        flags.logic(a&255u,1);
        if(flags.zf){
            x[0]=_mm_setzero_ps();
            store(0x20910du,p+16,x[0]);
        }
        // The optional two additions have different destinations. The
        // second updates the stack in place, one component at a time.
        a=word(0x209112u,p+20);flags.logic(a,4);
        if(!flags.zf){
            x[4]=scalar(0x209119u,a);x[3]=scalar(0x20911du,a+4);x[2]=scalar(0x209122u,a+8);
            x[4]=math::ordered_sum_ss(x[4],scalar(0x209127u,sp+0x18));
            x[3]=math::ordered_sum_ss(x[3],scalar(0x20912du,sp+0x1c));
            x[2]=math::ordered_sum_ss(x[2],scalar(0x209133u,sp+0x20));
        }else{
            x[2]=scalar(0x20913bu,sp+0x20);x[3]=scalar(0x209141u,sp+0x1c);x[4]=scalar(0x209147u,sp+0x18);
        }
        a=word(0x20914du,p+24);flags.logic(a,4);
        if(!flags.zf){
            for(unsigned n=0;n<3;++n){
                const auto pc=n==0?0x209154u:0x209164u+(n-1)*17;
                const auto dst=sp+0x24+4*n;
                x[0]=scalar(pc,a+4*n);
                x[0]=math::ordered_sum_ss(x[0],scalar(0x209158u+17*n,dst));
                store(0x20915eu+17*n,dst,x[0]);
            }
        }
        a=word(0x209186u,p+8);c=sp+0x34;push(0x20918du,c);
        c=sp+0x44;call(0x209192u,0xbc200u);
        d=word(0x209197u,i+0x70);a=word(0x20919au,d+0x40);c=word(0x20919du,a+0x3c);
        x[0]=scalar(0x2091a0u,0x46a0d0u);
        x[0]=_mm_div_ss(x[0],scalar(0x2091a8u,j+0x6c));
        d=word(0x2091adu,c);a=sp+0x70;
        for(unsigned n:{4u,3u,2u})x[n]=math::ordered_mul_ss(x[n],x[0]);
        push(0x2091bfu,a);
        for(unsigned n=0;n<3;++n)store(0x2091c0u+6*n,sp+0x1c+4*n,x[4-n]);
        call(0x2091d2u,word(0x2091d2u,d+0x34));
    }

    void basis()const {
        auto& [a,c,d,b,sp,p,i,j]=state.gp;
        auto& x=state.xmm;
        // The virtual call supplies three padded rows. The ninth load
        // precedes REP MOVSD but the ninth store follows it.
        constexpr Word loads[]{0x2091d5,0x2091e1,0x2091ed,0x2091f9,0x209208,0x209217,0x209226,0x209235};
        for(unsigned n=0;n<8;++n){
            x[0]=scalar(loads[n],sp+0x70+16*(n/3)+4*(n%3));
            if(n==7){i=j+12;c=9;j=sp+0xac;a=sp+0x4c;}
            store(n==7?0x209251u:loads[n]+(n<3?6:9),sp+0x4c+4*n,x[0]);
        }
        x[0]=scalar(0x209257u,sp+0x98);
        const auto delta=state.other_flags&0x400u?0u-4u:4u;
        while(c){
            const auto value=word(0x209260u,i);
            write(0x209260u,j,4,value);
            i+=delta;j+=delta;--c;
        }
        c=a;d=sp+0xac;
        store(0x20926bu,sp+0x6c,x[0]);
        call(0x209271u);
        a=sp+0xac;c=a;
        call(0x20927fu);
        c=a;a=sp+0x4c;d=a;
        call(0x20928cu);
    }

    void integrate()const {
        const auto sp=state.gp[4],p=state.gp[5];
        auto& x=state.xmm;
        using math::ordered_mul_ss;
        using math::ordered_sum_ss;
        // Form the three products in the authenticated addition order.
        // Accumulating from a zero seed changes both signed zero and NaNs.
        x[3]=scalar(0x209291u,sp+0x2c);x[4]=scalar(0x209297u,sp+0x28);
        x[0]=scalar(0x20929du,sp+0x64);x[1]=scalar(0x2092a3u,sp+0x58);
        x[5]=scalar(0x2092a9u,sp+0x24);x[2]=scalar(0x2092afu,sp+0x5c);
        x[1]=ordered_mul_ss(x[1],x[4]);x[0]=ordered_mul_ss(x[0],x[3]);
        x[0]=ordered_sum_ss(x[0],x[1]);
        x[1]=ordered_mul_ss(scalar(0x2092c1u,sp+0x4c),x[5]);
        x[2]=ordered_mul_ss(x[2],x[4]);x[0]=ordered_sum_ss(x[0],x[1]);
        x[1]=ordered_mul_ss(scalar(0x2092d3u,sp+0x68),x[3]);
        x[1]=ordered_sum_ss(x[1],x[2]);
        x[2]=ordered_mul_ss(scalar(0x2092e1u,sp+0x50),x[5]);
        x[1]=ordered_sum_ss(x[1],x[2]);
        x[2]=ordered_mul_ss(scalar(0x2092efu,sp+0x6c),x[3]);
        x[3]=ordered_mul_ss(scalar(0x2092f9u,sp+0x60),x[4]);
        x[4]=scalar(0x209303u,sp+0x18);
        x[2]=ordered_sum_ss(x[2],x[3]);
        x[3]=ordered_mul_ss(scalar(0x20930du,sp+0x54),x[5]);
        x[2]=ordered_sum_ss(x[2],x[3]);
        x[3]=scalar(0x20931bu,sp+0x30);
        x[5]=scalar(0x209321u,sp+0x1c);x[6]=scalar(0x209327u,sp+0x20);
        accumulate(5,0x209331u,0x44);
        accumulate(0,0x20933bu,0x34);
        accumulate(2,0x209345u,0x3c);
        x[7]=x[5];x[5]=x[0];x[0]=scalar(0x209351u,p+16);
        store(0x209356u,sp+0x3c,x[2]);
        x[2]=_mm_setzero_ps();
        state.flags.scalar_compare(x[0],x[2],false);
        accumulate(4,0x209366u,0x40);
        accumulate(6,0x209370u,0x48);
        accumulate(1,0x20937au,0x38);
        store(0x209380u,sp+0x40,x[4]);store(0x209386u,sp+0x44,x[7]);
        store(0x20938cu,sp+0x48,x[6]);store(0x209392u,sp+0x34,x[5]);
        store(0x209398u,sp+0x38,x[1]);
    }
    void accumulate(unsigned lane,Word read_pc,Word offset)const {
        auto& x=state.xmm;
        x[lane]=math::ordered_mul_ss(x[lane],x[3]);
        x[lane]=math::ordered_sum_ss(x[lane],scalar(read_pc,state.gp[4]+offset));
    }

    // Both limits use FSQRT and FDIVR with an extended intermediate.
    // Spill before each pop, leaving the exact x87 state at a rejected
    // store. The first limit also publishes its third stack component.
    long double extended(Word pc,Word address)const {
        return physics_step_detail::ext(physics_step_detail::f(word(pc,address)));
    }
    void spill(Word pc,Word address)const {
        auto& fp=state.fp;
        at(pc);
        write(pc,address,4,physics_step_detail::u(physics_step_detail::spill(fp.st(0))));
        fp.pop();
    }
    void limit(bool planar)const {
        auto& fp=state.fp;
        const auto sp=state.gp[4];
        const Word first=planar?0x2093edu:0x209476u;
        fp.push(extended(first,sp+0x30));
        at(first+4);
        fp.st(0)=physics_solver_detail::root(fp.st(0));
        const auto numerator=extended(first+6,planar?0x450348u:0x45034cu);
        fp.st(0)=physics_solver_detail::divide(numerator,fp.st(0));
        constexpr unsigned lanes[]{5,2,1};
        for(unsigned n=0;n<(planar?2u:3u);++n){
            const auto pc=first+12+n*16;
            const auto address=sp+(planar?0x24u:0x18u)+4*n;
            fp.push(extended(pc,address));
            at(pc+4);
            fp.st(0)=physics_step_detail::mul(fp.st(0),fp.st(1));
            spill(pc+6,address);
            state.xmm[planar?7*n:lanes[n]]=scalar(pc+10,address);
        }
        if(planar){
            const auto factor=extended(0x209419u,0x46a0e8u);
            fp.st(0)=physics_step_detail::mul(fp.st(0),factor);
            spill(0x20941fu,sp+0x2c);
        }else {
            at(0x2094b2u);
            fp.status&=~0x200u;
            fp.pop();
        }
    }

    void constrain()const {
        auto& x=state.xmm;
        const auto sp=state.gp[4];
        auto& flags=state.flags;
        using math::ordered_mul_ss;
        using math::ordered_sum_ss;
        x[6]=x[2];x[0]=_mm_div_ss(x[0],x[3]);
        x[6]=math::ordered_difference_ss(x[6],x[0]);
        x[0]=ordered_mul_ss(x[4],x[6]);x[7]=ordered_mul_ss(x[7],x[6]);
        store(0x2093bau,sp+0x2c,x[2]);
        x[2]=ordered_mul_ss(x[7],x[7]);x[4]=ordered_mul_ss(x[0],x[0]);
        x[2]=ordered_sum_ss(x[2],x[4]);
        flags.scalar_compare(x[2],scalar(0x2093d2u,0x46ab38u),false);
        store(0x2093d9u,sp+0x24,x[0]);store(0x2093dfu,sp+0x28,x[7]);
        store(0x2093e5u,sp+0x30,x[2]);
        if(!flags.cf && !flags.zf)limit(true);

        x[5]=ordered_mul_ss(x[5],x[6]);x[2]=x[1];
        x[1]=ordered_mul_ss(scalar(0x20942au,sp+0x3c),x[6]);
        x[2]=ordered_mul_ss(x[2],x[6]);
        x[4]=ordered_mul_ss(x[1],x[1]);
        x[6]=ordered_mul_ss(x[2],x[2]);
        x[4]=ordered_sum_ss(x[4],x[6]);
        x[6]=ordered_mul_ss(x[5],x[5]);
        x[4]=ordered_sum_ss(x[4],x[6]);
        flags.scalar_compare(x[4],scalar(0x209455u,0x46ab34u),false);
        store(0x20945cu,sp+0x18,x[5]);store(0x209462u,sp+0x1c,x[2]);
        store(0x209468u,sp+0x20,x[1]);store(0x20946eu,sp+0x30,x[4]);
        if(!flags.cf && !flags.zf)limit(false);

        accumulate(0,0x2094b8u,0x40);
        store(0x2094beu,sp+0x40,x[0]);x[0]=scalar(0x2094c4u,sp+0x2c);
        accumulate(7,0x2094ceu,0x44);
        accumulate(0,0x2094d8u,0x48);
        accumulate(5,0x2094e2u,0x34);
        accumulate(2,0x2094ecu,0x38);
        accumulate(1,0x2094f6u,0x3c);
        store(0x2094fcu,sp+0x44,x[7]);store(0x209502u,sp+0x48,x[0]);
        store(0x209508u,sp+0x34,x[5]);store(0x20950eu,sp+0x38,x[2]);
        store(0x209514u,sp+0x3c,x[1]);
    }

    void publish()const {
        auto& [a,c,d,b,sp,p,i,j]=state.gp;
        auto& flags=state.flags;
        i=word(0x20951au,p+8);c=sp+0x40;
        push(0x209521u,c);a=sp+0x38;
        call(0x209526u,0xb9800u);
        d=word(0x20952bu,p+12);c=flags.logic(0,4);
        const auto mask=b+0x38e;
        write(0x209530u,mask,2,c);
        a=word(0x209537u,d+4);
        flags.minus(word(0x20953au,a+0x44),c,4);
        if(!flags.zf && flags.sf==flags.of){
            a=d+0xb90;
            do{
                flags.minus(c,0x10000u,4);
                if(flags.sf==flags.of)break;
                flags.minus(read_small(0x20954du,a+1),0,1);
                bool clear=false;
                if(flags.zf){
                    flags.minus(read_small(0x209553u,a),0,1);
                    clear=!flags.zf;
                }
                i=flags.shift(1,c&255u,4);
                if(clear)i=~i;
                const auto pc=clear?0x209561u:0x209571u;
                const auto bits=read_small(pc,mask,2);
                write(pc,mask,2,flags.logic(clear?bits&i:bits|i,2));
                // Reload the definition and its bound after every store.
                i=word(0x209578u,d+4);j=word(0x20957bu,i+0x44);
                c=flags.increment(c,4,false);a=flags.plus(a,0xd8,4);
                flags.minus(c,j,4);
            }while(flags.sf!=flags.of);
        }
        j=pop(0x209588u);i=pop(0x209589u);b=pop(0x20958au);sp=p;
        p=pop(0x20958du);pop(0x20958eu);sp+=20;
    }
    void run()const {
        inputs();
        basis();
        integrate();
        if(!state.flags.cf && !state.flags.zf)constrain();
        publish();
    }
};
template<class State,std::size_t N,class Route>
bool integrate_motion(State& s,const Word (&sites)[N],Route route) {
    auto* cursor=qualify<setup_delta>(s,sites,true);
    if(!cursor)return false;
    MotionIntegration<State,Route>{{s,cursor},route}.run();
    return true;
}
} // namespace halo2::native_motion_transforms
