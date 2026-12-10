#pragma once

#include "native_campaign_checkpoint_collision_tu15.hpp"
#include "native_campaign_checkpoint_queued_actions_tu15.hpp"

namespace halo2::native_campaign_checkpoint_integration_tu15 {
using namespace native_campaign_ai_behavior_score_detail;
using native_campaign_checkpoint_collision_tu15::store_product;

// This caller already completed collision. The added-action queue can drain
// here. The remaining island, world-operation and listener batches continue
// through their source owner when present.
inline bool admits(Frame &s) {
    const auto world = s.gp[1];
    return r(s.memory, 0x48c974u, 4u) >= r(s.memory, 0x48c978u, 4u) &&
        !r(s.memory, world + 0xcu, 4u) && !r(s.memory, world + 0x24u, 4u) &&
        !r(s.memory, world + 0x88u, 4u) && !r(s.memory, world + 0xc0u, 4u) &&
        !r(s.memory, world + 0xf4u, 4u) && !r(s.memory, world + 0x100u, 4u) &&
        !r(s.memory, world + 0x118u, 4u) &&
        !r(s.memory, world + 0x23cu, 1u);
}

inline void check_branch(bool taken) {
    if (!taken)
        throw std::runtime_error("Checkpoint integration changed its admitted no-work branch");
}

inline void idle_listeners(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    s.push_word(0x31a217u, 0x31a21cu);
    s.push_word(0x322820u, ebx);
    ebx = s.read(0x322821u, esp + 0xcu);
    s.push_word(0x322825u, esi);
    esi = s.read(0x322826u, esp + 0xcu);
    s.push_word(0x32282au, edi);
    edi = s.read(0x32282bu, esi + 0x88u);
    s.at(0x322831u);
    edi = flags.increment(edi, 4u, true);
    s.at(0x322832u);
    check_branch(flags.sf);
    edx = s.read(0x32284bu, esi + 0x88u);
    s.at(0x322851u);
    edx = flags.increment(edx, 4u, true);
    s.at(0x322852u);
    check_branch(flags.sf);
    s.at(0x32289du);
    ecx = esi;
    s.push_word(0x32289fu, 0x3228a4u);
    eax = s.read(0x3161f0u, ecx + 0xc0u);
    s.finish(0x3161f6u, 0x3228a4u);
    s.at(0x3228a4u);
    flags.logic(eax, 4u);
    s.at(0x3228a6u);
    check_branch(flags.zf);
    edi = s.pop_word(0x3228b1u);
    esi = s.pop_word(0x3228b2u);
    ebx = s.pop_word(0x3228b3u);
    s.finish(0x3228b4u, 0x31a21cu);
}

inline void integrate(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    eax = s.read(0x319f90u, 0x48c978u);
    s.at(0x319f95u);
    esp = flags.minus(esp, 8u, 4u);
    s.push_word(0x319f98u, ebx);
    s.push_word(0x319f99u, esi);
    s.at(0x319f9au);
    esi = ecx;
    ecx = s.read(0x319f9cu, 0x48c974u);
    s.at(0x319fa2u);
    flags.minus(ecx, eax, 4u);
    s.at(0x319fa4u);
    check_branch(!flags.cf);
    ebx = s.read(0x319fc2u, esp + 0x14u);
    ecx = s.read(0x319fc6u, ebx);
    s.store(0x319fc8u, esi + 0x150u, ecx);
    edx = s.read(0x319fceu, ebx + 4u);
    s.store(0x319fd1u, esi + 0x154u, edx);
    store_product(s,{0x319fd7u,0x319fddu,0x319fdfu,esi + 0x180u,ebx,esi + 0x170u,false});
    eax = s.read(0x319fe5u, esi + 0x170u);
    store_product(s,{0x319febu,0x319ff1u,0x319ff4u,esi + 0x17cu,ebx + 4u,esi + 0x174u,true});
    s.store(0x319ffau, esi + 0x198u, eax);
    ecx = s.read(0x31a000u, esi + 0x174u);
    s.store(0x31a006u, esi + 0x19cu, ecx);
    store_product(s,{0x31a00cu,0x31a012u,0x31a018u,esi + 0x17cu,esi + 0x170u,esi + 0x1a0u,true});
    store_product(s,{0x31a01eu,0x31a024u,0x31a02au,esi + 0x180u,esi + 0x174u,esi + 0x1a4u,false});
    s.push_word(0x31a030u, 0x31a035u);
    s.finish(0x31d400u, 0x31a035u);
    eax = s.read(0x31a035u, esi + 0x24u);
    s.at(0x31a038u);
    flags.logic(eax, 4u);
    s.at(0x31a03au);
    check_branch(native_campaign_checkpoint_collision_tu15::at_most(s));
    eax = s.read(0x31a043u, esi + 0x10cu);
    s.at(0x31a049u);
    flags.logic(eax, 4u);
    s.at(0x31a04bu);
    if (!flags.zf) {
        s.at(0x31a04du);
        ecx = esi;
        s.push_word(0x31a04fu, 0x31a054u);
        native_campaign_checkpoint_queued_actions_tu15::drain(s);
    }
    s.push_word(0x31a054u, ebp);
    ebp = s.read(0x31a055u, esi + 0xcu);
    s.at(0x31a058u);
    ebp = flags.increment(ebp, 4u, true);
    s.push_word(0x31a059u, edi);
    s.store(0x31a05au, esi + 0x10cu, 0u);
    s.at(0x31a064u);
    w(s.memory, s.observe, 0x31a064u, esi + 0x12cu, 1u, 1u);
    s.at(0x31a06bu);
    check_branch(flags.sf);
    s.set(0, s.read(0x31a120u, esi + 0x23cu, 1u), 1u);
    s.at(0x31a126u);
    flags.logic(eax & 0xffu, 1u);
    s.at(0x31a128u);
    check_branch(flags.zf);
    eax = s.read(0x31a131u, esi + 0xf4u);
    s.at(0x31a137u);
    flags.logic(eax, 4u);
    s.at(0x31a139u);
    w(s.memory, s.observe, 0x31a139u, esi + 0x12cu, 1u, 0u);
    s.at(0x31a140u);
    check_branch(flags.zf);
    eax = s.read(0x31a149u, esi + 0x100u);
    s.at(0x31a14fu);
    flags.logic(eax, 4u);
    s.at(0x31a151u);
    check_branch(flags.zf);
    eax = s.read(0x31a15au, esi + 0x118u);
    s.at(0x31a160u);
    ebp = flags.logic(0u, 4u);
    s.at(0x31a162u);
    flags.logic(eax, 4u);
    s.at(0x31a164u);
    check_branch(native_campaign_checkpoint_collision_tu15::at_most(s));
    s.store(0x31a1bau, esi + 0x118u, 0u);
    ecx = s.read(0x31a1c4u, 0x48c974u);
    flags.minus(ecx, s.read(0x31a1cau, 0x48c978u), 4u);
    edi = s.pop_word(0x31a1d0u);
    ebp = s.pop_word(0x31a1d1u);
    s.at(0x31a1d2u);
    check_branch(!flags.cf);
    s.push_word(0x31a215u, ebx);
    s.push_word(0x31a216u, esi);
    idle_listeners(s);
    ecx = s.read(0x31a21cu, 0x48c974u);
    eax = s.read(0x31a222u, 0x48c978u);
    s.at(0x31a227u);
    esp = flags.plus(esp, 8u, 4u);
    s.at(0x31a22au);
    flags.minus(ecx, eax, 4u);
    esi = s.pop_word(0x31a22cu);
    ebx = s.pop_word(0x31a22du);
    s.at(0x31a22eu);
    check_branch(!flags.cf);
    s.at(0x31a24cu);
    esp = flags.plus(esp, 8u, 4u);
    s.finish(0x31a24fu, 0x31b1b6u, 4u);
}
} // namespace halo2::native_campaign_checkpoint_integration_tu15
