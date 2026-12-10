#include "halo2/native_campaign_hs_save_control_tu15.hpp"

#include "halo2/native_campaign_save_request_tu15.hpp"
#include "campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp"

namespace halo2 {
namespace {
using namespace native_campaign_ai_behavior_score_detail;

constexpr Word request_mode = 0x47c904u;
constexpr Word pending = 0x556e00u;
constexpr Word return_to_dispatch = 0x211c1eu;

void saving_status(Frame &s) {
    auto &eax=s.gp[0];
    auto &ecx=s.gp[1];
    auto &esp=s.gp[4];
    s.push_word(0x2b3a70u,ecx);
    s.set(1,s.read(0x2b3a71u,pending,1u),1u);
    s.at(0x2b3a77u);
    eax=s.flags.logic(0u,4u);
    s.at(0x2b3a79u);
    s.flags.minus(ecx&255u,eax,1u);
    s.store(0x2b3a7bu,esp,eax);
    s.at(0x2b3a7eu);
    if(s.flags.zf) {
        const auto mode=s.read(0x2b3a80u,request_mode);
        s.flags.minus(mode,eax,4u);
        s.at(0x2b3a86u);
    }
    if(!s.flags.zf) {
        s.at(0x2b3a88u);
        eax=1u;
    }
    ecx=s.read(0x2b3a8au,esp+12u);
    s.at(0x2b3a8eu);
    w(s.memory,s.observe,0x2b3a8eu,esp,1u,eax);
    eax=s.read(0x2b3a91u,esp);
    s.call(0x2b3a94u,0x211da0u,0x2b3a99u);
    ecx=s.pop_word(0x2b3a99u);
    s.finish(0x2b3a9au,return_to_dispatch,12u);
}

void update_request(Frame &s,const NativeCampaignHsSaveBuiltinTu15 &builtin) {
    auto &eax=s.gp[0];
    auto &ecx=s.gp[1];
    const auto stack=s.gp[4];
    if(builtin.opcode==589u) {
        ecx=s.read(0x2b39d0u,stack+8u);
        s.at(0x2b39d4u);
        eax=s.flags.logic(0u,4u);
        s.at(0x2b39d6u);
        native_campaign_cancel_save_request_tu15(s.memory,s.observe);
    } else {
        const auto mode=builtin.opcode==880u?NativeCampaignSaveRequestTu15::cinematic_skip:
            static_cast<NativeCampaignSaveRequestTu15>(builtin.opcode==588u?0u:builtin.opcode-589u);
        if(const auto tick=native_campaign_publish_save_request_tu15(s.memory,mode,s.observe,s.services.instruction))
            s.gp[2]=*tick;
        ecx=s.read(builtin.result_call-6u,stack+8u);
        s.at(builtin.result_call-2u);
        eax=s.flags.logic(0u,4u);
    }
    s.call(builtin.result_call,0x211da0u,builtin.result_call+5u);
    s.finish(builtin.result_call+5u,return_to_dispatch,12u);
}
} // namespace

void native_campaign_hs_save_control_tu15(const NativeCampaignHsSaveBuiltinTu15 &builtin,
    SourcePhysicsContactMemory &memory,SourcePhysicsWorldRuntimeAbi &abi,
    SourcePhysicsFactoryFloatingPoint fp,const SourcePhysicsWorldRuntimeServices &services,
    const SourcePhysicsContactRecordObserver &observe) {
    if(r(memory,abi.gp[4],4u)!=return_to_dispatch || abi.gp[0]!=builtin.opcode || abi.gp[2]!=builtin.descriptor)
        throw std::runtime_error("Native checkpoint script control lost its original dispatcher frame");
    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory,observe,services,SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    try {
        if(builtin.opcode==592u)saving_status(frame);
        else update_request(frame,builtin);
    } catch(...) {
        abi=frame.save();
        throw;
    }
    abi=frame.save();
}

} // namespace halo2
