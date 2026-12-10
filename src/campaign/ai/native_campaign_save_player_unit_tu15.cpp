#include "halo2/native_campaign_save_player_unit_tu15.hpp"

#include "native_campaign_ai_behavior_score_frame_tu15.hpp"

namespace halo2 {
namespace {
using namespace native_campaign_ai_behavior_score_detail;

constexpr Word player_objects=0x4f54f4u, object_pool=0x4ecbd0u;
constexpr Word diagnostic=0x47c914u, player_check_return=0x22cc24u;
constexpr Word none=0xffffffffu;

bool player_unit_veto(Frame &frame) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi]=frame.gp;
    auto &flags=frame.flags;
    frame.push_word(0x1509d0u,ebx);
    frame.push_word(0x1509d1u,ebp);
    ebp=frame.read(0x1509d2u,object_pool);
    frame.push_word(0x1509d8u,esi);
    frame.push_word(0x1509d9u,edi);
    edi=frame.read(0x1509dau,player_objects);
    frame.at(0x1509e0u);
    eax=flags.logic(none,4u);
    for(;;) {
        frame.at(0x1509e3u);
        eax=flags.increment(eax,4u,false);
        frame.at(0x1509e4u);
        if(flags.sf)break;
        esi=frame.read(0x1509e6u,edi+0x38u);
        frame.at(0x1509e9u);
        flags.minus(eax,esi,4u);
        frame.at(0x1509ebu);
        if(flags.sf==flags.of)break;
        edx=frame.read(0x1509edu,edi+0x48u);
        // Scan the occupied player records in bitmap order.
        for(;;) {
            frame.at(0x1509f0u);
            ecx=eax;
            frame.at(0x1509f2u);
            ecx=flags.logic(ecx&31u,4u);
            frame.at(0x1509f5u);
            ebx=1u;
            frame.at(0x1509fau);
            ebx=flags.shift(ebx,ecx,4u);
            frame.at(0x1509fcu);
            ecx=eax;
            frame.at(0x1509feu);
            ecx=flags.right(ecx,5u,4u,true);
            const auto occupied=frame.read(0x150a01u,edx+ecx*4u);
            flags.logic(occupied&ebx,4u);
            frame.at(0x150a04u);
            if(!flags.zf)break;
            frame.at(0x150a06u);
            eax=flags.increment(eax,4u,false);
            frame.at(0x150a07u);
            flags.minus(eax,esi,4u);
            frame.at(0x150a09u);
            if(flags.sf==flags.of)break;
        }
        if(std::bit_cast<std::int32_t>(eax)>=std::bit_cast<std::int32_t>(esi))break;
        frame.at(0x150a14u);
        flags.minus(eax,none,4u);
        frame.at(0x150a17u);
        if(flags.zf)break;
        ecx=frame.read(0x150a19u,edi+0x24u);
        edx=frame.read(0x150a1cu,edi+0x44u);
        frame.at(0x150a1fu);
        ecx=flags.product(ecx,eax);
        frame.at(0x150a22u);
        ecx=flags.plus(ecx,edx,4u);
        frame.at(0x150a24u);
        if(flags.zf)break;
        edx=frame.read(0x150a26u,ecx+0x2cu);
        frame.at(0x150a29u);
        flags.minus(edx,none,4u);
        frame.at(0x150a2cu);
        if(flags.zf)continue;
        esi=frame.read(0x150a2eu,ebp+0x44u);
        frame.at(0x150a31u);
        edx=flags.logic(edx&0xffffu,4u);
        frame.at(0x150a37u);
        edx*=3u;
        edx=frame.read(0x150a3au,esi+edx*4u+8u);
        frame.set(2,frame.read(0x150a3eu,edx+0x10au,1u),1u);
        frame.at(0x150a44u);
        frame.set(2,flags.right(frame.reg(2,1u),3u,1u,false),1u);
        frame.at(0x150a47u);
        flags.logic(frame.reg(2,1u)&1u,1u);
        frame.at(0x150a4au);
        if(flags.zf)continue;

        eax=frame.read(0x150a4cu,ecx+0x2cu);
        ecx=frame.read(0x150a4fu,esp+0x14u);
        edi=frame.pop_word(0x150a53u);
        esi=frame.pop_word(0x150a54u);
        ebp=frame.pop_word(0x150a55u);
        frame.store(0x150a56u,ecx,eax);
        frame.at(0x150a58u);
        frame.set(0,1u,1u);
        ebx=frame.pop_word(0x150a5au);
        frame.finish(0x150a5bu,player_check_return,4u);
        return true;
    }
    edi=frame.pop_word(0x150a0bu);
    esi=frame.pop_word(0x150a0cu);
    ebp=frame.pop_word(0x150a0du);
    frame.at(0x150a0eu);
    frame.set(0,flags.logic(0u,1u),1u);
    ebx=frame.pop_word(0x150a10u);
    frame.finish(0x150a11u,player_check_return,4u);
    return false;
}
} // namespace

void native_campaign_save_player_unit_tu15(SourcePhysicsContactMemory &memory,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory,observe,services,SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    try {
        player_unit_veto(frame);
    } catch(...) {
        abi=frame.save();
        throw;
    }
    abi=frame.save();
}

NativeCampaignSavePlayerUnitStageTu15 native_campaign_save_player_unit_stage_tu15(
    SourcePhysicsContactMemory &memory, SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory,observe,services,SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    bool veto{};
    try {
        frame.push_word(0x22cc1au,diagnostic);
        frame.push_word(0x22cc1fu,player_check_return);
        veto=player_unit_veto(frame);
        frame.at(player_check_return);
        frame.flags.logic(frame.reg(0,1u),1u);
        frame.at(0x22cc26u);
        if(veto) {
            frame.at(0x22cc61u);
            frame.set(3,frame.flags.logic(0u,1u),1u);
            frame.at(0x22cc63u);
            frame.set(0,frame.reg(3,1u),1u);
            frame.gp[3]=frame.pop_word(0x22cc65u);
            static_cast<void>(frame.pop_word(0x22cc66u));
        }
    } catch(...) {
        abi=frame.save();
        throw;
    }
    abi=frame.save();
    return veto?NativeCampaignSavePlayerUnitStageTu15::player_unit_veto
               :NativeCampaignSavePlayerUnitStageTu15::next_safety_pending;
}

} // namespace halo2
