#pragma once

#include "native_campaign_ai_behavior_score_frame_tu15.hpp"
#include "physics/runtime/native_tu15_wake_world_frame.hpp"

namespace halo2::native_campaign_checkpoint_queued_actions_tu15 {
using namespace native_campaign_ai_behavior_score_detail;

inline void release_reference(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    const auto refs = s.read(0x316ec9u, esi + 6u, 2u);
    w(s.memory, s.observe, 0x316ec9u, esi + 6u, 2u, flags.increment(refs, 2u, true));
    flags.minus(s.read(0x316ecdu, esi + 6u, 2u), 0u, 2u);
    s.at(0x316ed2u);
    if (!flags.zf)
        return;

    s.push_word(0x316ed4u, esi);
    s.push_word(0x316ed5u, 0x316edau);
    const auto route = [](auto &frame, Word target, Word site, bool tail) {
        frame.required(site, target, tail);
    };
    native_tu15_wake_world_frame::Frame reservation{s, route, 0u};
    reservation.reserved_body_reference();
    s.at(0x316edau);
    esp = flags.plus(esp, 4u, 4u);
    s.at(0x316eddu);
    flags.logic(eax & 0xffu, 1u);
    s.at(0x316edfu);
    if (!flags.zf) {
        s.at(0x316ee1u);
        w(s.memory, s.observe, 0x316ee1u, esi + 6u, 2u, 1u);
        s.at(0x316ee7u);
        return;
    }
    eax = s.read(0x316ee9u, esi);
    s.push_word(0x316eebu, 1u);
    s.at(0x316eedu);
    ecx = esi;
    const auto target = s.read(0x316eefu, eax);
    if (target == 0x2e4d60u) {
        // The base reference's pinned virtual slot is a single RET 4.
        s.push_word(0x316eefu, 0x316ef1u);
        s.finish(0x2e4d60u, 0x316ef1u, 4u);
    } else {
        s.call(0x316eefu, target, 0x316ef1u, 4u);
    }
}

// The deferred actions are reloaded after deactivation, because the real
// callback can change the queue. Retiring the last reference likewise may
// call the selected object's virtual destructor before reloading its count.
inline void drain(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    s.push_word(0x316e90u, ebp);
    s.push_word(0x316e91u, edi);
    s.at(0x316e92u);
    edi = ecx;
    eax = s.read(0x316e94u, edi + 0x10cu);
    s.at(0x316e9au);
    ebp = flags.logic(0u, 4u);
    s.at(0x316e9cu);
    flags.logic(eax, 4u);
    s.at(0x316e9eu);
    if (!flags.zf && flags.sf == flags.of) {
        s.push_word(0x316ea0u, esi);
        do {
            eax = s.read(0x316ea1u, edi + 0x108u);
            ecx = s.read(0x316ea7u, eax + ebp * 4u);
            eax = s.read(0x316eaau, ecx + 0x44u);
            s.at(0x316eadu);
            flags.logic(eax, 4u);
            s.at(0x316eafu);
            if (!flags.zf) {
                s.set(1, s.read(0x316eb1u, eax + 0x29u, 1u), 1u);
                s.at(0x316eb4u);
                flags.logic(ecx & 0xffu, 1u);
                s.at(0x316eb6u);
                if (!flags.zf) {
                    s.push_word(0x316eb8u, eax);
                    s.at(0x316eb9u);
                    ecx = edi;
                    s.call(0x316ebbu, 0x316cd0u, 0x316ec0u, 4u);
                }
            }
            edx = s.read(0x316ec0u, edi + 0x108u);
            esi = s.read(0x316ec6u, edx + ebp * 4u);
            release_reference(s);
            eax = s.read(0x316ef1u, edi + 0x10cu);
            s.at(0x316ef7u);
            ebp = flags.increment(ebp, 4u, false);
            s.at(0x316ef8u);
            flags.minus(ebp, eax, 4u);
            s.at(0x316efau);
        } while (flags.sf != flags.of);
        esi = s.pop_word(0x316efcu);
    }
    s.store(0x316efdu, edi + 0x10cu, 0u);
    edi = s.pop_word(0x316f07u);
    ebp = s.pop_word(0x316f08u);
    s.finish(0x316f09u, 0x31a054u);
}
} // namespace halo2::native_campaign_checkpoint_queued_actions_tu15
