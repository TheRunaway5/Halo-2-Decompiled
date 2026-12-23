#pragma once
#include "physics/runtime/native_crt_ftol2.hpp"
#include "physics/runtime/native_tu15_frame_inputs.hpp"
#include "rendering/native_tu15_model_unit_push.hpp"
#include "rendering/native_tu15_object_fade_systems.hpp"
#include <cstdio>
#include <thread>

namespace halo2::native_model_unit_push {
// The model and shadow roots both finish 4BAE0 with a single
// callback-free block after the last parent lookup. The two nested
// _ftol2 frames deliberately overlap. All argument reads and each write
// including the first result byte are issued in the original order.
struct FadeWords {
    using Word=std::uint32_t;
    using View=native_frame_inputs::Bytes;
    Word base;
    View frame;
    SourceRuntimeNativeWriteWindow& output;
    Word& cursor;
    void at(Word pc) {cursor=pc;}
    template<class T=Word> T read(Word p) const {
        return native_frame_inputs::load<T>(frame,p-base);
    }
    void write(Word address,unsigned width,std::uint64_t value) noexcept {
        if(!output.store(address,std::as_bytes(std::span(&value,1)).first(width)))
            std::terminate();
    }
    struct Counts {
        const char* name;
        unsigned long long calls{},direct{},stores{};
        ~Counts() {
            if(calls)std::fprintf(stderr,"Fade conversion %s: calls=%llu direct=%llu declined=%llu conversions=%llu stores=%llu\n",
                name,calls,direct,calls-direct,2*direct,stores);
        }
    };
    static Counts* metrics(bool shadow) {
        static const bool enabled=[] {
            const auto* p=std::getenv("HALO2_RECEIVER_TRANSFER_STATS");return p && *p;
        }();
        if(!enabled)return nullptr;
        thread_local Counts model{"model"},light{"shadow"};
        return shadow?&light:&model;
    }
    static bool reference() {
        static const bool ref=[] {
            for(const auto* name:{"HALO2_REFERENCE_FRAME_FADE_CONVERSION","HALO2_REFERENCE_OBJECT_SUBMIT",
                                  "HALO2_REFERENCE_SHADOW_FADE","HALO2_VERIFY_SHADOW_FADE"})
                if(auto* flag=std::getenv(name);flag && *flag)return true;
            return false;
        }();
        return ref;
    }
    template<class State,class Kept,class Load,class Mul>
    static bool attempt(State &s,Kept &k,Load load,Mul multiply) {
#if defined(__x86_64__) && !defined(_MSC_VER)
        const auto* owner=Scope::active_scope(s,true);
        if(!owner)return false;
        const auto shadow=owner->fade_entry_!=0;
        auto* stats=metrics(shadow);
        if(stats)++stats->calls;
        if(reference() || s.active_mmx ||
           !s.services.immutable_instruction_cursor.identifies(s.services)) return false;
        if constexpr(requires{s.selected_observation_pcs;})if(!s.selected_observation_pcs)return false;
        const auto& cursor=s.services.instruction_cursor;
        if(cursor.executor!=std::this_thread::get_id() || !s.services.instruction ||
           !cursor.callback_type || s.services.instruction.target_type()!=*cursor.callback_type ||
           !s.has_literal_service_sites(cursor))return false;
        auto& g=s.gp;
        const auto top=g[4];
        // Faded branch after three saved registers and 12 local bytes.
        // 1362A0 reserved 1ECh and saved EBX, EBP and EDI before the
        // two outgoing pointers at 1363CF/E6 and the CALL at 13640F.
        // The shadow caller reserves 0x100 bytes of scratch and pushes
        // 16 bytes at the live root. At 4BC76 another 0x50 is in use.
        // Its smaller frame can lie above the model root's upper limit.
        constexpr Word shadow_top=0x600f0000u-0x110u-0x50u;
        if(top<0x60000040u || (top&3u) ||
           (top>0x600f0000u-0x234u && !(shadow && top==shadow_top)))return false;
        const auto base=(top-8u-0x20u)&~15u;
        if((base>>12u)!=((top-1u)>>12u))return false;
        const native_frame_inputs::Inputs inputs{owner->bank_,std::as_bytes(std::span(cursor.position,1))};
        if(shadow && owner->fade_entry_!=top+0x50u)return false;
        const auto frame=inputs.view(base,top+(shadow?0x60u:0x220u)-base);
        if(frame.empty())return false;
        const auto at=[&](unsigned offset) {return native_frame_inputs::load<Word>(frame,top-base+offset);};
        // At 3D8BB/3D938 the shadow result reuses the old object argument.
        // The parent consumed this slot for the scaled distance first.
        const auto draw_target=at(0x1cu),shadow_target=at(0x20u);
        if(shadow) {
            if((at(0x18u)!=0x3d8c0u && at(0x18u)!=0x3d93du) || at(0x50u)!=0x60300000u ||
               at(0x58u)!=top+0x60u || at(0x5cu)!=top+0x64u ||
               draw_target!=top+0x37u || shadow_target!=top+0x54u)return false;
        } else if(at(0x18u)!=0x136414u || at(0x21cu)!=0x136269u ||
                  draw_target!=top+0x1f4u || shadow_target!=top+0x37u)return false;
        const auto scale=inputs.view(native_object_fade::globals::byte_scale,4u);
        const std::less<const std::byte*> before;
        const auto overlaps=[&](View v){
            return !v.empty()&&before(v.data(),frame.data()+frame.size())&&before(frame.data(),v.data()+v.size());
        };
        if(scale.empty() || overlaps(scale) ||
           (cursor.first_trace&&overlaps(std::as_bytes(std::span(cursor.first_trace,1)))) ||
           (cursor.second_trace&&overlaps(std::as_bytes(std::span(cursor.second_trace,1)))))return false;
        std::uint16_t cw;
        asm volatile("fnstcw %0":"=m"(cw));
        if((cw&63u)!=63u)return false;
        using Range=SourceRuntimeNativeWriteRange;
        const std::array ranges{Range{base,top-base},Range{draw_target,1},Range{shadow_target,1}};
        for(const auto& r:ranges)
            if(owner->anchors_(owner->receipts_,r.address,r.bytes))return false;
        SourceRuntimeNativeWriteWindow window(owner->bank_,ranges,owner->serial_,std::array{owner->receipts_});
        if(!window)return false;
        FadeWords out{base,frame,window,*cursor.position};
        const auto push=[&](Word pc,Word offset) {
            out.at(pc);
            s.fp.push(load(out.read(top+offset)));
            s.fp.status&=~0x200u;
        };
        const auto apply=[&](Word pc) {
            out.at(pc);
            s.fp.st(0)=multiply(s.fp.st(0),native_frame_inputs::load<Word>(scale),s.fp.status);
        };
        const auto convert=[&](Word pc) {
            g[3]=k.handle;g[5]=k.object;g[6]=k.fade;g[7]=k.tags;
            out.at(pc);
            out.write(top-4u,4u,pc+5u);
            g[4]=top-4u;
            native_crt_ftol2::detail::execute<true,native_crt_ftol2::X87Status::StoreRounding,
                SourcePhysicsContactImage::TitleUpdate15,false,true>(s,out);
            k.handle=g[3];k.object=g[5];k.fade=g[6];k.tags=g[7];
        };
        push(0x4bc76u,0x14u);
        apply(0x4bc7au);
        convert(0x4bc80u);
        push(0x4bc85u,0x10u);
        out.at(0x4bc89u);g[2]=out.read(top+0x1cu);
        apply(0x4bc8du);
        out.at(0x4bc93u);out.write(g[2],1u,g[0]);
        convert(0x4bc95u);
        out.at(0x4bc9au);g[1]=out.read(top+0x20u);
        out.at(0x4bc9eu);out.write(g[1],1u,g[0]);
        if(stats){++stats->direct;stats->stores+=window.writes();}
        return true;
#else
        return false;
#endif
    }
};
} // namespace halo2::native_model_unit_push
