#pragma once

#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/physics_instruction_remap_tu15.hpp"
#include "rendering/renderer/native_tu15_quaternion_matrix.hpp"
#include "rendering/renderer/native_tu15_rotation_product.hpp"

namespace halo2::native_motion_transforms {
using Word=std::uint32_t;
namespace math=native_tu15_leaves;
inline constexpr Word displacement=0x1390u;

// MotionState runs the Map Pack PCs through a TU1.5 adapter. Check every
// instruction (including alternate branches) before taking ownership. An
// interleaved table can also qualify through the adapter's ordinary lookup.
template<Word Delta,std::size_t N> bool covers(const PhysicsInstructionRemapTu15& remap,const Word (&sites)[N]) {
    const auto* first=remap.find(sites[0]);
    if(!first)return false;
    if(std::size_t(remap.bindings.data()+remap.bindings.size()-first)>=N) {
        bool match=true;
        for(std::size_t i=0;i<N;++i)
            if(first[i].key!=sites[i] || first[i].value!=sites[i]+Delta){match=false;break;}
        if(match)return true;
    }
    return remap.covers(sites,Delta);
}

template<class State,Word Delta=displacement> struct Access {
    State& state;
    Word* cursor;
    void at(Word pc)const {if(cursor)*cursor=pc+Delta;}
    Word word(Word pc,Word address)const {
        at(pc);
        return physics_step_detail::r(state.memory,address,4);
    }
    __m128 scalar(Word pc,Word address)const {
        return _mm_castsi128_ps(_mm_cvtsi32_si128(int(word(pc,address))));
    }
    void write(Word pc,Word address,Word bytes,std::uint64_t value)const {
        at(pc);
        physics_step_detail::w(state.memory,state.observe,pc,address,bytes,value);
    }
    void store(Word pc,Word address,__m128 value)const {write(pc,address,4,math::low_bits(value));}
    void push(Word pc,Word value)const {at(pc);state.push(pc,value);}
    Word pop(Word pc)const {at(pc);return state.pop();}
};

template<class State> struct Frame:Access<State> {
    using Access<State>::state;
    using Access<State>::word;
    using Access<State>::scalar;
    using Access<State>::write;
    using Access<State>::store;
    using Access<State>::pop;
    using Access<State>::push;

    // 144910. Keep the original scratch writes and reloads: input, output,
    // stack and constants may alias. In particular 1435FB..143645 leaves
    // three products below the caller's return address.
    void orientation()const {
        using math::ordered_mul_ss;
        using math::ordered_sum_ss;
        using math::ordered_difference_ss;
        auto& x=state.xmm;
        auto& sp=state.gp[4];
        const auto q=state.gp[1],out=state.gp[0];
        x[3]=scalar(0x143580u,q+4);x[2]=scalar(0x143585u,q+8);
        x[0]=scalar(0x14358au,q+12);x[1]=scalar(0x14358fu,q);
        x[4]=ordered_mul_ss(x[3],x[3]);
        x[1]=ordered_mul_ss(x[1],x[1]);
        x[3]=ordered_mul_ss(x[2],x[2]);
        x[1]=ordered_sum_ss(x[1],x[4]);
        x[1]=ordered_sum_ss(x[1],x[3]);
        x[2]=ordered_mul_ss(x[0],x[0]);
        sp=state.flags.minus(sp,12,4);
        x[1]=ordered_sum_ss(x[1],x[2]);
        state.flags.scalar_compare(x[1],scalar(0x1435bbu,0x46a0ecu),false);
        if(state.flags.cf || state.flags.zf)x[0]=_mm_setzero_ps();
        else x[0]=_mm_div_ss(scalar(0x1435c4u,0x46a11cu),x[1]);

        x[1]=scalar(0x1435d5u,q);x[4]=scalar(0x1435d9u,q+4);
        x[3]=scalar(0x1435deu,q+4);x[7]=scalar(0x1435e3u,0x46a0d0u);
        x[1]=ordered_mul_ss(x[1],x[0]);
        x[4]=ordered_mul_ss(x[4],x[0]);
        x[0]=ordered_mul_ss(x[0],scalar(0x1435f3u,q+8));
        x[2]=x[0];x[2]=ordered_mul_ss(x[2],scalar(0x1435fbu,q+12));
        x[5]=x[1];x[5]=ordered_mul_ss(x[5],scalar(0x143603u,q+12));
        store(0x143608u,sp+4,x[2]);
        x[2]=ordered_mul_ss(scalar(0x14360eu,q),x[1]);
        x[1]=ordered_mul_ss(scalar(0x143616u,q),x[4]);
        store(0x14361eu,sp,x[2]);
        x[2]=ordered_mul_ss(scalar(0x143623u,q),x[0]);
        x[3]=ordered_mul_ss(x[3],x[4]);x[6]=x[4];
        x[4]=scalar(0x143632u,q+4);
        x[6]=ordered_mul_ss(x[6],scalar(0x143637u,q+12));
        x[4]=ordered_mul_ss(x[4],x[0]);
        x[0]=ordered_mul_ss(x[0],scalar(0x143640u,q+8));
        store(0x143645u,sp+8,x[0]);

        x[0]=ordered_sum_ss(x[0],x[3]);
        x[3]=ordered_sum_ss(x[3],scalar(0x14364fu,sp));
        x[7]=ordered_difference_ss(x[7],x[0]);
        x[0]=scalar(0x143658u,sp+4);
        store(0x14365eu,out,x[7]);
        x[7]=ordered_difference_ss(x[1],x[0]);
        x[1]=ordered_sum_ss(x[1],x[0]);
        x[0]=scalar(0x14366du,0x46a0d0u);
        store(0x143675u,out+12,x[7]);store(0x14367au,out+4,x[1]);
        x[1]=scalar(0x14367fu,sp+8);
        x[1]=ordered_sum_ss(x[1],scalar(0x143685u,sp));
        x[7]=ordered_sum_ss(x[2],x[6]);
        store(0x143691u,out+24,x[7]);
        x[7]=ordered_difference_ss(x[0],x[1]);
        x[1]=ordered_difference_ss(x[4],x[5]);
        x[2]=ordered_difference_ss(x[2],x[6]);
        x[4]=ordered_sum_ss(x[4],x[5]);
        x[0]=ordered_difference_ss(x[0],x[3]);
        store(0x1436b0u,out+16,x[7]);store(0x1436b5u,out+28,x[1]);
        store(0x1436bau,out+8,x[2]);store(0x1436bfu,out+20,x[4]);
        store(0x1436c4u,out+32,x[0]);
        sp=state.flags.plus(sp,12,4);
        pop(0x1436ccu);
    }

    // 1459B0. Both source operands can equal the output, including at the
    // same time. REP MOVSD exposes its current iteration at a fault.
    void rotation()const {
        using namespace native_rotation_product_detail;
        auto& g=state.gp;auto& x=state.xmm;
        const auto out=g[0];
        g[4]=state.flags.minus(g[4],36,4);
        state.flags.minus(g[2],out,4);
        push(0x144625u,g[3]);push(0x144626u,g[6]);push(0x144627u,g[7]);
        g[3]=g[1];
        const auto copy=[&](Word pc,Word& source){
            g[6]=source;g[1]=9;g[7]=g[4]+12;
            const Word step=(state.other_flags&0x400u)?0u-4u:4u;
            while(g[1]){
                const auto value=word(pc,g[6]);write(pc,g[7],4,value);
                g[6]+=step;g[7]+=step;--g[1];
            }
            source=g[4]+12;
        };
        if(state.flags.zf)copy(0x144637u,g[2]);
        state.flags.minus(g[3],out,4);
        if(state.flags.zf)copy(0x14464cu,g[3]);
        for(unsigned e=0;e<9;++e){
            const auto& element=native_rotation_product::elements[e];
            for(unsigned t=0;t<3;++t){
                const auto term=element.terms[t];
                auto& product=x[t?1:0];
                product=scalar(first_sites[e][t]-displacement,(term.left_first?g[2]:g[3])+term.first);
                product=math::ordered_mul_ss(product,
                    scalar(second_sites[e][t]-displacement,(term.left_first?g[3]:g[2])+term.second));
                if(t)x[0]=math::ordered_sum_ss(x[0],x[1]);
            }
            store(store_sites[e]-displacement,out+element.out,x[0]);
        }
        g[7]=pop(0x1447ceu);g[6]=pop(0x1447cfu);g[3]=pop(0x1447d0u);
        g[4]=state.flags.plus(g[4],36,4);
        pop(0x1447d4u);
    }

    // Reuse the native 145560 affine product. A direct-page read cannot
    // call out. Publish all intermediate lanes before every other provider
    // access, including the final return-address read.
    struct Product {
        const Frame& frame;
        struct NoFlags {};
        math::Machine<NoFlags> m{};
        explicit Product(const Frame& f):frame(f) {
            m.gp=frame.state.gp;
            for(unsigned n=0;n<8;++n)m.x[n]=frame.state.xmm[n];
        }
        void publish()const {
            frame.state.gp=m.gp;
            for(unsigned n=0;n<8;++n)frame.state.xmm[n]=m.x[n];
        }
        void read(Word pc,Word address,std::span<std::byte> dst)const {
            frame.at(pc-displacement);
            if(const auto* page=frame.state.memory.direct_page(address,dst.size())){
                std::memcpy(dst.data(),page->bytes+(address&4095u),dst.size());
                return;
            }
            publish();
            frame.state.memory.read(address,dst);
        }
        Word rd(Word pc,Word address,Word size)const {
            Word value{};
            read(pc,address,std::as_writable_bytes(std::span(&value,1)).first(size));
            return value;
        }
        __m128 half(Word pc,Word address,__m128 value,unsigned offset)const {
            read(pc,address,std::as_writable_bytes(std::span(&value,1)).subspan(offset,8));
            return value;
        }
        void st(Word pc,Word address,Word bytes,std::uint64_t value)const {
            publish();
            frame.write(pc-displacement,address,bytes,value);
        }
        void run(){math::kernel_145560(*this,m);publish();}
    };
};

inline bool reference(){
    static const bool value=[]{
        const auto* p=std::getenv("HALO2_REFERENCE_VEHICLE_TRANSFORMS");
        return p && *p;
    }();
    return value;
}
template<Word Delta,class State,std::size_t N>
Word* qualify(const State& s,const Word (&sites)[N],bool calls_children=false) {
    if(reference() || s.image!=SourcePhysicsContactImage::TitleUpdate15 ||
       s.instruction_cursor || s.literal_service_sites || (_mm_getcsr()&0x1f80u)!=0x1f80u)return nullptr;
    const auto* remap=s.services.instruction.template target<PhysicsInstructionRemapTu15>();
    if(!remap || !remap->source)return nullptr;
    if(calls_children && !remap->source->immutable_instruction_cursor.identifies(*remap->source))return nullptr;
    const auto* policy=remap->live_cursor();
    if(!policy || (policy->first_trace && *policy->first_trace) ||
       (policy->second_trace && *policy->second_trace) || (s.observe && !policy->observation_only_stores) ||
       !covers<Delta>(*remap,sites))return nullptr;
    return policy->position;
}
template<Word Entry,class State,std::size_t N>
bool run(State& s,const Word (&sites)[N]) {
    if(math::reference_mode())return false;
    if constexpr(Entry==0x143580u)if(native_quaternion_matrix_detail::reference_mode())return false;
    if constexpr(Entry==0x144620u)if(native_rotation_product_detail::reference_mode())return false;
    auto* cursor=qualify<displacement>(s,sites);
    if(!cursor)return false;
    Frame<State> frame{{s,cursor}};
    if constexpr(Entry==0x143580u)frame.orientation();
    else if constexpr(Entry==0x144620u)frame.rotation();
    else {
        static_assert(Entry==0x1441d0u);
        typename Frame<State>::Product product(frame);
        product.run();
    }
    return true;
}
} // namespace halo2::native_motion_transforms
