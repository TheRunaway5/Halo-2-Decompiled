#pragma once
#include "audio/native_tu15_sound_campaign_audio.hpp"
#include "halo2/native_campaign_audio_ducking.hpp"
#include "halo2/native_tu15_millisecond_clock_kernel.hpp"

namespace halo2::native_tu15_sound {
namespace campaign_ducking_adapter {
struct Memory final:NativeCampaignDuckingState {
    CampaignContext& context;
    mutable std::optional<std::uint32_t> audio,game;
    mutable std::uint32_t activity_value{};
    explicit Memory(CampaignContext& c):context(c){}
    std::uint32_t audio_base()const{if(!audio)audio=u32(context.m,0x4f2c50u);return *audio;}
    std::uint32_t read(unsigned offset)const{return u32(context.m,audio_base()+offset);}
    void write(unsigned offset,std::uint32_t value,std::uint32_t site){store(context.m,context.o,site,audio_base()+offset,value);}
    std::uint32_t current_milliseconds()const override{return u32(context.m,u32(context.m,0x41b774u));}
    std::uint32_t last_milliseconds()const override{return read(0x80);}
    std::uint32_t elapsed_milliseconds()const override{return read(0x84);}
    std::uint32_t accumulated_seconds()const override{return read(0x1fc);}
    std::uint32_t effect_seconds()const override{return read(0x204);}
    std::uint32_t frame_seconds()const override{return read(0x1e0);}
    bool game_present()const override{game=u32(context.m,0x4f3218u);return *game!=0;}
    bool game_active()const override{return u8(context.m,game.value()+0x1120u)!=0;}
    bool campaign()const override{return u32(context.m,game.value()+8u)==1u;}
    bool paused()const override{return u8(context.m,game.value()+0x1121u)!=0;}
    std::uint32_t gain()const override{return read(0x1e4);}
    std::uint32_t delay_milliseconds()const override{return read(0x1e8);}
    std::uint32_t delay_seconds()const override{return read(0x1ec);}
    std::uint32_t fade_out_seconds()const override{return read(0x1f0);}
    std::uint32_t fade_in_seconds()const override{return read(0x1f4);}
    std::uint8_t activity_gate(unsigned index)const override {
        constexpr std::uint32_t gates[]{0x4f9c6du,0x556e03u,0x556dfeu,0x556dffu,0x556e02u,0x556e00u,0x556e01u,0x556e06u};
        const auto value=u8(context.m,gates[index]);
        activity_value=(activity_value&0xffffff00u)|value;
        return value;
    }
    std::int32_t activity_counter(unsigned index)const override {
        activity_value=u32(context.m,index?0x4f2d70u:0x4f2d40u);
        return std::bit_cast<std::int32_t>(activity_value);
    }
    void last_milliseconds(std::uint32_t value)override{write(0x80,value,0x129527u);}
    void elapsed_milliseconds(std::uint32_t value)override{write(0x84,value,0x129544u);}
    void accumulated_seconds(std::uint32_t value)override{write(0x1fc,value,0x129551u);}
    void effect_seconds(std::uint32_t value)override{write(0x204,value,0x129571u);}
    void frame_seconds(std::uint32_t value)override{write(0x1e0,value,0x129569u);}
    void delay_milliseconds(std::uint32_t value,bool initial)override {
        write(0x1e8,value,initial?0x1295c2u:(value==0xffffffffu?0x1296b3u:0x1295deu));
    }
    void gain(std::uint32_t value,NativeCampaignDuckingGain phase)override {
        constexpr std::uint32_t sites[]{0x12962au,0x129645u,0x1296abu,0x1296c7u};write(0x1e4,value,sites[unsigned(phase)]);
    }
};
inline void run(CampaignContext& c,Abi& abi) {
    const auto caller=abi.floating_point.value_or(c.fp);
    NativeCampaignAudioFp fp{caller.x87_control_word,abi.x87_status,caller.mxcsr};
    Memory memory(c);native_campaign_update_ducking(memory,fp);
    abi.floating_point=FP{fp.control_word,fp.mxcsr};abi.x87_status=fp.status;pop_return(c.m,abi);
}

// Complete World call boundary for 129500. Both frame callers retain the
// original scratch registers as well as the sound clock and gain fields.
inline void run_world(CampaignContext& c,Abi& a) {
    using namespace native_campaign_ducking_detail;
    Floating floating(a,c.fp);
    Memory memory(c);
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=a.gp;
    const auto push=[&](std::uint32_t site,std::uint32_t value) {
        esp-=4u;
        store(c.m,c.o,site,esp,value);
    };
    const auto pop=[&] {
        const auto value=u32(c.m,esp);
        esp+=4u;
        return value;
    };
    push(0x129500u,ebx);
    push(0x129501u,esi);
    push(0x129502u,0x129507u);
    if(c.services.instruction)c.services.instruction(0x33b590u);
    const auto sample=native_tu15_sample_millisecond_clock(c.m,[&](std::uint32_t cell) {
        eax=cell;
        // The World refreshes the imported tick cell at this source read.
        if(c.services.instruction)c.services.instruction(0x33b595u);
        return eax;
    });
    eax=sample.milliseconds;
    if(c.services.instruction)c.services.instruction(0x33b597u);
    pop_return(c.m,a);
    edx=memory.audio_base();
    const auto elapsed=eax-memory.last_milliseconds();
    auto duration=scalar(0x3a83126fu);
    const auto old_seconds=scalar(memory.accumulated_seconds());
    memory.last_milliseconds(eax);
    const auto ticks=memory.elapsed_milliseconds();
    const auto converted=_mm_cvtsi32_ss(xmm(a,1),std::bit_cast<std::int32_t>(elapsed));
    auto delta=mul(converted,duration);
    const auto accumulated=add(old_seconds,delta);
    memory.elapsed_milliseconds(ticks+elapsed);
    const auto present=memory.game_present();
    eax=*memory.game;
    ecx=elapsed;
    Flags flags;
    flags.logic(eax,4u);
    memory.accumulated_seconds(bits(accumulated));
    const auto previous_effect=scalar(memory.effect_seconds());
    auto frame=mul(converted,duration);
    const auto effect=add(previous_effect,delta);
    memory.frame_seconds(bits(frame));
    memory.effect_seconds(bits(effect));
    const auto finish=[&] {
        ebx=pop();
        set_xmm(a,0,frame);set_xmm(a,1,delta);set_xmm(a,2,duration);set_xmm(a,3,effect);
        a.eflags=(a.eflags&~0x8d5u)|flags.bits();
        pop_return(c.m,a);
    };
    const auto campaign_active=[&] {
        if(!present)return false;
        const auto active=u8(c.m,eax+0x1120u);
        flags.logic(active,1u);
        if(!active)return false;
        const auto kind=u32(c.m,eax+8u);
        flags.minus(kind,1u,4u);
        return kind==1u;
    };
    if(!campaign_active()) {
        frame=scalar(0x3f800000u);
        memory.gain(bits(frame),NativeCampaignDuckingGain::ordinary);
        esi=pop();finish();return;
    }

    if(memory.paused()) {
        if(memory.delay_milliseconds()==0xffffffffu) {
            delta=mul(scalar(memory.delay_seconds()),scalar(0x447a0000u));
            memory.delay_milliseconds(std::uint32_t(_mm_cvttss_si32(delta)),true);
        }
        const auto waiting=memory.delay_milliseconds();
        if(std::bit_cast<std::int32_t>(waiting)>0) {
            const auto remaining=waiting-elapsed;
            ecx=std::bit_cast<std::int32_t>(remaining)>0?0xffffffffu:0u;
            memory.write(0x1e8u,remaining&ecx,0x1295deu);
        }
        eax=memory.delay_milliseconds();
        flags.logic(eax,4u);
        if(!eax) {
            flags.scalar_compare(duration,scalar(memory.fade_out_seconds()),false);
            if(flags.cf||flags.zf)duration=scalar(memory.fade_out_seconds());
            frame=div(frame,duration);
            delta=sub(_mm_setzero_ps(),scalar(memory.gain()));
            duration=sub(_mm_setzero_ps(),frame);
            flags.scalar_compare(duration,delta,false);
            auto phase=NativeCampaignDuckingGain::decrease;
            if(!flags.cf&&!flags.zf)frame=duration;
            else {
                phase=NativeCampaignDuckingGain::clamp;
                flags.scalar_compare(delta,frame,false);
                if(flags.cf||flags.zf)frame=delta;
            }
            frame=add(frame,scalar(memory.gain()));
            esi=pop();memory.gain(bits(frame),phase);finish();return;
        }
    } else {
        push(0x12964fu,0x129654u);
        memory.activity_value=ecx;
        const bool activity=native_campaign_audio_activity(memory);
        ecx=memory.activity_value;
        eax=(eax&0xffffff00u)|unsigned(activity);
        pop_return(c.m,a);
        flags.logic(eax,1u);
        if(!activity) {
            flags.scalar_compare(duration,scalar(memory.fade_in_seconds()),false);
            if(flags.cf||flags.zf)duration=scalar(memory.fade_in_seconds());
            frame=scalar(memory.frame_seconds());
            delta=sub(scalar(0x3f800000u),scalar(memory.gain()));
            frame=div(frame,duration);
            duration=sub(_mm_setzero_ps(),frame);
            flags.scalar_compare(duration,delta,false);
            if(!flags.cf&&!flags.zf)frame=duration;
            else {
                flags.scalar_compare(delta,frame,false);
                if(flags.cf||flags.zf)frame=delta;
            }
            delta=add(scalar(memory.gain()),frame);
            esi=pop();memory.gain(bits(delta),NativeCampaignDuckingGain::release);
            memory.delay_milliseconds(0xffffffffu,false);finish();return;
        }
    }
    esi=pop();finish();
}
}
inline std::span<const CampaignRoutineEntry> campaign_ducking_routines() {
    static constexpr CampaignRoutineEntry routines[]{{0x129500u,campaign_ducking_adapter::run_world,true}};return routines;
}
} // namespace halo2::native_tu15_sound
