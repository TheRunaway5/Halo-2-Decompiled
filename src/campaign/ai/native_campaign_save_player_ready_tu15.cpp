#include "halo2/native_campaign_save_player_ready_tu15.hpp"

#include "native_campaign_ai_behavior_score_frame_tu15.hpp"
#include "gameplay/objects/native_tu15_attachment_root.hpp"
#include "gameplay/objects/native_tu15_object_body_raw_frame.hpp"
#include "physics/runtime/native_tu15_unit_ready.hpp"

namespace halo2 {
namespace {
using namespace native_campaign_ai_behavior_score_detail;

constexpr Word player_array=0x4f54f4u, object_pool=0x4ecbd0u, tags=0x4f0414u;
constexpr Word diagnostic=0x47c914u, check_return=0x22cc16u, none=0xffffffffu;

struct PlayerReadyCheck {
    Frame &s;
    decltype(s.flags) &flags=s.flags;
    Word &eax=s.gp[0], &ecx=s.gp[1], &edx=s.gp[2], &ebx=s.gp[3];
    Word &esp=s.gp[4], &ebp=s.gp[5], &esi=s.gp[6], &edi=s.gp[7];

    bool next_player() {
        eax=s.read(0x150a70u,esp+0x1cu);
        s.at(0x150a74u);
        eax=flags.increment(eax,4u,false);
        s.at(0x150a75u);
        if(flags.sf)return false;
        ecx=s.read(0x150a77u,player_array);
        esi=s.read(0x150a7du,ecx+0x38u);
        s.at(0x150a80u);
        flags.minus(eax,esi,4u);
        s.at(0x150a82u);
        if(flags.sf==flags.of)return false;
        edx=s.read(0x150a84u,ecx+0x48u);
        s.at(0x150a87u);
        for(;;) {
            s.at(0x150a90u);
            ecx=eax;
            s.at(0x150a92u);
            ecx=flags.logic(ecx&31u,4u);
            s.at(0x150a95u);
            edi=1u;
            s.at(0x150a9au);
            edi=flags.shift(edi,ecx,4u);
            s.at(0x150a9cu);
            ecx=eax;
            s.at(0x150a9eu);
            ecx=flags.right(ecx,5u,4u,true);
            flags.logic(s.read(0x150aa1u,edx+ecx*4u)&edi,4u);
            s.at(0x150aa4u);
            if(!flags.zf)break;
            s.at(0x150aa6u);
            eax=flags.increment(eax,4u,false);
            s.at(0x150aa7u);
            flags.minus(eax,esi,4u);
            s.at(0x150aa9u);
            if(flags.sf==flags.of)return false;
        }
        s.at(0x150ab7u);
        flags.minus(eax,none,4u);
        s.at(0x150abau);
        if(flags.zf)return false;
        ecx=s.read(0x150abcu,player_array);
        edi=s.read(0x150ac2u,ecx+0x24u);
        edx=s.read(0x150ac5u,ecx+0x44u);
        s.at(0x150ac8u);
        edi=flags.product(edi,eax);
        s.at(0x150acbu);
        edi=flags.plus(edi,edx,4u);
        s.store(0x150acdu,esp+0x1cu,eax);
        s.at(0x150ad1u);
        return !flags.zf;
    }

    bool root_veto() {
        edx=s.read(0x150adbu,object_pool);
        esi=s.read(0x150ae1u,edx+0x44u);
        s.at(0x150ae4u);
        ecx=ebx;
        s.at(0x150ae6u);
        edx=ebx;
        s.at(0x150ae8u);
        edx=flags.logic(edx&0xffffu,4u);
        s.at(0x150aeeu);
        eax=edx*3u;
        ebp=s.read(0x150af1u,esi+eax*4u+8u);
        s.at(0x150af5u);
        edx=flags.logic(none,4u);
        s.at(0x150af8u);
        flags.minus(ecx,none,4u);
        s.at(0x150afbu);
        if(!flags.zf) {
            s.at(0x150afdu);
            do {
                s.at(0x150b00u);
                edx=ecx;
                s.at(0x150b02u);
                ecx=flags.logic(ecx&0xffffu,4u);
                s.at(0x150b08u);
                ecx*=3u;
                eax=s.read(0x150b0bu,esi+ecx*4u+8u);
                ecx=s.read(0x150b0fu,eax+0x14u);
                s.at(0x150b12u);
                flags.minus(ecx,none,4u);
                s.at(0x150b15u);
            } while(!flags.zf);
        }
        s.at(0x150b17u);
        edx=flags.logic(edx&0xffffu,4u);
        s.at(0x150b1du);
        ecx=edx*3u;
        edx=s.read(0x150b20u,esi+ecx*4u+8u);
        eax=s.read(0x150b24u,edx+4u);
        s.at(0x150b27u);
        eax=flags.right(eax,18u,4u,false);
        s.at(0x150b2au);
        flags.logic(eax&1u,1u);
        s.at(0x150b2cu);
        return !flags.zf;
    }

    void finish_veto(Word frame_pc,Word store_pc,Word address,Word datum,Word return_pc) {
        edi=s.pop_word(frame_pc);
        esi=s.pop_word(frame_pc+1u);
        ebp=s.pop_word(frame_pc+2u);
        s.store(store_pc,address,datum);
        s.at(store_pc+2u);
        s.set(0,1u,1u);
        ebx=s.pop_word(store_pc+4u);
        s.at(store_pc+5u);
        esp=flags.plus(esp,0x10u,4u);
        s.finish(return_pc,check_return,4u);
    }

    bool attached_parent() {
        s.push_word(0x150b9cu,2u);
        s.push_word(0x150b9eu,0x150ba3u);
        native_attachment_root_detail::Leaf<Frame> root(s,nullptr,nullptr);
        root.load();
        root.run();
        s.push_word(0x150ba3u,0x150ba8u);
        native_object_body_detail::run_raw_frame(s);
        s.at(0x150ba8u);
        flags.logic(eax,4u);
        s.at(0x150baau);
        if(flags.zf)return false;
        ecx=s.read(0x150bb0u,eax);
        edx=s.read(0x150bb2u,tags);
        s.at(0x150bb8u);
        ecx=flags.logic(ecx&0xffffu,4u);
        s.at(0x150bbeu);
        ecx=flags.shift(ecx,4u,4u);
        ecx=s.read(0x150bc1u,ecx+edx+8u);
        edx=s.read(0x150bc5u,ecx+0x1ecu);
        s.at(0x150bcbu);
        edx=flags.right(edx,6u,4u,false);
        s.at(0x150bceu);
        flags.logic(edx&1u,1u);
        s.at(0x150bd1u);
        if(flags.zf)return false;
        s.set(1,s.read(0x150bd7u,eax+0x34cu,1u),1u);
        s.at(0x150bddu);
        flags.logic(s.reg(1,1u),1u);
        s.at(0x150bdfu);
        if(flags.cf || flags.zf)return false;
        eax=s.read(0x150be5u,ebp+0x14u);
        ecx=s.read(0x150be8u,esp+0x24u);
        finish_veto(0x150becu,0x150befu,ecx,eax,0x150bf7u);
        return true;
    }

    bool unparented_unit() {
        s.set(0,s.read(0x150b3au,ebp+0xaau,1u),1u);
        s.at(0x150b40u);
        flags.logic(s.reg(0,1u),1u);
        s.at(0x150b42u);
        if(flags.zf) {
            s.at(0x150b44u);
            eax=ebx;
            s.push_word(0x150b46u,0x150b4bu);
            native_unit_ready_detail::Ready<Frame> ready(s,nullptr,nullptr);
            ready.load();
            ready.run();
            s.at(0x150b4bu);
            flags.logic(s.reg(0,1u),1u);
            s.at(0x150b4du);
            if(flags.zf) {
                flags.logic(s.read(0x150b4fu,ebp+0x348u,1u)&1u,1u);
                s.at(0x150b56u);
                if(flags.zf)return false;
            }
            edx=s.read(0x150b5cu,edi+0x2cu);
            eax=s.read(0x150b5fu,esp+0x24u);
            finish_veto(0x150b63u,0x150b66u,eax,edx,0x150b6eu);
            return true;
        }
        s.at(0x150b71u);
        flags.minus(s.reg(0,1u),1u,1u);
        s.at(0x150b73u);
        if(!flags.zf)return false;
        s.set(0,s.read(0x150b79u,ebp+0x34cu,1u),1u);
        s.at(0x150b7fu);
        flags.logic(s.reg(0,1u),1u);
        s.at(0x150b81u);
        if(flags.cf || flags.zf)return false;
        ecx=s.read(0x150b87u,edi+0x2cu);
        edx=s.read(0x150b8au,esp+0x24u);
        finish_veto(0x150b8eu,0x150b91u,edx,ecx,0x150b99u);
        return true;
    }

    bool run() {
        s.at(0x150a60u);
        esp=flags.minus(esp,0x10u,4u);
        s.push_word(0x150a63u,ebx);
        s.push_word(0x150a64u,ebp);
        s.push_word(0x150a65u,esi);
        s.store(0x150a66u,esp+0x18u,none);
        s.push_word(0x150a6eu,edi);
        s.at(0x150a6fu);
        while(next_player()) {
            ebx=s.read(0x150ad3u,edi+0x2cu);
            s.at(0x150ad6u);
            flags.minus(ebx,none,4u);
            s.at(0x150ad9u);
            if(flags.zf)continue;
            if(root_veto()) {
                eax=s.read(0x150bfau,edi+0x2cu);
                ecx=s.read(0x150bfdu,esp+0x24u);
                finish_veto(0x150c01u,0x150c04u,ecx,eax,0x150c0cu);
                return true;
            }
            eax=s.read(0x150b32u,ebp+0x14u);
            s.at(0x150b35u);
            flags.minus(eax,none,4u);
            s.at(0x150b38u);
            if(flags.zf ? unparented_unit() : attached_parent())return true;
        }
        edi=s.pop_word(0x150aabu);
        esi=s.pop_word(0x150aacu);
        ebp=s.pop_word(0x150aadu);
        s.at(0x150aaeu);
        s.set(0,flags.logic(0u,1u),1u);
        ebx=s.pop_word(0x150ab0u);
        s.at(0x150ab1u);
        esp=flags.plus(esp,0x10u,4u);
        s.finish(0x150ab4u,check_return,4u);
        return false;
    }
};
} // namespace

void native_campaign_save_player_ready_tu15(SourcePhysicsContactMemory &memory,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory,observe,services,SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    try {
        PlayerReadyCheck{frame}.run();
    } catch(...) {
        abi=frame.save();
        throw;
    }
    abi=frame.save();
}

NativeCampaignSavePlayerReadyStageTu15 native_campaign_save_player_ready_stage_tu15(
    SourcePhysicsContactMemory &memory, SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory,observe,services,SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    bool veto{};
    try {
        frame.push_word(0x22cc0cu,diagnostic);
        frame.push_word(0x22cc11u,check_return);
        veto=PlayerReadyCheck{frame}.run();
        frame.at(check_return);
        frame.flags.logic(frame.reg(0,1u),1u);
        frame.at(0x22cc18u);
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
    return veto?NativeCampaignSavePlayerReadyStageTu15::player_ready_veto
               :NativeCampaignSavePlayerReadyStageTu15::next_safety_pending;
}

} // namespace halo2
