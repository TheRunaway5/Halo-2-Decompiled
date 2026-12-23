#pragma once

#include "physics/vehicles/native_tu15_motion_transforms.hpp"

namespace halo2::native_motion_transforms {
// Vehicle-motion 2095A0 maps to TU1.5 20DEA0. The two banks starting
// at +90 and +B10 are built from distinct +3C and +44 definition blocks.
// The child route belongs to the original MotionState translation unit.
inline constexpr Word setup_delta=0x4900u;
template<class State,class Route> struct ContactSetup:Access<State,setup_delta> {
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
    auto& flags()const{return state.flags;}
    Word byte(Word pc,Word address)const {
        at(pc);return physics_step_detail::r(state.memory,address,1);
    }
    Word half(Word pc,Word address)const {
        at(pc);return physics_step_detail::r(state.memory,address,2);
    }
    void put(Word pc,Word address,Word value)const {write(pc,address,4,value);}
    void call(Word pc)const {
        push(pc,pc+5u+setup_delta);
        route(state,pc);
    }
    bool positive()const{return !flags().zf && flags().sf==flags().of;}
    bool less()const{return flags().sf!=flags().of;}
    Word direction(Word width)const {return state.other_flags&0x400u?0u-width:width;}
    // Keep the advancing REP operands visible on a failed access. This
    // operation may alias its source, so it cannot use memcpy or memmove.
    void copy_pose(Word pc)const {
        auto& [a,c,d,b,sp,p,i,j]=state.gp;
        c=13;i=p;
        const auto delta=direction(4);
        while(c){
            const auto value=word(pc,i);
            put(pc,j,value);
            i+=delta;j+=delta;--c;
        }
    }
    void clear(Word pc,Word width)const {
        auto& [a,c,d,b,sp,p,i,j]=state.gp;
        const auto delta=direction(width);
        while(c){write(pc,j,width,a);j+=delta;--c;}
    }
    void local_axis()const {
        auto& [a,c,d,b,sp,p,i,j]=state.gp;
        auto& x=state.xmm;
        using math::ordered_mul_ss;
        using math::ordered_sum_ss;
        x[4]=scalar(0x2096abu,p);x[3]=scalar(0x2096b0u,0x46a0d0u);
        x[0]=scalar(0x2096b8u,sp+0x30);x[1]=scalar(0x2096beu,sp+0x34);
        x[2]=scalar(0x2096c4u,sp+0x38);
        flags().scalar_compare(x[4],x[3],true);
        state.set(0,flags().bits()|2u,1,8);
        flags().logic((a>>8)&0x44u,1);
        c=b+0x80;
        if(flags().pf){
            x[3]=_mm_div_ss(x[3],x[4]);
            for(unsigned n=0;n<3;++n)x[n]=ordered_mul_ss(x[n],x[3]);
        }
        const auto row=[&](Word pc,Word offset,Word out,Word store_pc){
            x[3]=scalar(pc,p+offset+8);
            x[4]=scalar(pc+5,p+offset+4);
            x[3]=ordered_mul_ss(x[3],x[2]);
            x[4]=ordered_mul_ss(x[4],x[1]);
            x[3]=ordered_sum_ss(x[3],x[4]);
            x[4]=scalar(pc+22,p+offset);
            x[4]=ordered_mul_ss(x[4],x[0]);
            x[3]=ordered_sum_ss(x[3],x[4]);
            store(store_pc,out,x[3]);
        };
        row(0x2096e9u,4,c,0x20970cu);
        row(0x209710u,16,c+4,0x209733u);
        x[3]=scalar(0x209738u,p+36);
        x[3]=ordered_mul_ss(x[3],x[2]);
        x[2]=scalar(0x209741u,p+32);
        x[2]=ordered_mul_ss(x[2],x[1]);
        x[1]=scalar(0x20974au,p+28);
        x[3]=ordered_sum_ss(x[3],x[2]);
        x[1]=ordered_mul_ss(x[1],x[0]);
        x[3]=ordered_sum_ss(x[3],x[1]);
        a=c;store(0x20975du,c+8,x[3]);
        call(0x209762u);
    }
    void initialize_banks()const {
        auto& [a,c,d,b,sp,p,i,j]=state.gp;
        a=word(0x209767u,sp+0x20);
        state.xmm[0]=_mm_setzero_ps();
        a=flags().plus(a,0x1b0,4);store(0x209773u,b+0x8c,state.xmm[0]);
        d=word(0x20977bu,a);c=b+0x74;put(0x209780u,c,d);
        d=word(0x209782u,a+4);put(0x209785u,c+4,d);
        a=word(0x209788u,a+8);put(0x20978bu,c+8,a);
        c=word(0x20978eu,j+0x3c);
        c=flags().product(c,0xa8);i=word(0x209797u,sp+0x18);
        d=c;c=flags().right(c,2,4,false);
        a=flags().logic(0,4);j=b+0x90;
        clear(0x2097a8u,4);
        c=flags().logic(d&3u,4);clear(0x2097afu,1);
        c=word(0x2097b1u,i+0x44);
        c=flags().product(c,0xd8);d=c;a=flags().logic(0,4);
        c=flags().right(c,2,4,false);j=b+0xb10;
        clear(0x2097c7u,4);
        c=d;d=word(0x2097cbu,sp+0x1c);
        c=flags().logic(c&3u,4);clear(0x2097d2u,1);

        a=word(0x2097d4u,0x4ecbd0u);
        c=word(0x2097d9u,a+0x44);
        a=word(0x2097dcu,c+d+8);
        c=Word(std::int16_t(half(0x2097e0u,a+0x11a)));
        d=Word(std::int16_t(half(0x2097e7u,a+0x118)));
        c=flags().plus(c,a,4);
        // The signed divide-by-ten sequence also supplies live EDX.
        const auto product=std::int64_t(0x66666667)*std::int32_t(d);
        a=Word(product);d=Word(std::uint64_t(product)>>32);
        flags().cf=flags().of=product!=std::int32_t(a);
        d=flags().right(d,2,4,true);
        a=flags().right(d,31,4,false);
        a=flags().plus(a,d,4);
        a=c+2*a;c=word(0x209804u,i+0x3c);
        put(0x209807u,sp+0x2c,a);
    }

    void first_block()const {
        auto& [a,c,d,b,sp,p,i,j]=state.gp;
        a=flags().logic(0,4);flags().minus(c,a,4);put(0x20980fu,sp+0x1c,a);
        if(!positive())return;
        b=flags().plus(b,0xc4,4);put(0x20981fu,sp+0x10,a);put(0x209823u,sp+0x14,b);
        do {
            c=word(0x209830u,i+0x40);d=word(0x209833u,sp+0x10);
            a=word(0x209837u,d+c);c=word(0x20983au,sp+0xc0);
            push(0x209841u,1);push(0x209843u,a);push(0x209844u,c);
            state.set(1,flags().logic(0,1),1,0);
            b=sp+0x54;call(0x20984bu);
            j=word(0x209850u,sp+0x14);a=word(0x209854u,sp+0x14);
            j=flags().plus(j,0u-0x34u,4);
            flags().minus(half(0x20985bu,sp+0x48),0,2);
            copy_pose(0x209868u);
            c=word(0x20986au,sp+0xa8);j=word(0x209871u,sp+0x10);
            d=a;put(0x209877u,d,c);
            c=word(0x209879u,sp+0xac);put(0x209880u,d+4,c);
            c=word(0x209883u,sp+0xb0);put(0x20988au,d+8,c);
            c=word(0x20988du,sp+0x74);d=a+0x50;put(0x209894u,d,c);
            c=word(0x209896u,sp+0x78);put(0x20989au,d+4,c);
            c=word(0x20989du,sp+0x7c);put(0x2098a1u,d+8,c);
            c=word(0x2098a4u,sp+0x1c);state.set(2,flags().zf,1,0);
            write(0x2098abu,a+0x4d,1,d);
            a=flags().plus(a,0xa8,4);put(0x2098b3u,sp+0x14,a);
            a=word(0x2098b7u,sp+0x18);d=word(0x2098bbu,a+0x3c);
            c=flags().increment(c,4,false);j=flags().plus(j,0x4c,4);
            flags().minus(c,d,4);
            put(0x2098c4u,sp+0x1c,c);put(0x2098c8u,sp+0x10,j);i=a;
        }while(less());
        b=word(0x2098d4u,sp+0xbc);
    }

    void second_block()const {
        auto& [a,c,d,b,sp,p,i,j]=state.gp;
        a=flags().logic(0,4);flags().minus(word(0x2098ddu,i+0x44),a,4);
        put(0x2098e0u,sp+0x1c,a);
        if(!positive())return;
        b=flags().plus(b,0xb44,4);put(0x2098f0u,sp+0x14,a);put(0x2098f4u,sp+0x10,b);
        do {
            a=word(0x209900u,i+0x48);d=word(0x209903u,sp+0x14);
            c=word(0x209907u,a+d);a=flags().plus(a,d,4);
            d=word(0x20990cu,sp+0xc0);
            push(0x209913u,1);push(0x209915u,c);push(0x209916u,d);
            state.set(1,flags().logic(0,1),1,0);
            b=sp+0x54;put(0x20991du,sp+0x34,a);
            call(0x209921u);
            j=word(0x209926u,sp+0x10);d=word(0x20992au,sp+0xa8);
            j=flags().plus(j,0u-0x34u,4);
            copy_pose(0x20993bu);
            c=word(0x20993du,sp+0x10);a=c;put(0x209943u,a,d);
            d=word(0x209945u,sp+0xac);put(0x20994cu,a+4,d);
            d=word(0x20994fu,sp+0xb0);put(0x209956u,a+8,d);

            a=word(0x209959u,sp+0x28);
            d=flags().right(word(0x20995du,a+4),4,4,false);
            flags().logic(d&1,1);
            if(!flags().zf){
                d=word(0x209968u,sp+0x20);state.set(2,byte(0x20996cu,d+0x348),1,0);
                state.set(2,flags().right(d&255u,5,1,false),1,0);
                flags().logic(d&1,1);
            }
            d=flags().zf?flags().logic(0,4):1;
            write(0x209983u,c+0x4e,1,d);
            d=flags().right(word(0x209986u,a+4),5,4,false);
            flags().logic(d&1,1);
            if(!flags().zf){
                d=word(0x209991u,a+0x48);flags().minus(d,~0u,4);
                if(!flags().zf){
                    i=word(0x209999u,sp+0x2c);
                    state.set(2,Word(std::int8_t(byte(0x20999du,i+d*8+1))),2,0);
                    flags().minus(d&0xffffu,half(0x2099a3u,a+0x42),2);
                    if(!less())write(0x2099a9u,c+0x7f,1,1);
                }
            }
            a=word(0x2099adu,sp+0x1c);j=word(0x2099b1u,sp+0x14);
            c=flags().plus(c,0xd8,4);put(0x2099bbu,sp+0x10,c);
            c=word(0x2099bfu,sp+0x18);d=word(0x2099c3u,c+0x44);
            a=flags().increment(a,4,false);j=flags().plus(j,0x4c,4);
            flags().minus(a,d,4);
            put(0x2099ccu,sp+0x1c,a);put(0x2099d0u,sp+0x14,j);i=c;
        }while(less());
    }

    void populate()const {
        auto& [a,c,d,b,sp,p,i,j]=state.gp;
        auto& x=state.xmm;
        push(0x209632u,b);push(0x209633u,0);
        c=sp+0x34;a=d;call(0x20963bu);
        b=word(0x209640u,sp+0xbc);i=b+0x3c;
        a=flags().logic(0,4);c=p;call(0x20964eu);
        d=word(0x209653u,p+0x70);a=word(0x209656u,d+0x40);
        a=word(0x209659u,a+0x3c);c=word(0x20965cu,a+0x70);
        x[0]=scalar(0x20965fu,a+0x78);x[1]=scalar(0x209664u,a+0x74);
        d=word(0x209669u,sp+0xc0);a=flags().plus(a,0x70,4);
        put(0x209673u,b+0x60,c);
        store(0x209676u,b+0x64,x[1]);store(0x20967bu,b+0x68,x[0]);
        a=flags().logic(0,4);c=p;
        put(0x209684u,b,d);put(0x209686u,b+4,j);
        call(0x209689u);
        a=word(0x20968eu,sp+0xc0);store(0x209695u,b+0x6c,x[0]);
        x[0]=_mm_setzero_ps();p=b+8;
        push(0x2096a0u,p);store(0x2096a1u,b+0x70,x[0]);
        call(0x2096a6u);
        local_axis();
        initialize_banks();
        first_block();
        second_block();
        j=word(0x2099dcu,sp+0x24);a=p;c=j;call(0x2099e4u);
        a=word(0x2099e9u,i+0x4c);flags().logic(a,4);b=pop(0x2099eeu);
        if(!flags().zf){
            i=word(0x2099f1u,i+0x50);
            flags().logic(byte(0x2099f4u,i+0x3c)&1,1);
            if(!flags().zf){
                i=flags().plus(i,0x48,4);
                d=word(0x2099fdu,i);a=word(0x2099ffu,i+4);c=word(0x209a02u,i+8);
                put(0x209a05u,sp+0x2c,d);d=word(0x209a09u,i+12);
                put(0x209a0cu,sp+0x30,a);a=word(0x209a10u,i+16);
                put(0x209a13u,sp+0x34,c);c=word(0x209a17u,i+20);
                put(0x209a1au,sp+0x3c,a);put(0x209a1eu,sp+0x40,c);
                a=sp+0x2c;c=p;i=j;put(0x209a2au,sp+0x38,d);
                call(0x209a2eu);
            }
        }
        state.set(0,1,1,0);
    }

    void run()const {
        auto& [a,c,d,b,sp,p,i,j]=state.gp;
        sp=flags().minus(sp,0xa8,4);
        d=word(0x2095a6u,sp+0xb0);c=word(0x2095adu,0x4ecbd0u);
        c=word(0x2095b3u,c+0x44);
        a=flags().logic(d&0xffffu,4);
        a=flags().shift(a*3,2,4);
        c=word(0x2095c3u,c+a+8);put(0x2095c7u,sp+12,a);
        a=flags().logic(word(0x2095cbu,c)&0xffffu,4);
        push(0x2095d2u,i);i=word(0x2095d3u,0x4f0414u);
        a=flags().shift(a,4,4);
        push(0x2095dcu,j);j=word(0x2095ddu,a+i+8);
        put(0x2095e1u,sp+0x18,c);
        c=word(0x2095e5u,c+0xb4);j=flags().plus(j,0x2ac,4);
        state.set(0,flags().logic(0,1),1,0);
        flags().minus(c,~0u,4);put(0x2095f6u,sp+0x10,j);
        if(!flags().zf){
            c=flags().logic(c&0xffffu,4);push(0x209606u,p);
            p=c*5;c=word(0x20960au,0x52be5cu);
            i=word(0x209610u,c+0x44);
            state.set(1,byte(0x209613u,j),1,0);
            p=flags().shift(p,5,4);p=flags().plus(p,i,4);
            flags().logic(c&1,1);put(0x20961du,sp+0x20,p);
            if(flags().zf){
                c=word(0x209627u,p+0x74);flags().logic(c,4);
                if(positive())populate();
            }
            p=pop(0x209a35u);
        }
        j=pop(0x209a36u);i=pop(0x209a37u);
        sp=flags().plus(sp,0xa8,4);
        pop(0x209a3eu);sp+=8;
    }
};

template<class State,std::size_t N,class Route>
bool contact_setup(State& s,const Word (&sites)[N],Route route) {
    // This parent calls through to the original children. Only a World
    // with a sealed callback can retain its cursor across those boundaries.
    auto* cursor=qualify<setup_delta>(s,sites,true);
    if(!cursor)return false;
    ContactSetup<State,Route>{{s,cursor},route}.run();
    return true;
}
} // namespace halo2::native_motion_transforms
