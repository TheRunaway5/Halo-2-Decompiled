#include "halo2/native_campaign_checkpoint_resource_pump_tu15.hpp"

#include "native_campaign_ai_behavior_score_frame_tu15.hpp"
#include "physics/runtime/native_tu15_physical_epoch_abi.hpp"
#include "platform/native_tu15_kernel_yield.hpp"
#include "platform/native_tu15_millisecond_clock.hpp"

namespace halo2 {
namespace {
using namespace native_campaign_ai_behavior_score_detail;

constexpr Word resource_manager = 0x4f2c50u;
constexpr Word game = 0x4f3218u;
constexpr Word clock = 0x51df54u;

void store_flag(Frame &s,Word pc,Word address,Word flag) {
    s.at(pc);
    w(s.memory,s.observe,pc,address,1u,flag);
}

void check_audio_ready(Frame &s) {
    s.push_word(0x1288c8u,0x1288cdu);
    auto &eax=s.gp[0];
    eax=s.read(0x128570u,resource_manager);
    constexpr std::array sites{0x128575u,0x12857cu,0x128583u};
    for(std::size_t i=0;i<sites.size();++i) {
        const auto site=sites[i];
        s.set(1,s.read(site,eax+0x78u+Word(i),1u),1u);
        s.at(site+3u);
        s.flags.logic(s.gp[1]&255u,1u);
        s.at(site+5u);
        if(s.flags.zf) {
            s.at(0x128590u);
            eax=s.flags.logic(0u,4u);
            s.finish(0x128592u,0x1288cdu);
            return;
        }
    }
    s.at(0x12858au);
    eax=1u;
    s.finish(0x12858fu,0x1288cdu);
}

void age_resource_cache(Frame &s) {
    s.push_word(0x1288f0u,0x1288f5u);
    auto &eax=s.gp[0];
    auto &esi=s.gp[6];
    auto &edi=s.gp[7];
    s.push_word(0x21f220u,esi);
    esi=s.read(0x21f221u,0x50ebe4u);
    eax=s.read(0x21f227u,esi+0x38u);
    s.push_word(0x21f22au,edi);
    s.at(0x21f22bu);
    edi=0x7fffffffu;
    s.at(0x21f230u);
    s.flags.minus(eax,edi,4u);
    s.at(0x21f232u);
    if(s.flags.zf) {
        s.at(0x21f234u);
        eax=esi;
        s.push_word(0x21f236u,0x21f23bu);
        native_physical_epoch_detail::rebase_pages_admitted(s,[&](auto pc){s.at(pc);},
            [&](auto pc,auto value){s.push_word(pc,value);},[&](auto pc){return s.pop_word(pc);});
        s.at(0x21f23bu);
    } else {
        s.at(0x21f23du);
        eax=s.flags.increment(eax,4u,false);
        s.store(0x21f23eu,esi+0x38u,eax);
    }
    for(Word i=0;i<8u;++i)
        s.store(0x21f241u+3u*i,esi+0x44u+4u*i,edi);
    edi=s.pop_word(0x21f259u);
    esi=s.pop_word(0x21f25au);
    s.finish(0x21f25bu,0x1288f5u);
}

void refresh_resources(Frame &s) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=s.gp;
    esi=s.read(0x1288b3u,resource_manager);
    s.set(1,s.read(0x1288b9u,esi+0x7du,1u),1u);
    s.at(0x1288bcu);
    s.flags.logic(ecx&255u,1u);
    s.at(0x1288beu);
    s.set(0,1u,1u);
    store_flag(s,0x1288c0u,esi+0x7cu,eax&255u);
    s.at(0x1288c3u);
    if(s.flags.zf) {
        store_flag(s,0x1288c5u,esi+0x7du,eax&255u);
        check_audio_ready(s);
        s.at(0x1288cdu);
        s.flags.logic(eax&255u,1u);
        s.at(0x1288cfu);
        if(!s.flags.zf) {
            s.call(0x1288d1u,0x225610u,0x1288d6u);
            s.call(0x1288d6u,0x129500u,0x1288dbu);
            s.call(0x1288dbu,0x12bbe0u,0x1288e0u);
            s.call(0x1288e0u,0x12bf00u,0x1288e5u);
            s.call(0x1288e5u,0x225890u,0x1288eau);
            esi=s.read(0x1288eau,resource_manager);
        }
        age_resource_cache(s);
        store_flag(s,0x1288f5u,esi+0x7du,0u);
    }
    store_flag(s,0x1288f9u,esi+0x7cu,0u);
}

bool frame_due(Frame &s) {
    auto &eax=s.gp[0];
    auto &ecx=s.gp[1];
    ecx=s.read(0x128881u,game);
    s.at(0x128887u);
    eax=s.flags.minus(eax,s.gp[6],4u);
    s.at(0x128889u);
    s.flags.logic(ecx,4u);
    s.at(0x12888bu);
    if(s.flags.zf)return false;
    s.set(2,s.read(0x12888du,ecx+0x1120u,1u),1u);
    s.at(0x128893u);
    s.flags.logic(s.gp[2]&255u,1u);
    s.at(0x128895u);
    if(s.flags.zf)return false;
    ecx=s.read(0x128897u,clock);
    s.xmm[1]=s.scalar(0x12889du,ecx+4u);
    s.xmm[1]=_mm_mul_ss(s.xmm[1],s.scalar(0x1288a2u,0x46a1dcu));
    s.at(0x1288aau);
    s.xmm[0]=_mm_cvtsi32_ss(s.xmm[0],std::bit_cast<std::int32_t>(eax));
    s.at(0x1288aeu);
    s.flags.scalar_compare(s.xmm[0],s.xmm[1],false);
    s.at(0x1288b1u);
    return !s.flags.zf && !s.flags.cf;
}

void pump(Frame &s) {
    auto &eax=s.gp[0];
    auto &esi=s.gp[6];
    eax=s.read(0x128870u,resource_manager);
    s.push_word(0x128875u,esi);
    esi=s.read(0x128876u,eax+0x80u);
    s.push_word(0x12887cu,0x128881u);
    native_millisecond_clock_detail::run_admitted(s);
    if(frame_due(s))refresh_resources(s);
    esi=s.pop_word(0x1288fdu);
    s.finish(0x1288feu,0x21bccau);
}

void run_resource_owner(void (*body)(Frame &),SourcePhysicsContactMemory &memory,
    SourcePhysicsWorldRuntimeAbi &abi,SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services,const SourcePhysicsContactRecordObserver &observe) {
    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory,observe,services,SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    try {
        body(frame);
    } catch(...) {
        abi=frame.save();
        throw;
    }
    abi=frame.save();
}

void yield_file_worker(Frame &frame) {
    native_kernel_yield_detail::run_admitted(frame,[](Frame &s,Word target,Word site,bool tail) {
        const auto stack=s.gp[4];
        if(target!=0x800000eeu || !s.services.required_owner)
            throw std::runtime_error("Native checkpoint yield requires the original kernel provider");
        auto abi=s.save();
        try {
            s.services.required_owner(s.memory,{site,target,tail},abi,s.observe);
        } catch(...) {
            s.load(abi);
            throw;
        }
        s.load(abi);
        if(s.gp[4]!=stack+4u)
            throw std::runtime_error("Native checkpoint kernel yield returned an unbalanced frame");
    });
}
} // namespace

void native_campaign_checkpoint_resource_pump_tu15(SourcePhysicsContactMemory &memory,
    SourcePhysicsWorldRuntimeAbi &abi,SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services,const SourcePhysicsContactRecordObserver &observe) {
    if(r(memory,abi.gp[4],4u)!=0x21bccau)
        throw std::runtime_error("Native checkpoint resource pump lost its original wait frame");
    run_resource_owner(pump,memory,abi,fp,services,observe);
}

void native_campaign_checkpoint_worker_yield_tu15(SourcePhysicsContactMemory &memory,
    SourcePhysicsWorldRuntimeAbi &abi,SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services,const SourcePhysicsContactRecordObserver &observe) {
    const auto continuation=r(memory,abi.gp[4],4u);
    if(continuation!=0x21bbaeu && continuation!=0x21bcc5u)
        throw std::runtime_error("Native checkpoint kernel yield lost its original wait frame");
    run_resource_owner(yield_file_worker,memory,abi,fp,services,observe);
}

} // namespace halo2
