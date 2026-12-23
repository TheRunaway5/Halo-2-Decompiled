#pragma once

#include "physics/runtime/native_tu15_move_queries.hpp"
#include "rendering/native_tu15_display_cache.hpp"
#include <cstddef>

namespace halo2::native_display_resources {
using Word=std::uint32_t;
using enum native_object_tick_detail::boundary::Register;
using native_move_queries::Fields;
namespace tick=native_object_tick_detail;

constexpr Word none=~Word{};
constexpr Word next_pressure_check=0x4f2d50u, frame_requests=0x4f2d54u;
constexpr Word geometry_queue=0x4f2d60u, geometry_manager=0x4f2d6cu;
constexpr Word immediate_count=0x4f2d70u, immediate_enabled=0x4f2968u;
constexpr Word next_full_warning=0x56e1f8u;
struct Header {
    Word reserved[2];
    std::int32_t count,offset;
    std::byte padding[14];
    std::uint8_t resident,flags;
    Word resource;
};
static_assert(offsetof(Header,count)==8 && offsetof(Header,offset)==12 &&
              offsetof(Header,resident)==0x1e && offsetof(Header,resource)==0x20 && sizeof(Header)==36);

template<Word Entry,class State>
bool admitted(const State& s,Word*& cursor) {
    static_assert(Entry==0x12f110u || Entry==0x1307c0u);
    constexpr Word end=Entry==0x12f110u?0x12f14au:0x13088bu;
    cursor=nullptr;
    if(s.active_mmx || s.image!=SourcePhysicsContactImage::TitleUpdate15 ||
       std::endian::native!=std::endian::little)return false;
    if(!s.services.instruction)return !s.observe;
    if(!s.instruction_cursor)return native_census_detail::uncursored(s,Entry,end);
    const auto* policy=s.live_instruction_cursor();
    return policy && State::has_literal_service_sites(*policy) && tick::admitted(s,Entry,end,cursor,false);
}

template<Word Entry,class State>
class Frame final : public native_move_queries::Frame<State> {
    using Base=native_move_queries::Frame<State>;
    using Base::s;
    using Base::gp;
    using Base::flags;
    using Base::cursor;
    using Base::read;
    using Base::store;
    using Base::push;
    using Base::pop;

    // Invoke a statically bound TU1.5 child. When that child starts a
    // trace, hand its result to the exact next instruction, once only.
    template<class Task> bool invoke(Word site,Word target,Task task) {
        push(site,site+5u);
        this->enter(target,task);
        return admitted<Entry>(s,cursor);
    }

    Word finish(Word result_pc,Word pop_pc,Word ret_pc) {
        const Fields stack{s.memory,gp[esp],8};
        s.set(eax,this->template field<1>(result_pc,stack,3u),1,0);
        gp[ecx]=pop(pop_pc,stack);
        pop(ret_pc,stack);
        return 0;
    }
public:
    Frame(State& state,Word* position):Base(state,position,nullptr){}

    // 12F110. Display and command preparation each own a private texture
    // partition. Keep the two clock reads distinct, including at wrap.
    template<class Callbacks,class Cleanup,class Stamp,class Clock,class Pressure>
    Word maintain(Callbacks callbacks,Cleanup cleanup,Stamp stamp,Clock clock,Pressure pressure) {
        if(!invoke(0x12f110,0x12ef10,callbacks))return 0x12f115;
        const auto* cache=native_display_cache::Services::current;
        if((!cache || !cache->cleanup(cache->owner,s)) &&
           !invoke(0x12f115,0x12ef60,cleanup))return 0x12f11a;
        if(!invoke(0x12f11a,0x12f0c0,stamp))return 0x12f11f;
        if(!invoke(0x12f11f,0x33b590,clock))return 0x12f124;
        flags.minus(gp[eax],read(0x12f124,next_pressure_check),4);
        if(!flags.cf && !flags.zf) {
            if(!invoke(0x12f12c,0x33b590,clock))return 0x12f131;
            gp[eax]=flags.plus(gp[eax],200u,4);
            store(0x12f136,next_pressure_check,gp[eax]);
            if((!cache || !cache->pressure(cache->owner,s)) &&
               !invoke(0x12f13b,0x12edf0,pressure))return 0x12f140;
        }
        store(0x12f140,frame_requests,0u);
        pop(0x12f14a,Fields{s.memory,gp[esp],4});
        return 0;
    }

    // 1307C0. The caller's Prediction scope stays live through a resumed
    // child. A header view never supplies a field after a write or child.
    template<class Request,class Allocate,class Clock>
    Word predict(Request request,Allocate allocate,Clock clock) {
        push(0x1307c0,gp[ecx]);
        gp[ecx]=flags.logic(0u,4);
        flags.minus(gp[esi],0,4);
        store(0x1307c5,gp[esp]+3u,0u,1);
        if(flags.zf)return finish(0x130886,0x13088a,0x13088b);
        const auto header=gp[esi];
        bool resident=false;
        {
            const Fields row{s.memory,header,sizeof(Header)};
            flags.minus(this->field(0x1307cf,row,offsetof(Header,count)),0,4);
            if(flags.zf || flags.sf!=flags.of)return finish(0x130886,0x13088a,0x13088b);
            flags.minus(this->field(0x1307d8,row,offsetof(Header,offset)),0,4);
            if(flags.sf!=flags.of)return finish(0x130886,0x13088a,0x13088b);
            flags.minus(this->template field<1>(0x1307e1,row,offsetof(Header,resident)),0,1);
            resident=!flags.zf;
            if(resident)gp[eax]=this->field(0x1307e6,row,offsetof(Header,resource));
        }
        if(resident) {
            flags.minus(gp[eax],none,4);
            if(flags.zf) {
                store(0x130813,header+offsetof(Header,resident),0u,1);
                return finish(0x130816,0x13081a,0x13081b);
            }
            gp[eax]=flags.logic(gp[eax]&0xffffu,4);
            gp[ecx]=gp[eax]*3u;
            gp[eax]=read(0x1307f6,geometry_manager);
            {
                const Fields manager{s.memory,gp[eax],0x68};
                gp[edx]=this->field(0x1307fb,manager,0x64);
                gp[eax]=this->field(0x1307fe,manager,0x38);
            }
            gp[edx]=read(0x130801,gp[edx]+0x44u);
            store(0x130804,gp[esp]+3u,1u,1);
            store(0x130809,gp[edx]+0x14u+gp[ecx]*8u,gp[eax]);
            return finish(0x13080d,0x130811,0x130812);
        }
        flags.minus(read(0x13081c,immediate_count),0,4);
        if(!flags.zf && flags.sf==flags.of) {
            flags.minus(read(0x130824,immediate_enabled,1),0,1);
            if(!flags.zf) {
                gp[eax]=3u;gp[ecx]=header;
                if(!invoke(0x130833,0x130980,request))return 0x130838;
                return finish(0x130838,0x13083c,0x13083d);
            }
        }
        flags.logic(read(0x13083e,header+offsetof(Header,flags),1)&4u,1);
        if(flags.zf) {
            gp[edx]=read(0x130844,geometry_queue);
            if(!invoke(0x13084a,0x16e6a0,allocate))return 0x13084f;
            flags.minus(gp[eax],none,4);
            if(!flags.zf) {
                gp[ecx]=read(0x130854,gp[edx]+0x44u);
                gp[eax]=flags.logic(gp[eax]&0xffffu,4);
                store(0x13085c,gp[ecx]+4u+gp[eax]*8u,gp[esi]);
                const auto at=gp[esi]+Word(offsetof(Header,flags));
                store(0x130860,at,flags.logic(read(0x130860,at,1)|4u,1),1);
                return finish(0x130864,0x130868,0x130869);
            }
            if(!invoke(0x13086a,0x33b590,clock))return 0x13086f;
            flags.minus(gp[eax],read(0x13086f,next_full_warning),4);
            if(!flags.cf && !flags.zf) {
                if(!invoke(0x130877,0x33b590,clock))return 0x13087c;
                gp[eax]=flags.plus(gp[eax],30000u,4);
                store(0x130881,next_full_warning,gp[eax]);
            }
        }
        return finish(0x130886,0x13088a,0x13088b);
    }
};

template<Word Entry,class State,class... Tasks>
Word run(State& s,Tasks... tasks) {
    static const bool reference=native_small_queries_detail::flag("HALO2_REFERENCE_DISPLAY_RESOURCES");
    Word* cursor{};
    if(reference || !admitted<Entry>(s,cursor))return none;
    Frame<Entry,State> frame(s,cursor);
    if constexpr(Entry==0x12f110u)return frame.maintain(tasks...);
    else return frame.predict(tasks...);
}
} // namespace halo2::native_display_resources
