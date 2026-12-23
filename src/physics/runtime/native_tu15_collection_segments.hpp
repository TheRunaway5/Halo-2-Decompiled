#pragma once
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
#include "physics/runtime/native_tu15_closest_segments_frame.hpp"
#include "physics/runtime/native_tu15_collection_exchange.hpp"

namespace halo2::native_collection_segments {
using Word=std::uint32_t;
using Data=NativeTu15ClosestSegments;
using P=NativeTu15ClosestSegmentsPhase;
using M=NativeTu15ClosestSegmentsMask;

inline bool reference() {
    static const bool enabled=[] {
        const auto *p=std::getenv("HALO2_REFERENCE_COLLECTION_SEGMENTS");
        return p && *p;
    }();
    return enabled;
}

struct Segment {__m128 point,direction;};
struct Inputs {
    Word entry,base;
    struct Arguments {Word point_a,direction_a,point_b,direction_b,output;} args;
    Segment a,b;
    Word zero,one,epsilon;
};
static_assert(sizeof(Inputs::Arguments)==20);

// The selected owner saves EBP, aligns down, allocates 40 bytes and saves
// ESI, EDI. The caller then owns the return slot and five pointer arguments.
// A single ordinary page per destination also excludes dirtying untouched
// pages in alignment gaps. Check host identities as well as source alignment.
inline bool bind(const SourcePhysicsContactMemory &bank,Word entry,const Word *cursor,Inputs &q) {
    if(std::endian::native!=std::endian::little || entry<52u || entry>0xffffffffu-23u)return false;
    q.entry=entry;
    q.base=((entry-4u)&~15u)-48u;
    const auto extent=entry-q.base+24u;
    const auto *stack=bank.direct_page(q.base,extent);
    if(!stack || !stack->writable)return false;
    const auto *frame=stack->bytes+(q.base&4095u);
    std::memcpy(&q.args,frame+(entry-q.base)+4u,sizeof(q.args));
    const auto &a=q.args;
    if((a.point_a|a.direction_a|a.point_b|a.direction_b|a.output)&15u)return false;
    const auto *output=bank.direct_page(a.output,36u);
    if(!output || !output->writable)return false;
    const auto *result=output->bytes+(a.output&4095u);
    using native_collection_exchange::overlap;
    if(overlap(frame,extent,result,36) || overlap(frame,extent,cursor,4) ||
       overlap(result,36,cursor,4))return false;

    // The physical owner reloads B after writing the point on A. With no
    // aliases or callbacks both loads observe the same vector. No borrowed
    // view, including a view of a constant, survives the first store.
    const auto read=[&](Word address,auto &value) {
        constexpr auto bytes=sizeof(value);
        // The live image publishes the three constants as narrow ordinary
        // regions. Never assume the rest of their page is mapped.
        const auto *page=bank.direct_page(address,bytes);
        const auto view=!page && bytes==4 ? bank.try_read_view(address,bytes) : std::nullopt;
        if(!page && !view)return false;
        const auto *p=page ? page->bytes+(address&4095u) : view->data();
        if(overlap(frame,extent,p,bytes) || overlap(result,36,p,bytes) ||
           overlap(cursor,4,p,bytes))return false;
        std::memcpy(&value,p,bytes);return true;
    };
    return read(a.point_a,q.a.point) && read(a.direction_a,q.a.direction) &&
           read(a.point_b,q.b.point) && read(a.direction_b,q.b.direction) &&
           read(0x46a0e8u,q.zero) && read(0x46a0d0u,q.one) && read(0x46a25cu,q.epsilon);
}

// The same numerical owner runs with a typed copy of its inputs and nine
// native spill words. Publish every source store in order, even overwritten
// intermediates. None of the numerical steps or stores may call a provider.
template<class State,class Window> struct Frame {
    State &s;
    const Inputs &q;
    native_collection_exchange::Port<Window> out;
    native_raw_x87_detail::Scope<State> &fp;
    enum Slot : Word {
        determinant=0x0c,numerator=0x10,cross=0x14,length_b=0x18,length_a=0x1c,
        cross_square=0x20,product=0x24,along_b=0x28,along_a=0x2c
    };
    std::array<Word,9> spills{};
    Word &local(Slot slot){return spills[(slot-0x0cu)/4u];}
    void write(Slot slot,Word bits) {
        local(slot)=bits;
        out.store(0,q.base+slot,4,bits);
    }
    void begin(Data &d) {
        d.scratch=q.base;
        out.store(0x312620u,q.entry-4u,4,s.gp[5]);
        out.store(0x312629u,q.base+4u,4,s.gp[6]);
        out.store(0x31262au,q.base,4,s.gp[7]);
    }
    void require_capacity(unsigned n){fp.require_capacity(n);}
    Word argument(P phase,const Data &) const {
        switch(phase){
        case P::first_point_argument:return q.args.point_a;
        case P::first_direction_argument:return q.args.direction_a;
        case P::second_point_argument:return q.args.point_b;
        case P::second_direction_argument:return q.args.direction_b;
        case P::output_argument:return q.args.output;
        default:throw std::logic_error("Unknown closest-segments argument");
        }
    }
    __m128 vector_read(P phase,const Data &d,Word) const {
        switch(phase){
        case P::first_point:return q.a.point;
        case P::first_direction:return q.a.direction;
        case P::second_point:case P::fresh_second_point:return q.b.point;
        case P::second_direction:case P::fresh_second_direction:return q.b.direction;
        case P::fresh_separation:return d.separation;
        default:throw std::logic_error("Unknown closest-segments vector");
        }
    }
    void vector_write(P,const Data &,Word address,__m128 value) {
        out.store_vector(0,address,value);
    }
    void word_write(P phase,const Data &d,Word value) {
        switch(phase){
        case P::cross_store:return write(cross,value);
        case P::along_second_store:return write(along_b,value);
        case P::along_first_store:case P::second_ratio_copy:case P::distance_store:return write(along_a,value);
        case P::length_second_store:return write(length_b,value);
        case P::length_first_store:return write(length_a,value);
        case P::second_upper_store:case P::second_lower_store:return write(determinant,value);
        case P::distance_output:return out.store(0x3128a8u,d.output+0x20u,4,value);
        default:throw std::logic_error("Unknown closest-segments word store");
        }
    }
    Word scalar_read(P phase,const Data &) {
        switch(phase){
        case P::length_second_load:case P::numerator_length_second:
        case P::second_upper:case P::second_divide_denominator:return local(length_b);
        case P::length_first_load:case P::recompute_upper:case P::recompute_denominator:return local(length_a);
        case P::cross_first:case P::cross_second:case P::numerator_cross:
        case P::second_cross:case P::recompute_cross:return local(cross);
        case P::product_load:case P::parallel_product:return local(product);
        case P::cross_square_load:case P::parallel_cross_square:return local(cross_square);
        case P::numerator_along_first:case P::recompute_offset:case P::first_ratio:
        case P::second_ratio_reload:case P::distance_reload:return local(along_a);
        case P::numerator_along_second:case P::second_offset:return local(along_b);
        case P::scaled_numerator:case P::determinant_first:case P::determinant_second:
        case P::parallel_determinant:case P::fraction_denominator:case P::second_test:
        case P::recompute_fraction:case P::second_divide_numerator:case P::second_ratio:return local(determinant);
        case P::numerator_test:case P::numerator_fraction:
        case P::recompute_test:case P::recompute_numerator:return local(numerator);
        case P::zero_test:case P::zero_fraction:case P::second_zero:
        case P::recompute_zero:case P::recompute_zero_fraction:return q.zero;
        case P::parallel_epsilon:return q.epsilon;
        case P::one_fraction:case P::recompute_one_fraction:return q.one;
        default:throw std::logic_error("Unknown closest-segments scalar read");
        }
    }
    void scalar_store(P phase,const Data &,bool pop) {
        // The entire write has already been admitted. Unlike an ordinary
        // bank FST[P], no fallible callback can require rollback of ST(0).
        Word bits;
        if(pop)asm volatile("fstps %0":"=m"(bits)::"memory","st");
        else asm volatile("fsts %0":"=m"(bits)::"memory");
        switch(phase){
        case P::product_store:return write(product,bits);
        case P::cross_square_store:return write(cross_square,bits);
        case P::determinant_store:case P::second_fraction_store:case P::second_ratio_store:return write(determinant,bits);
        case P::numerator_store:case P::recompute_store:return write(numerator,bits);
        case P::first_ratio_store:return write(along_a,bits);
        default:throw std::logic_error("Unknown closest-segments x87 store");
        }
    }
    void relation(const Data &d,Word mask){s.flags.logic((d.relation>>8u)&mask,1);}
    void mask(const Data &d,M update) {
        if(update==M::clear || update==M::add_first_lower || update==M::add_first_upper)
            s.flags.logic(d.mask,4);
    }
    void complete(const Data &d) {
        // The first relation always supersedes the local-stack arithmetic
        // flags. All four saved registers survive unchanged on this path.
        s.gp[0]=s.gp[1]=d.mask;s.gp[2]=local(along_a);s.gp[4]=q.entry+4u;
        auto &x=s.xmm;
        x[0]=d.distance_product;x[1]=d.distance_xy;x[2]=d.distance;x[3]=d.length_second;
        x[4]=d.separation;x[5]=d.length_first;x[6]=d.along_first;
        *s.instruction_cursor->position=0x3128b1u;
    }
};

// Called after the ordinary 312620 source owner has admitted the image,
// instruction policy and masked floating-point environment.
template<class State> bool run(State &s) {
    const auto *scope=native_collection_exchange::Scope::for_child(s);
    if(!scope || reference() || native_raw_x87_detail::scoped_access_reference() ||
       native_mopp_ray_caller_detail::reference_words())return false;
    Inputs q;
    if(!bind(s.memory,s.gp[4],s.instruction_cursor->position,q))return false;
    const std::array<SourceRuntimeNativeWriteRange,2> ranges{{
        {q.base,q.entry-q.base},{q.args.output,36u}}};
    return scope->run(ranges,[&](SourceRuntimeNativeWriteWindow &window) {
        native_raw_x87_detail::Scope<State> fp{s};
        Frame<State,SourceRuntimeNativeWriteWindow> frame{s,q,{s.memory,window},fp};
        Data d;
        native_tu15_closest_segments(frame,d);
    });
}
} // namespace halo2::native_collection_segments
#endif
