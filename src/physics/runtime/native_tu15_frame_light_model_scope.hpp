#pragma once
#include "physics/runtime/native_tu15_frame_light_model.hpp"
#include "physics/runtime/native_tu15_frame_object_updates_scope.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"

namespace halo2::native_frame_light_model {
using Owner=native_frame_tick::Owner;
using Services=SourcePhysicsWorldRuntimeServices;
using native_frame_inputs::Bytes;
using native_frame_inputs::load;
using native_frame_object_updates::Fields;
using native_frame_object_updates::Objects;
using native_frame_gather::Product;
using native_frame_gather::Range;
using native_frame_gather::Window;
namespace basis=native_basis_matrix::basis_matrix;

enum class Result { completed, inputs, writes };
struct Counts {
    unsigned long long calls{},direct{},parented{},policy{},inputs{},writes{},stores{};
    ~Counts() {
        if(calls)std::fprintf(stderr,"Native light model view: calls=%llu direct=%llu parented=%llu "
                              "policy=%llu inputs=%llu writes=%llu stores=%llu\n",
                              calls,direct,parented,policy,inputs,writes,stores);
    }
};
inline Counts *counts() {
    static const bool enabled=std::getenv("HALO2_NATIVE_FRAME_TICK_STATS")!=nullptr;
    if(!enabled)return nullptr;
    thread_local Counts tally;
    return &tally;
}
inline bool reference() {
    static const bool disabled=[] {
        for(const auto *key:{"HALO2_REFERENCE_FRAME_LIGHT_MODEL","HALO2_REFERENCE_WRITE_DISPATCH",
                "HALO2_REFERENCE_OBJECT_LIGHTS","HALO2_VERIFY_OBJECT_LIGHTS",
                "HALO2_REFERENCE_OBJECT_MODEL_VIEW","HALO2_VERIFY_OBJECT_MODEL_VIEW",
                "HALO2_REFERENCE_OBJECT_FRAME","HALO2_VERIFY_OBJECT_FRAME",
                "HALO2_CENSUS_NATIVE_BRIDGES","HALO2_LIVE_DISPATCH_STATS"})
            if(const auto *p=std::getenv(key);p && *p)return true;
        return native_frame_object_updates::reference_frame() || native_motion_transfer::reference();
    }();
    return disabled;
}

using native_frame_object_updates::SavedBasis;

// 212C70 and BC190 use the same object header. Recheck it once after
// 118222's return store. Keep no field or cursor across an observable
// call. A missing model, interrupted lookup or alias is the old path.
inline Result deliver(const Owner &owner,State &s,Word handle,Word object,Counts *stats=nullptr) {
    const auto &g=s.gp;
    const Word sp=g[4],view=g[6];
    if(owner.cursor!=0x118222 || &s.memory!=&owner.bank || g[0]!=handle || g[5]!=object ||
       (sp&3u) || sp<60 || sp-60<owner.low || std::uint64_t(sp)+100>owner.high || view!=sp+16)
        return Result::inputs;
    const auto memory=owner.bank.try_write_extent(sp-60,160);
    if(!memory || load<Word>(*memory,60)!=0x118227)return Result::inputs;
    Fields fields{owner.bank,std::as_bytes(std::span(&owner.cursor,1)),*memory};
    Objects objects;
    if(native_frame_gather::overlaps(fields.stack,fields.cursor) ||
       !objects.lookup(fields,handle) || objects.object!=object)return Result::inputs;
    const auto address=std::uint64_t(object);
    const auto body=fields.get(address,0x11c);
    const auto tags=fields.get(0x4f0414,4);
    const auto one=fields.get(0x46a0d0,4);
    if(body.empty() || tags.empty() || one.empty())return Result::inputs;
    const auto instances=std::uint64_t(load<Word>(tags));
    const auto locate=[&](Word tag,Word &at) {
        if(tag==~0u)return false;
        const auto slot=fields.get(instances+16u*(tag&0xffffu)+8u,4);
        if(slot.empty())return false;
        at=load<Word>(slot);
        return true;
    };
    Word definition,model,render;
    if(!locate(load<Word>(body),definition))return Result::inputs;
    const auto model_field=fields.get(std::uint64_t(definition)+0x38,4);
    if(model_field.empty())return Result::inputs;
    const Word model_handle=load<Word>(model_field);
    if(!locate(model_handle,model))return Result::inputs;
    const auto render_field=fields.get(std::uint64_t(model)+0x24,4);
    if(render_field.empty())return Result::inputs;
    const Word render_handle=load<Word>(render_field);
    if(!locate(render_handle,render))return Result::inputs;

    const Word parent=load<Word>(body,0x14);
    Bytes left;
    if(parent!=~0u) {
        const auto row=fields.get(std::uint64_t(objects.rows)+12u*(parent&0xffffu)+8,4);
        if(row.empty())return Result::inputs;
        const auto other=std::int64_t(load<Word>(row));
        const auto start=fields.get(other+0x116,2);
        if(start.empty())return Result::inputs;
        const auto base=other+52*load<std::int8_t>(body,0x18);
        const auto node=base+load<std::int16_t>(start);
        if(base<0 || base>~0u || node<0 || node>~0u)return Result::inputs;
        left=fields.get(node,52);
        if(left.empty())return Result::inputs;
    }
    const std::array outputs{Range{sp-60,60},Range{view,84}};
    if(!owner.receipts || !owner.unwatched)return Result::writes;
    for(const auto &[at,n]:outputs)
        if(!owner.unwatched(owner.receipts,at,n))return Result::writes;
    Window window(owner.bank,outputs,owner.serial,std::array{owner.receipts},Window::PinPhysicalPages{});
    if(!window)return Result::writes;

    Product out{window};
    const Word nodes=object+Word(load<std::int16_t>(body,0x116));
    const Word markers=object+Word(load<std::int16_t>(body,0x11a));
    const Word frame=view+8;
    // Keep the 212C70 saves, the two data words, the partial view and
    // the exact argument and return words at the inner BC190 call.
    out.word(sp-12,g[3]);
    out.word(sp-16,g[7]);
    out.word(sp-8,definition);
    out.word(sp-20,g[5]);
    out.word(sp-4,render);
    out.word(view,handle);
    out.word(sp-24,frame);
    out.word(view+4,load<Word>(body,0xb4));
    out.word(sp-28,0x212cfd);
    out.word(sp-32,nodes);
    out.word(sp-36,model);
    out.word(sp-40,view);
    out.word(sp-44,markers);
    out.word(sp-48,0xbc1bd);
    SavedBasis axes{{out,s,body.subspan(0x64,36),load<Word>(one)},sp-48,frame,objects.table,object};
    basis::compose(axes,axes,12,24,0,frame);
    if(parent!=~0u) {
        out.word(sp-48,frame);
        out.word(sp-52,0xbc1ee);
        native_tu15_leaves::compose_transform(out,s.xmm,left.data(),memory->data()+84,frame);
        if(stats)++stats->parented;
    }
    out.word(view+0x3c,model_handle);
    out.word(view+0x44,model);
    out.word(view+0x4c,markers);
    out.word(view+0x48,render);
    out.word(view+0x50,nodes);
    out.word(view+0x40,render_handle);
    // ADD ESP,8 sets the final flags. MOV AL,1 retains the render
    // address in the upper bytes. 118227 tests just AL.
    s.gp[0]=(render&~255u)|1u;
    s.gp[1]=model_handle;
    s.gp[2]=render_handle;
    s.flags.plus(sp-8,8,4);
    s.gp[4]=sp+4;
    s.fp.status=s.fp.word();
    owner.cursor=0x212d25;
    if(stats){++stats->direct;stats->stores+=window.writes();}
    return Result::completed;
}

template<class World> class Scope {
    const Owner owner_;
    const Services &services_;
    const World &world_;
    const Provider *previous_=Provider::current;
    const Provider current_{this,[](const void *p,State &s,Word *cursor,Word handle,Word object) {
        return static_cast<const Scope*>(p)->invoke(s,cursor,handle,object);
    }};
    bool invoke(State &s,Word *cursor,Word handle,Word object) const {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        auto *stats=counts();
        if(stats)++stats->calls;
        if(!native_motion_transfer::admit(world_,owner_,services_,s,cursor) ||
           s.fp.top>7 || (s.other_flags&0x8d5u)) {
            if(stats)++stats->policy;
            return false;
        }
        const auto result=deliver(owner_,s,handle,object,stats);
        if(stats && result!=Result::completed)++(result==Result::inputs?stats->inputs:stats->writes);
        return result==Result::completed;
#else
        return false;
#endif
    }
public:
    Scope(const Owner &owner,const Services &services,const World &world,SourcePhysicsFactoryFloatingPoint fp)
        :owner_(owner),services_(services),world_(world) {
        Provider::current=!reference() && (fp.x87_control_word&63u)==63u &&
            (fp.mxcsr&0xffff1f80u)==0x1f80u ? &current_ : nullptr;
    }
    Scope(const Scope&)=delete;
    Scope& operator=(const Scope&)=delete;
    ~Scope(){Provider::current=previous_;}
};
} // namespace halo2::native_frame_light_model
