#pragma once

#include "campaign/native_campaign_bsp_pre_switch_objects_tu15.hpp"

namespace halo2::native_campaign_bsp_object_membership_tu15 {
using namespace native_campaign_ai_behavior_score_detail;
namespace outer = native_campaign_bsp_pre_switch_objects_tu15;

inline bool less(const Frame &s) { return s.flags.sf != s.flags.of; }

inline void compare_pair(Frame &s, bool upper) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    const Word pc = upper ? 0xd78b0u : 0xd7890u;
    ecx = s.read(pc, esp + (upper ? 8u : 4u));
    edx = s.read(pc + 4u, ecx);
    ecx = s.read(pc + 6u, esp + (upper ? 4u : 8u));
    eax = s.flags.logic(0u, 4u);
    s.flags.minus(edx, ecx, 4u);
    s.set(0, less(s), 1u);
    s.finish(pc + 0x11u, upper ? 0xd807cu : 0xd802cu, 8u);
}

inline void find_pair_bound(Frame &s, bool upper) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    const Word pc = upper ? 0xd8050u : 0xd8000u;
    s.push_word(pc, ebp);
    ebp = s.read(pc + 1u, esp + 8u);
    s.push_word(pc + 5u, edi);
    edi = flags.minus(eax, ebp, 4u);
    edi = flags.right(edi, 3u, 4u, true);
    flags.logic(edi, 4u);
    if (!flags.zf && !flags.sf) {
        s.push_word(pc + 0x11u, ebx);
        s.push_word(pc + 0x12u, esi);
        do {
            eax = edi;
            edx = (eax & 0x80000000u) ? outer::none : 0u;
            eax = flags.minus(eax, edx, 4u);
            esi = eax;
            eax = s.read(pc + 0x1au, esp + 0x18u);
            ecx = s.read(pc + 0x1eu, eax);
            esi = flags.right(esi, 1u, 4u, true);
            ebx = ebp + esi * 8u;
            if (upper) {
                s.push_word(0xd8076u, ebx);
                s.push_word(0xd8077u, ecx);
            } else {
                s.push_word(0xd8022u, ecx);
                s.push_word(0xd8027u, ebx);
            }
            const auto predicate = s.read(pc + 0x28u, esp + 0x24u);
            if (predicate != (upper ? 0xd78b0u : 0xd7890u))
                throw std::runtime_error("BSP membership received a different compiled pair predicate");
            s.push_word(pc + 0x28u, pc + 0x2cu);
            compare_pair(s, upper);
            flags.logic(eax & 0xffu, 1u);
            if (flags.zf == upper) {
                edx = flags.logic(outer::none, 4u);
                edx = flags.minus(edx, esi, 4u);
                ebp = ebx + 8u;
                edi = flags.plus(edi, edx, 4u);
            } else {
                edi = esi;
            }
            flags.logic(edi, 4u);
        } while (!flags.zf && !flags.sf);
        esi = s.pop_word(pc + 0x42u);
        ebx = s.pop_word(pc + 0x43u);
    }
    edi = s.pop_word(pc + 0x44u);
    eax = ebp;
    ebp = s.pop_word(pc + 0x47u);
    s.finish(pc + 0x48u, upper ? 0xd791eu : 0xd790au, 12u);
}

inline void find_membership_volume(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    s.push_word(0xd78d0u, ecx);
    eax = s.read(0xd78d1u, 0x4ecc20u);
    ecx = s.read(0xd78d6u, eax + 0x380u);
    s.push_word(0xd78dcu, ebx);
    s.set(3, flags.logic(0u, 1u), 1u);
    flags.logic(ecx, 4u);
    outer::store(s, 0xd78e1u, esp + 7u, 0u, 1u);
    if (flags.zf || flags.sf) {
        s.set(0, 1u, 1u);
        ebx = s.pop_word(0xd798au);
        ecx = s.pop_word(0xd798bu);
        s.finish(0xd798cu, 0xd7a07u, 8u);
        return;
    }
    s.push_word(0xd78ecu, ebp);
    s.push_word(0xd78edu, esi);
    esi = s.read(0xd78eeu, eax + 0x384u);
    s.push_word(0xd78f4u, edi);
    s.push_word(0xd78f5u, 0xd7890u);
    eax = esp + 0x20u;
    s.push_word(0xd78feu, eax);
    edi = esi + ecx * 8u;
    s.push_word(0xd7902u, esi);
    eax = edi;
    s.push_word(0xd7905u, 0xd790au);
    find_pair_bound(s, false);
    s.push_word(0xd790au, 0xd78b0u);
    ecx = esp + 0x20u;
    s.push_word(0xd7913u, ecx);
    ebp = eax;
    s.push_word(0xd7916u, esi);
    eax = edi;
    s.push_word(0xd7919u, 0xd791eu);
    find_pair_bound(s, true);
    esi = s.read(0xd791eu, outer::object_pool);
    s.store(0xd7924u, esp + 0x1cu, eax);
    ebp = flags.plus(ebp, 4u, 4u);
    for (;;) {
        eax = s.read(0xd7930u, esp + 0x1cu);
        edx = ebp - 4u;
        flags.minus(edx, eax, 4u);
        if (!flags.cf)
            break;
        s.set(0, s.read(0xd793bu, ebp, 2u), 2u);
        flags.minus(eax, 0xffffu, 2u);
        if (!flags.zf) {
            ecx = s.read(0xd7945u, esp + 0x18u);
            s.set(3, flags.logic(0u, 1u), 1u);
            flags.minus(ecx, outer::none, 4u);
            outer::store(s, 0xd794eu, esp + 0x13u, 1u, 1u);
            eax = outer::signed_word(eax);
            if (!flags.zf) {
                edx = s.read(0xd7958u, esi + 0x44u);
                ecx = flags.logic(ecx & 0xffffu, 4u) * 3u;
                edi = s.read(0xd7964u, edx + ecx * 4u + 8u);
                edi = flags.plus(edi, 0x30u, 4u);
                s.call(0xd796bu, 0x11eba0u, 0xd7970u);
                flags.logic(eax & 0xffu, 1u);
                if (!flags.zf)
                    s.set(3, 1u, 1u);
            }
        }
        ebp = flags.plus(ebp, 8u, 4u);
        flags.logic(ebx & 0xffu, 1u);
        if (!flags.zf)
            break;
    }
    s.set(0, s.read(0xd797du, esp + 0x13u, 1u), 1u);
    flags.logic(eax & 0xffu, 1u);
    edi = s.pop_word(0xd7983u);
    esi = s.pop_word(0xd7984u);
    ebp = s.pop_word(0xd7985u);
    if (flags.zf) {
        s.set(0, 1u, 1u);
        ebx = s.pop_word(0xd798au);
        ecx = s.pop_word(0xd798bu);
        s.finish(0xd798cu, 0xd7a07u, 8u);
    } else {
        s.set(0, ebx, 1u);
        ebx = s.pop_word(0xd7991u);
        ecx = s.pop_word(0xd7992u);
        s.finish(0xd7993u, 0xd7a07u, 8u);
    }
}

inline void select_membership(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    s.set(0, flags.logic(0u, 1u), 1u);
    flags.minus(edi, 0xffffu, 2u);
    s.push_word(0xd79a6u, ebp);
    ebp = s.read(0xd79a7u, esp + 8u);
    if (!flags.zf) {
        edx = s.read(0xd79adu, outer::object_pool);
        edx = s.read(0xd79b3u, edx + 0x44u);
        eax = flags.logic(ebp & 0xffffu, 4u) * 3u;
        eax = s.read(0xd79c0u, edx + eax * 4u + 8u);
        s.push_word(0xd79c4u, ebx);
        s.set(3, s.read(0xd79c5u, eax + 0xaeu, 1u), 1u);
        s.push_word(0xd79cbu, esi);
        s.set(6, outer::signed_byte(ebx), 2u);
        flags.minus(ecx, esi, 2u);
        if (!flags.zf)
            s.set(1, outer::signed_byte(ebx), 2u);
        eax = outer::signed_word(edi);
        ecx = outer::signed_word(ecx);
        flags.minus(ecx, eax, 4u);
        edx = flags.zf || less(s) ? ecx : eax;
        if (!flags.zf && !less(s))
            eax = ecx;
        flags.minus(esi, edi, 2u);
        bool allow = true;
        if (!flags.zf) {
            flags.minus(ebx, 0xffu, 1u);
            if (!flags.zf) {
                eax = flags.shift(eax, 16u, 4u);
                edx = flags.logic(edx & 0xffffu, 4u);
                eax = flags.logic(eax | edx, 4u);
                s.push_word(0xd7a00u, eax);
                s.push_word(0xd7a01u, ebp);
                s.push_word(0xd7a02u, 0xd7a07u);
                find_membership_volume(s);
                flags.logic(eax & 0xffu, 1u);
                allow = !flags.zf;
            }
        }
        esi = s.pop_word(allow ? 0xd7a11u : 0xd7a0bu);
        if (!allow) {
            ebx = s.pop_word(0xd7a0cu);
            ebp = s.pop_word(0xd7a0du);
            s.finish(0xd7a0eu, 0xd7a5eu, 4u);
            return;
        }
        s.set(0, 1u, 1u);
        ebx = s.pop_word(0xd7a14u);
    }
    ebp = s.pop_word(0xd7a15u);
    s.finish(0xd7a16u, 0xd7a5eu, 4u);
}

inline void run(SourcePhysicsContactMemory &memory, SourcePhysicsWorldRuntimeAbi &abi,
    SourcePhysicsFactoryFloatingPoint fp, const SourcePhysicsWorldRuntimeServices &services,
    const SourcePhysicsContactRecordObserver &observe = {}) {
    if (r(memory, abi.gp[4], 4u) != 0xd7a5eu)
        throw std::runtime_error("BSP object membership requires its original classification frame");
    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    try {
        select_membership(frame);
    } catch (...) {
        abi = frame.save();
        throw;
    }
    abi = frame.save();
}
} // namespace halo2::native_campaign_bsp_object_membership_tu15
