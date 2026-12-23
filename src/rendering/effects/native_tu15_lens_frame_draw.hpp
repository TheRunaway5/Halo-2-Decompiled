#pragma once

#include "rendering/effects/native_tu15_lens_draw_binding.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"
#include <bit>
#include <cstdio>
#include <cstring>
#include <optional>

namespace halo2::native_lens_frame_draw {
using Word=std::uint32_t;
namespace math=physics_step_detail;
enum Register : unsigned {eax,ecx,edx,ebx,esp,ebp,esi,edi};
using native_tu15_leaves::ordered_mul_ss;
using native_world_leaves_detail::ordered_add_ss;
inline __m128 scalar(Word value) {
    return _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<int>(value)));
}
inline Word bits(__m128 value){return Word(_mm_cvtsi128_si32(_mm_castps_si128(value)));}
inline __m128 mul(__m128 a,__m128 b){return ordered_mul_ss(a,b);}
inline __m128 add(__m128 a,__m128 b){return ordered_add_ss(a,b);}
inline __m128 sub(__m128 a,__m128 b){return _mm_sub_ss(a,b);}
struct Trigonometry {
    Word (*spill)(long double,std::uint16_t&);
    long double (*angle)(long double,long double);
    long double (*sine)(long double,std::uint16_t&);
    long double (*cosine)(long double,std::uint16_t&);
};
struct Counts {
    std::uint64_t sources{},reflections{},quads{},vertices{},views{},growth{};
    ~Counts() {
        if(sources || quads)
            std::fprintf(stderr,"Native lens draw: sources=%llu reflections=%llu quads=%llu vertices=%llu views=%llu growth=%llu\n",
                (unsigned long long)sources,(unsigned long long)reflections,(unsigned long long)quads,
                (unsigned long long)vertices,(unsigned long long)views,(unsigned long long)growth);
    }
};
inline Counts* metrics() {
    static const bool enabled=std::getenv("HALO2_NATIVE_LENS_FRAME_STATS")!=nullptr;
    if(!enabled)return nullptr;
    thread_local Counts value;
    return &value;
}

struct Quad {
    Word center,width,height,cosine,sine,color;
};
static_assert(sizeof(Quad)==24);

template<class State,class Children>
class Draw {
    State& s;
    Children& children;
    const Trigonometry trig;
    Counts *const counts;
    decltype(State::gp)& g;
    decltype(State::xmm)& x;
    decltype(State::flags)& flags;
    decltype(State::fp)& fp;
    Word& sp;
    Word read(Word at,unsigned size=4) const {return math::r(s.memory,at,size);}
    Word local(Word offset) const {return read(sp+offset);}
    __m128 real(Word at) const {return scalar(read(at));}
    __m128 number(Word offset) const {return real(sp+offset);}
    void store(Word pc,Word at,Word value,unsigned size=4) {
        math::w(s.memory,s.observe,pc,at,size,value);
    }
    void save(Word pc,Word offset,__m128 value){store(pc,sp+offset,bits(value));}
    void put(Word pc,Word offset,Word value){store(pc,sp+offset,value);}
    void emit(Word pc,Word offset,Word value){store(pc,g[eax]+offset,value);}
    void send(Word pc,Word offset,__m128 value){emit(pc,offset,bits(value));}
    bool positive(Word value) {
        flags.logic(value,4);
        return !flags.zf && flags.sf==flags.of;
    }
    bool above(__m128 l,__m128 r) {
        flags.scalar_compare(l,r,false);
        return !flags.cf && !flags.zf;
    }
    bool test(Word value,Word mask=0xffu){flags.logic(value&mask,1);return !flags.zf;}
    void byte(Word& v,Word lo){v=(v&0xffffff00u)|(lo&255u);}
    void half(Word& v,Word lo){v=(v&0xffff0000u)|(lo&0xffffu);}
    bool different(__m128 l,__m128 r) {
        flags.scalar_compare(l,r,true);
        g[eax]=(g[eax]&0xffff00ffu)|(((flags.bits()|2u)&255u)<<8);
        flags.logic((g[eax]>>8)&0x44,1);
        return flags.pf;
    }
    __m128 clamp(__m128 value,__m128 zero,__m128 one) {
        if(above(zero,value))return zero;
        return above(value,one)?one:value;
    }
    // Copy only committed ordinary fields. No borrow outlives a store,
    // query, driver callback or change of address space.
    template<class T>
    std::optional<T> fields(Word address) const {
        static_assert(std::is_trivially_copyable_v<T>);
        if(const auto bytes=s.memory.try_read_view(address,sizeof(T))) {
            T result;
            std::memcpy(&result,bytes->data(),sizeof(T));
            if(counts)++counts->views;
            return result;
        }
        return std::nullopt;
    }
    template<Word target>
    void call(Word site) {
        s.push(site,site+5u);
        children.template operator()<target>(s,site);
    }
    // A driver refill is the one dynamic route in these two owners.
    // Keep its original site, register argument and post-call reloads.
    bool check_packet(bool reload=true) {
        if(reload)g[esi]=read(0x411568u);
        g[eax]=read(g[esi]);
        flags.minus(g[eax],read(g[esi]+4),4);
        return !flags.cf;
    }
    void grow(Word site,Register argument) {
        g[eax]=read(0x412728u);g[argument]=g[eax];
        g[argument]=flags.right(g[argument],1,4,false);
        s.push(site-1,g[argument]);
        call<0x404bc0>(site);
        if(counts)++counts->growth;
    }
    void publish_packet(Word site,Word bytes) {
        g[eax]=flags.plus(g[eax],bytes,4);
        store(site,g[esi],g[eax]);
    }
    void texcoord(Word site,Word uv,Word publish) {
        emit(site,0,0x4190cu);emit(site+6,4,uv);
        publish_packet(publish,8);
    }
    void reload_rotation() {
        x[3]=number(0x30);x[2]=number(0x28);x[1]=number(0x2c);
        x[0]=number(0x3c);x[4]=number(0x34);
    }
    // 48090 submits four vertices in texture order (1,0), (1,1),
    // (0,1), (0,0). The two diagonals have different SSE roundings.
    void vertices() {
        if(check_packet())grow(0x4813d,ecx);
        if(auto quad=fields<Quad>(sp+0x28)) {
            x[6]=scalar(quad->cosine);x[3]=scalar(quad->width);
            x[2]=scalar(quad->height);x[7]=scalar(quad->sine);
        } else {
            x[6]=number(0x34);x[3]=number(0x2c);x[2]=number(0x30);x[7]=number(0x38);
        }
        x[5]=number(0x18);
        emit(0x48160,0,0x4190c);emit(0x48166,4,1);
        g[eax]=flags.plus(g[eax],8,4);
        x[0]=x[3];x[3]=mul(x[3],x[6]);
        store(0x48177,g[esi],g[eax]);
        const bool first=check_packet();
        x[4]=mul(x[2],x[6]);x[0]=mul(x[0],x[7]);
        save(0x4818f,8,x[3]);
        x[2]=mul(x[2],x[7]);x[1]=x[0];
        x[3]=sub(x[3],x[2]);x[3]=mul(x[3],number(0xc));
        x[1]=add(x[1],x[4]);x[1]=mul(x[1],number(0x10));
        x[6]=x[3];x[6]=add(x[6],number(0x14));x[5]=sub(x[5],x[1]);
        save(0x481bd,0x34,x[4]);save(0x481c3,0x3c,x[0]);save(0x481c9,0x2c,x[1]);
        save(0x481cf,4,x[5]);save(0x481d5,0x28,x[2]);save(0x481db,0x30,x[3]);save(0x481e1,0x38,x[6]);
        if(first) {
            grow(0x481f3,edx);x[6]=number(0x38);x[5]=number(4);reload_rotation();
        }
        send(0x48222,8,x[5]);x[5]=number(0x1c);send(0x4822d,12,x[5]);
        x[5]=number(0x20);emit(0x48238,0,0x101a00);send(0x4823e,4,x[6]);send(0x48243,16,x[5]);
        publish_packet(0x4824b,20);

        if(check_packet()){grow(0x48264,ecx);reload_rotation();}
        x[2]=add(x[2],number(8));x[2]=mul(x[2],number(0xc));
        texcoord(0x48293,0x10001,0x482a3);
        const bool second=check_packet();
        x[0]=sub(x[0],x[4]);x[0]=mul(x[0],number(0x10));
        x[4]=x[0];x[0]=number(0x18);save(0x482c3,0x38,x[2]);
        x[2]=add(x[2],number(0x14));x[0]=sub(x[0],x[4]);
        save(0x482d3,0x34,x[4]);save(0x482d9,0x3c,x[0]);save(0x482df,0x28,x[2]);
        if(second) {
            grow(0x482f1,edx);
            x[2]=number(0x28);x[0]=number(0x3c);x[3]=number(0x30);x[1]=number(0x2c);
        }
        send(0x4830e,8,x[0]);x[0]=number(0x1c);send(0x48319,12,x[0]);
        x[0]=number(0x20);emit(0x48324,0,0x101a00);send(0x4832a,4,x[2]);send(0x4832f,16,x[0]);
        publish_packet(0x48337,20);

        if(check_packet()){grow(0x48350,ecx);x[3]=number(0x30);x[1]=number(0x2c);}
        x[0]=number(0x14);x[1]=add(x[1],number(0x18));
        texcoord(0x4836d,0x10000,0x4837d);
        const bool third=check_packet();
        x[0]=sub(x[0],x[3]);save(0x4838e,0x2c,x[1]);save(0x48394,0x30,x[0]);
        if(third){grow(0x483a6,edx);x[0]=number(0x30);}
        send(0x483b1,4,x[0]);x[0]=number(0x2c);send(0x483bc,8,x[0]);
        x[0]=number(0x1c);send(0x483c7,12,x[0]);x[0]=number(0x20);
        emit(0x483d2,0,0x101a00);send(0x483d8,16,x[0]);publish_packet(0x483e0,20);

        if(check_packet())grow(0x483f9,ecx);
        x[0]=number(0x34);x[0]=add(x[0],number(0x18));
        texcoord(0x4840a,0,0x4841a);
        const bool fourth=check_packet();
        save(0x48427,0x2c,x[0]);x[0]=number(0x14);x[0]=sub(x[0],number(0x38));
        save(0x48439,0x30,x[0]);
        if(fourth)grow(0x4844b,edx);
        x[0]=number(0x30);send(0x48456,4,x[0]);x[0]=number(0x2c);send(0x48461,8,x[0]);
        x[0]=number(0x1c);send(0x4846c,12,x[0]);x[0]=number(0x20);
        emit(0x48477,0,0x101a00);send(0x4847d,16,x[0]);publish_packet(0x48485,20);
        if(counts)counts->vertices+=4;
    }
    void issue_quad() {
        call<0x1cf30>(0x480d7);
        g[esi]=read(0x411568);call<0x40b080>(0x480e2);
        if(check_packet(false))grow(0x480f8,ecx);
        g[edx]=local(0x3c);
        emit(0x48101,0,0x417fc);emit(0x48107,4,7);
        publish_packet(0x48111,8);
        g[eax]=read(g[esi]+8);s.push(0x48116,g[edx]);
        g[eax]=flags.logic(g[eax]|0x800u,4);
        s.push(0x4811c,9);store(0x4811e,g[esi]+8,g[eax]);
        call<0x4054c0>(0x48121);
        vertices();
        call<0x405560>(0x48487);
    }
    // The projection service publishes the definition, origin, direction,
    // time and alignment once. All reflection work consumes that sample.
    void project_source() {
        sp=flags.minus(sp,0x94,4);
        g[eax]=read(0x51df54);
        s.push(0x2e9cb,g[ebp]);
        g[ebp]=flags.logic(~Word{},4);
        flags.logic(g[eax],4);
        s.push(0x2e9d1,g[esi]);s.push(0x2e9d2,g[edi]);
        put(0x2e9d3,0x30,g[ebp]);
        if(!flags.zf && flags.minus(read(g[eax],1),0,1)) {
            x[0]=_mm_cvtsi32_ss(x[0],math::si(read(g[eax]+8)));
            x[0]=mul(x[0],real(g[eax]+4));
            x[6]=_mm_setzero_ps();save(0x2e9eb,0x10,x[0]);
        } else {
            x[6]=_mm_setzero_ps();save(0x2e9f6,0x10,x[6]);
        }
        g[esi]=local(0xa8);
        g[eax]=sp+0x84;s.push(0x2ea0a,g[eax]);
        g[ecx]=sp+0x70;s.push(0x2ea0f,g[ecx]);
        g[edx]=sp+0x30;s.push(0x2ea14,g[edx]);
        g[eax]=sp+0x58;s.push(0x2ea19,g[eax]);
        g[eax]=sp+0x98;g[edi]=sp+0x50;g[edx]=sp+0x40;
        call<0x2e3d0>(0x2ea29);
    }
    void evaluate_distance() {
        x[1]=number(0x44);x[1]=sub(x[1],real(0x4c65c0));
        x[4]=real(0x4c65d0);
        x[2]=number(0x48);x[2]=sub(x[2],real(0x4c65c4));
        x[3]=number(0x4c);x[3]=sub(x[3],real(0x4c65c8));
        save(0x2eafa,0x60,x[5]);save(0x2eb00,0x64,x[5]);save(0x2eb06,0x68,x[5]);
        save(0x2eb0c,0x18,x[5]);
        x[5]=real(0x4c65cc);
        x[0]=mul(x[4],x[2]);x[6]=mul(x[1],x[5]);x[0]=add(x[0],x[6]);
        x[6]=real(0x4c65d4);
        x[7]=mul(x[3],x[6]);x[0]=add(x[0],x[7]);
        x[7]=real(0x46a11c);
        x[4]=mul(sub(mul(x[4],x[0]),x[2]),x[7]);save(0x2eb53,0x7c,x[4]);
        x[4]=real(g[ebx]+0x18);flags.scalar_compare(x[4],real(g[ebx]+0x1c),true);
        x[5]=sub(mul(x[5],x[0]),x[1]);x[6]=sub(mul(x[6],x[0]),x[3]);
        g[eax]=(g[eax]&0xffff00ffu)|(((flags.bits()|2u)&255u)<<8);
        flags.logic((g[eax]>>8)&0x44,1);
        x[5]=mul(x[5],x[7]);x[6]=mul(x[6],x[7]);
        save(0x2eb7e,0x78,x[5]);x[5]=_mm_setzero_ps();save(0x2eb87,0x80,x[6]);
        x[6]=real(0x46a0d0);
        save(0x2eb98,0x1c,x[1]);save(0x2eb9e,0x20,x[2]);save(0x2eba4,0x24,x[3]);save(0x2ebaa,0x84,x[0]);
        if(flags.pf) {
            x[0]=sub(x[0],real(g[ebx]+0x1c));x[4]=sub(x[4],real(g[ebx]+0x1c));
            x[0]=_mm_div_ss(x[0],x[4]);
            const bool negative=above(x[5],x[0]);
            if(negative)x[0]=x[5];
            else if(above(x[0],x[6]))x[0]=x[6];
            x[4]=x[0];save(negative?0x2ebce:0x2ebe1,0x18,x[4]);
        } else x[4]=number(0x18);
    }
    void evaluate_falloff() {
        g[eax]=read(g[esi]+4);
        test(g[eax],2);save(0x2ea8e,0x10,x[5]);
        if(!flags.zf && test(g[eax],1)) {
            g[edx]=read(g[esi]+3,1);
            x[0]=_mm_cvtsi32_ss(x[0],math::si(g[edx]));
            x[0]=mul(x[0],real(0x532098));
            if(above(x[6],x[0]))save(0x2eaaf,0x10,x[6]);
            else {
                const auto full=above(x[0],x[5]);
                save(0x2eaba,0x10,x[5]);
                if(!full)save(0x2eac2,0x10,x[0]);
            }
        }
        evaluate_distance();
        x[0]=real(g[ebx]+8);
        if(different(x[0],real(g[ebx]+12))) {
            x[0]=sub(x[0],real(g[ebx]+12));x[7]=real(g[ebx]+12);
            x[1]=mul(x[1],number(0x50));
            x[4]=_mm_div_ss(x[6],x[0]);x[7]=mul(x[7],x[4]);x[0]=sub(x[5],x[7]);
            x[7]=number(0x54);x[7]=add(mul(x[7],x[2]),x[1]);
            x[1]=number(0x58);x[1]=mul(x[1],x[3]);
            x[7]=mul(add(x[7],x[1]),x[4]);
            x[0]=clamp(sub(x[0],x[7]),x[5],x[6]);
            x[0]=mul(x[0],number(0x18));x[4]=x[0];
        }
        x[0]=clamp(number(0x2c),x[5],x[6]);
        x[1]=number(0x10);
        test(read(g[ebx]+0x48,1),1);
        x[0]=mul(x[0],x[4]);x[1]=mul(x[1],x[0]);x[0]=mul(x[0],number(0x40));
        save(0x2ec8f,0x74,x[1]);save(0x2ec95,0x18,x[0]);
    }
    long double extended(Word at) const {return math::ext(math::f(read(at)));}
    void spill(Word site,Word offset) {
        put(site,offset,trig.spill(fp.st(0),fp.status));
        fp.pop();
    }
    void sum_pair(){fp.st(1)=math::add(fp.st(1),fp.st(0));fp.pop();}
    void random_phase() {
        g[eax]=sp+0x28;s.push(0x2eca1,g[eax]);
        g[esi]=flags.right(g[esi],5,4,false);g[edi]=4;
        g[eax]=sp+0x30;
        put(0x2ecae,0x30,g[esi]);put(0x2ecb2,0x2c,g[ebp]);
        call<0x166a80>(0x2ecb6);
        g[eax]=local(0x28);
        g[ecx]=flags.logic(g[eax]&255u,4);
        put(0x2ecc9,0x3c,g[ecx]);
        fp.push(static_cast<long double>(math::si(local(0x3c))));
        fp.st(0)=math::mul(fp.st(0),extended(0x46a4d4));
        g[eax]=flags.right(g[eax],8,4,false);g[eax]=flags.logic(g[eax]&255u,4);
        fp.st(0)=math::add(fp.st(0),extended(sp+0x14));
        put(0x2eced,0x3c,g[eax]);
        fp.push(static_cast<long double>(math::si(local(0x3c))));
        sum_pair();spill(0x2ecff,0x14);
    }
    void camera_dot(Word axis,bool first) {
        fp.push(extended(axis+4));
        fp.st(0)=math::mul(fp.st(0),extended(sp+0x20));
        if(first)save(0x2ed5b,0x38,x[0]);
        fp.push(extended(sp+0x1c));
        fp.st(0)=math::mul(fp.st(0),extended(axis));sum_pair();
        fp.push(extended(sp+0x24));
        fp.st(0)=math::mul(fp.st(0),extended(axis+8));sum_pair();
    }
    void sample_curves() {
        g[edx]=read(g[ebx]+0x30);s.push(0x2ed3a,g[edx]);
        g[edx]=Word(std::int32_t(std::int16_t(read(g[ebx]+0x2c,2))));
        g[eax]=sp+0x54;g[ecx]=sp+0x48;
        call<0x2f2b0>(0x2ed47);
        g[eax]=read(g[ebx]+0x54);
        const bool color=positive(g[eax]);
        camera_dot(0x4c666c,true);camera_dot(0x4c6678,false);
        fp.st(1)=trig.angle(fp.st(1),fp.st(0));fp.pop();spill(0x2ed9d,0x3c);
        if(color) {
            g[edi]=read(g[ebx]+0x58);
            s.push(0x2eda6,0);s.push(0x2eda8,g[ebp]);
            call<0x13de70>(0x2eda9);
            s.push(0x2edae,g[ecx]);g[esi]=sp+0x20;g[ecx]=g[edi];
            save(0x2edb5,0,x[0]);call<0x13e960>(0x2edba);
            x[0]=number(0x1c);save(0x2edc5,0x60,x[0]);
            x[0]=number(0x20);save(0x2edd1,0x64,x[0]);
            x[0]=number(0x24);save(0x2eddd,0x68,x[0]);
        }
        g[eax]=read(g[ebx]+0x5c);
        if(positive(g[eax])) {
            g[eax]=read(g[ebx]+0x60);
            s.push(0x2eded,0);s.push(0x2edef,g[ebp]);
            call<0x13e670>(0x2edf0);
            x[0]=mul(x[0],real(0x46a2ec));x[0]=add(x[0],number(0x38));save(0x2ee03,0x38,x[0]);
        }
    }
    struct Reflection {
        std::uint16_t flags,padding,bitmap,reserved;
        Word offset,rotation,radius_min,radius_max,alpha_min,alpha_max,blend;
        std::array<Word,3> tint;
    };
    static_assert(sizeof(Reflection)==0x30 && offsetof(Reflection,tint)==0x24);
    bool visible_reflection() {
        g[eax]=read(g[ebx]+0x44);x[2]=number(0x70);
        x[6]=_mm_setzero_ps();x[5]=real(0x46a0d0);
        g[edi]=flags.shift(g[edi]*3u,4,4);
        const Word base=g[edi]+g[eax];
        const auto spec=fields<Reflection>(base);
        const auto alpha_low=[&]{return spec?scalar(spec->alpha_min):real(base+0x18);};
        const auto alpha_high=[&]{return spec?scalar(spec->alpha_max):real(base+0x1c);};
        x[0]=alpha_high();x[0]=sub(x[0],alpha_low());
        g[edi]=flags.plus(g[edi],g[eax],4);
        x[0]=mul(x[0],x[2]);x[0]=add(x[0],alpha_low());
        if(spec)x[0]=clamp(x[0],x[6],x[5]);
        else {
            // An adapter can change values between reads. Keep the three
            // separate evaluations on this path, including fault points.
            const auto sample=[&] {
                x[0]=alpha_high();x[0]=sub(x[0],alpha_low());
                x[0]=mul(x[0],x[2]);x[0]=add(x[0],alpha_low());
            };
            if(above(x[6],x[0]))x[0]=x[6];
            else {sample();if(above(x[0],x[5]))x[0]=x[5];else sample();}
        }
        const auto low=[&]{return spec?scalar(spec->radius_min):real(base+0x10);};
        x[1]=spec?scalar(spec->radius_max):real(base+0x14);
        x[1]=sub(x[1],low());
        half(g[eax],spec?spec->flags:read(base,2));
        const auto independent=test(g[eax],0x20);
        x[1]=mul(x[1],x[2]);x[1]=add(x[1],low());x[1]=mul(x[1],number(0x88));
        save(0x2eeac,0x14,x[1]);
        x[0]=mul(x[0],number(independent?0x74:0x18));
        const bool illuminated=above(x[0],x[6]);
        save(0x2eec5,0x6c,x[0]);
        return illuminated && above(x[1],x[6]);
    }
    void color_and_size() {
        g[ecx]=local(0x60);g[edx]=local(0x64);
        x[4]=real(g[edi]+12);x[4]=mul(x[4],real(0x46a164));
        put(0x2eeef,0x1c,g[ecx]);g[ecx]=local(0x68);put(0x2eef7,0x24,g[ecx]);
        g[ecx]=local(0x30);
        flags.logic(g[ecx],4);
        put(0x2ef01,0x20,g[edx]);save(0x2ef05,0x50,x[5]);save(0x2ef0b,0x54,x[5]);
        save(0x2ef11,0x10,x[4]);
        if(flags.zf) {
            x[0]=real(g[ebx]+0x34);x[4]=add(x[4],number(0x38));
            save(0x2ef24,0x50,x[0]);x[0]=real(g[ebx]+0x38);
            save(0x2ef2f,0x54,x[0]);save(0x2ef35,0x10,x[4]);
        }
        const bool fixed_tint=test(g[eax],0x10);
        if(auto tint=fields<std::array<Word,3>>(g[edi]+0x24)) {
            x[0]=scalar((*tint)[0]);x[2]=scalar((*tint)[1]);x[3]=scalar((*tint)[2]);
        } else {
            x[0]=real(g[edi]+0x24);x[2]=real(g[edi]+0x28);x[3]=real(g[edi]+0x2c);
        }
        x[0]=mul(x[0],number(0x1c));x[2]=mul(x[2],number(0x20));x[3]=mul(x[3],number(0x24));
        save(0x2ef5e,0x1c,x[0]);save(0x2ef64,0x20,x[2]);save(0x2ef6a,0x24,x[3]);
        if(!fixed_tint) {
            x[7]=mul(number(0x8c),x[0]);x[0]=mul(number(0x90),x[2]);save(0x2ef8c,0x20,x[0]);
            x[0]=mul(number(0x94),x[3]);save(0x2ef9f,0x1c,x[7]);save(0x2efa5,0x24,x[0]);
        }
        if(test(g[eax],1)){x[4]=add(x[4],number(0x3c));save(0x2efb5,0x10,x[4]);}
        if(test(g[eax],4)) {
            x[0]=add(number(0x40),x[5]);x[0]=mul(x[0],real(0x46a0cc));
            x[0]=mul(clamp(x[0],x[6],x[5]),x[1]);
            save(0x2efe7,0x14,x[0]);x[1]=x[0];
        }
        if(test(g[eax],2)){x[1]=mul(x[1],number(0x84));save(0x2effd,0x14,x[1]);}
    }
    bool select_bitmap() {
        x[0]=real(g[edi]+8);half(g[ecx],read(g[edi]+4,2));g[eax]=read(g[ebx]+0x24);
        x[1]=x[0];x[1]=mul(x[1],number(0x78));x[1]=add(x[1],number(0x44));
        save(0x2f01e,0x98,x[1]);
        x[1]=mul(number(0x7c),x[0]);x[1]=add(x[1],number(0x48));save(0x2f037,0x9c,x[1]);
        x[1]=mul(number(0x80),x[0]);x[1]=add(x[1],number(0x4c));
        g[ebp]=flags.logic(0,4);s.push(0x2f055,g[ebp]);g[esi]=flags.logic(0,4);
        save(0x2f058,0xa4,x[1]);
        call<0x47fc0>(0x2f061);
        return !test(g[eax]);
    }
    void update_blend() {
        const bool alternate=test(read(g[edi],1),8);
        byte(g[eax],read(0x4ce1e0,1));
        if(test(g[eax])==alternate)return;
        if(alternate) {
            s.push(0x2f080,2);store(0x2f082,0x4c4c58,2);call<0x3ff5d0>(0x2f08c);
            store(0x2f091,0x4ce1e0,1,1);
            return;
        }
        g[esi]=read(0x411568);store(0x2f0ab,0x4c4c58,g[ebp]);
        if(check_packet(false))grow(0x2f0c2,edx);
        emit(0x2f0c7,0,0x4030c);emit(0x2f0cd,4,g[ebp]);g[ecx]=read(0x4116c0);
        emit(0x2f0d6,8,0x41d78);emit(0x2f0dd,12,g[ecx]);publish_packet(0x2f0e3,16);
        g[eax]=read(0x4117b4);flags.minus(g[eax],2,4);store(0x2f0ed,0x4117b4,g[ebp]);
        if(flags.zf) {
            call<0x400920>(0x2f0f5);call<0x401020>(0x2f0fa);
            if(check_packet(false))grow(0x2f110,ecx);
            s.push(0x2f115,g[esi]);g[edx]=g[eax];
            call<0x400470>(0x2f118);call<0x400270>(0x2f11d);
            store(0x2f122,g[esi],g[eax]);
        }
        store(0x2f124,0x4ce1e0,0,1);
    }
    void rotation(bool sine) {
        if(!different(x[0],x[1])) {
            if(sine)save(0x2f1ad,0x5c,x[1]);
            else save(0x2f1c8,0x2c,x[2]);
            return;
        }
        fp.push(extended(sp+0x10));
        std::uint16_t status{};
        fp.st(0)=(sine?trig.sine:trig.cosine)(fp.st(0),status);
        fp.status=(fp.status&~0x600u)|(status&0x600u);
        if(sine)spill(0x2f1bb,0x5c);
        else spill(0x2f1d6,0x2c);
    }
    void submit() {
        x[2]=real(0x46a0d0);x[1]=_mm_setzero_ps();x[0]=x[2];
        x[0]=sub(x[0],real(g[edi]+0x20));
        if(above(x[1],x[0]))save(0x2f143,0x28,x[1]);
        else {
            const auto full=above(x[0],x[2]);
            save(0x2f14e,0x28,x[2]);if(!full)save(0x2f156,0x28,x[0]);
        }
        if(check_packet()) {
            grow(0x2f173,edx);x[1]=_mm_setzero_ps();x[2]=real(0x46a0d0);
        }
        x[0]=number(0x28);send(0x2f189,4,x[0]);
        x[0]=number(0x10);emit(0x2f194,0,0x818c0);send(0x2f19a,8,x[1]);
        g[eax]=flags.plus(g[eax],12,4);flags.scalar_compare(x[0],x[1],true);
        store(0x2f1a5,g[esi],g[eax]);
        rotation(true);rotation(false);
        g[ecx]=local(0x6c);g[eax]=sp+0x1c;
        s.push(0x2f1e2,g[eax]);s.push(0x2f1e3,g[ecx]);
        call<0x134a50>(0x2f1e4);
        g[edx]=local(0x64);x[1]=number(0x1c);x[0]=number(0x5c);
        sp=flags.plus(sp,8,4);
        s.push(0x2f1fc,g[eax]);g[eax]=local(0x30);
        s.push(0x2f201,g[edx]);s.push(0x2f202,g[eax]);
        sp=flags.minus(sp,8,4);
        x[0]=mul(x[0],x[1]);save(0x2f20a,4,x[0]);
        x[0]=mul(number(0x64),x[1]);g[ecx]=sp+0xac;
        save(0x2f221,0,x[0]);s.push(0x2f226,g[ecx]);s.push(0x2f227,0x2f22c);
        quad();
    }
    void reflections() {
        g[eax]=read(g[ebx]+0x40);g[edi]=flags.logic(0,4);
        const auto any=positive(g[eax]);
        put(0x2ee10,0x30,g[edi]);
        if(!any)return;
        for(;;) {
            if(counts)++counts->reflections;
            if(visible_reflection()) {
                color_and_size();
                if(select_bitmap()){update_blend();submit();}
            }
            g[eax]=local(0x30);g[ecx]=read(g[ebx]+0x40);
            g[eax]=flags.increment(g[eax],4,false);flags.minus(g[eax],g[ecx],4);
            put(0x2f236,0x30,g[eax]);
            if(flags.sf==flags.of)break;
            g[edi]=local(0x30);
        }
    }
    bool remember_source() {
        if(!test(read(g[ebx]+0x28,1),1))return false;
        g[ecx]=read(0x4ce224);flags.minus(g[ecx],4,4);
        if(!flags.cf) {
            byte(g[eax],read(0x56e196,1));
            if(!test(g[eax]))store(0x2f297,0x56e196,1,1);
            return false;
        }
        g[edx]=local(0x34);g[eax]=flags.shift(g[ecx],4,4);
        g[eax]=flags.plus(g[eax],0x4ce1e4,4);g[ecx]=flags.increment(g[ecx],4,false);
        store(0x2f260,0x4ce224,g[ecx]);g[ecx]=local(0x44);
        emit(0x2f26a,0,g[edx]);g[edx]=local(0x48);
        g[eax]=flags.plus(g[eax],4,4);emit(0x2f273,0,g[ecx]);g[ecx]=local(0x4c);
        g[ebx]=s.pop();g[edi]=s.pop();emit(0x2f27b,4,g[edx]);
        g[esi]=s.pop();emit(0x2f27e,8,g[ecx]);
        return true;
    }
    bool process_definition() {
        g[eax]=read(g[ebx]+0x40);
        if(!positive(g[eax]))return false;
        const bool ignore_occlusion=test(read(g[ebx]+0x28,1),2);
        x[5]=real(0x46a0d0);g[esi]=local(0xa8);save(0x2ea6b,0x40,x[5]);
        if(!ignore_occlusion) {
            s.push(0x2ea73,0);call<0x20d60>(0x2ea75);
            const auto visible=above(x[0],x[6]);save(0x2ea7d,0x40,x[0]);
            if(!visible)return false;
        }
        evaluate_falloff();
        if(flags.zf)random_phase();
        g[eax]=read(g[ebx]+0x4c);
        const bool animated=positive(g[eax]);g[ebp]=local(0x14);
        if(animated) {
            g[eax]=read(g[ebx]+0x50);s.push(0x2ed11,0);s.push(0x2ed13,g[ebp]);
            call<0x13e670>(0x2ed14);
            x[0]=mul(x[0],number(0x18));x[5]=_mm_setzero_ps();save(0x2ed22,0x18,x[0]);
        }
        x[0]=number(0x18);
        if(above(x[0],x[5])){sample_curves();reflections();}
        return remember_source();
    }
public:
    Draw(State& state,Children& child,Trigonometry functions,Counts* stats)
        :s(state),children(child),trig(functions),counts(stats),g(s.gp),x(s.xmm),flags(s.flags),fp(s.fp),sp(g[esp]){}
    void quad() {
        if(counts)++counts->quads;
        const auto input=fields<Quad>(sp+4);
        x[0]=_mm_setzero_ps();x[1]=input?scalar(input->width):number(8);
        sp=flags.minus(sp,0x20,4);
        if(above(x[1],x[0])) {
            x[1]=input?scalar(input->height):number(0x2c);
            if(above(x[1],x[0])) {
                x[7]=real(0x46a0d0);
                s.push(0x480bc,g[esi]);
                g[eax]=sp+0xc;s.push(0x480c1,g[eax]);
                g[eax]=local(0x2c);g[esi]=sp+0x18;
                call<0x48af0>(0x480ca);
                if(test(g[eax]))issue_quad();
                g[esi]=s.pop();
            }
        }
        sp=flags.plus(sp,0x20,4);s.pop();sp+=24;
    }
    void source() {
        if(counts)++counts->sources;
        project_source();
        bool restored=false;
        g[eax]=local(0x30);flags.minus(g[eax],g[ebp],4);
        if(!flags.zf) {
            g[ecx]=read(0x4f0414);
            g[eax]=flags.logic(g[eax]&0xffff,4);g[eax]=flags.shift(g[eax],4,4);
            s.push(0x2ea48,g[ebx]);g[ebx]=read(8+g[eax]+g[ecx]);
            restored=process_definition();
            if(!restored)g[ebx]=s.pop();
        }
        if(!restored){g[edi]=s.pop();g[esi]=s.pop();}
        g[eax]=flags.logic(0,4);g[ebp]=s.pop();
        sp=flags.plus(sp,0x94,4);s.pop();sp+=8;
    }
};

template<Word entry,class State,class Children>
bool run(State& state,Children children,Trigonometry functions) {
    if(!Binding::owns(state.memory) || state.services.instruction || state.observe ||
       state.image!=SourcePhysicsContactImage::TitleUpdate15 || state.active_mmx ||
       std::endian::native!=std::endian::little)return false;
    Draw draw(state,children,functions,metrics());
    if constexpr(entry==0x48090u)draw.quad();
    else {static_assert(entry==0x2e9c0u);draw.source();}
    return true;
}
}
