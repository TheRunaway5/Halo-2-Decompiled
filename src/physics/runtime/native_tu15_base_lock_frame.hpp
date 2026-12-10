#pragma once

#include "physics/runtime/native_tu15_sized_release_frame.hpp"
#include "physics/runtime/native_tu15_base_lock_growth_frame.hpp"

namespace halo2::native_tu15_base_lock_frame {
using namespace native_tu15_wake_world_frame;

inline constexpr std::uint32_t set_object_lock = 0x2e12a0u;
inline constexpr std::uint32_t set_registry_name = 0x2e11e0u;

template<class LockFrame>
void write_object_lock_flag(LockFrame &frame) {
    auto &g = frame.gp;
    frame.push(0x2e12a0u, g[esi]);
    frame.push(0x2e12a1u, g[edi]);
    g[edi] = frame.read(0x2e12a2u, frame.sp + 0xcu);
    frame.copy(0x2e12a6u, esi, g[ecx]);
    g[ecx] = frame.read(0x2e12a8u, 0x48c93cu);
    frame.push(0x2e12aeu, g[edi]);
    frame.push(0x2e12afu, g[esi]);
    frame.call(0x2e12b0u, set_registry_name, 0x2e12b5u);
    frame.test(0x2e12b5u, g[edi]);
    frame.at(0x2e12b7u);
    const bool clear = frame.flags.zf;
    const auto site = clear ? 0x2e12c2u : 0x2e12b9u;
    const auto address = g[esi] + 5u;
    const auto old = frame.read(site, address, 1);
    const auto updated = frame.flags.logic(clear ? (old & 0x7fu) : (old | 0x80u), 1);
    w(frame.state.memory, frame.state.observe, frame.site(site), address, 1, updated);
    frame.pop(site + 4u, edi);
    frame.pop(site + 5u, esi);
    frame.ret(site + 6u, 1);
}

template<class LockFrame>
void update_registry(LockFrame &frame) {
    auto &g = frame.gp;
    frame.push(0x2e11e0u, g[ebx]);
    g[ebx] = frame.read(0x2e11e1u, frame.sp + 8u);
    frame.push(0x2e11e5u, g[esi]);
    frame.push(0x2e11e6u, g[edi]);
    frame.copy(0x2e11e7u, esi, g[ecx] + 8u);
    frame.push(0x2e11eau, g[ebx]);
    frame.copy(0x2e11ebu, ecx, g[esi]);
    frame.call(0x2e11edu, 0x2e33f0u, 0x2e11f2u);
    frame.copy(0x2e11f2u, edi, g[eax]);
    frame.push(0x2e11f4u, g[edi]);
    frame.copy(0x2e11f5u, eax, frame.sp + 0x14u);
    frame.push(0x2e11f9u, g[eax]);
    frame.copy(0x2e11fau, ecx, g[esi]);
    frame.call(0x2e11fcu, 0x2e3350u, 0x2e1201u);
    frame.state.set(eax, frame.read(0x2e1201u, frame.sp + 0x10u, 1), 1);
    frame.test(0x2e1205u, frame.state.reg(eax, 1), 1);
    frame.at(0x2e1207u);

    std::uint32_t finish;
    if (!frame.flags.zf) {
        frame.push(0x2e1209u, g[edi]);
        frame.copy(0x2e120au, ecx, g[esi]);
        frame.call(0x2e120cu, 0x2e32e0u, 0x2e1211u);
        g[ecx] = frame.read(0x2e1211u, 0x48c938u);
        g[edx] = frame.read(0x2e1217u, g[ecx]);
        frame.push(0x2e1219u, g[eax]);
        frame.virtual_call(0x2e121au, g[edx] + 4u, 0x2e121du);
        g[eax] = frame.read(0x2e121du, frame.sp + 0x14u);
        frame.test(0x2e1221u, g[eax]);
        frame.at(0x2e1223u);
        if (frame.flags.zf) {
            frame.push(0x2e123du, g[edi]);
            frame.copy(0x2e123eu, ecx, g[esi]);
            frame.call(0x2e1240u, 0x2e3430u, 0x2e1245u);
            finish = 0x2e1245u;
        } else {
            frame.push(0x2e1225u, g[eax]);
            frame.call(0x2e1226u, 0x2e2e90u, 0x2e122bu);
            frame.at(0x2e122bu);
            g[esp] = frame.flags.plus(frame.sp, 4u, 4);
            frame.push(0x2e122eu, g[eax]);
            frame.push(0x2e122fu, g[edi]);
            frame.copy(0x2e1230u, ecx, g[esi]);
            frame.call(0x2e1232u, 0x2e3300u, 0x2e1237u);
            finish = 0x2e1237u;
        }
    } else {
        g[eax] = frame.read(0x2e124bu, frame.sp + 0x14u);
        frame.test(0x2e124fu, g[eax]);
        frame.at(0x2e1251u);
        if (!frame.flags.zf) {
            frame.push(0x2e1253u, g[eax]);
            frame.call(0x2e1254u, 0x2e2e90u, 0x2e1259u);
            frame.at(0x2e1259u);
            g[esp] = frame.flags.plus(frame.sp, 4u, 4);
            frame.push(0x2e125cu, g[eax]);
            frame.push(0x2e125du, g[ebx]);
            frame.copy(0x2e125eu, ecx, g[esi]);
            frame.call(0x2e1260u, 0x2e3370u, 0x2e1265u);
        }
        finish = 0x2e1265u;
    }
    frame.pop(finish, edi);
    frame.pop(finish + 1u, esi);
    frame.pop(finish + 2u, ebx);
    frame.ret(finish + 3u, 2);
}

template<class LockFrame>
void find_registry_key(LockFrame &frame) {
    auto &g = frame.gp;
    g[edx] = frame.read(0x2e33f0u, g[ecx] + 8u);
    frame.push(0x2e33f3u, g[esi]);
    g[esi] = frame.read(0x2e33f4u, g[ecx]);
    frame.push(0x2e33f6u, g[edi]);
    g[edi] = frame.read(0x2e33f7u, frame.sp + 0xcu);
    frame.copy(0x2e33fbu, eax, g[edi]);
    frame.at(0x2e33fdu);
    g[eax] = frame.flags.right(g[eax], 4u, 4, false);
    frame.at(0x2e3400u);
    g[eax] = frame.flags.product(g[eax], 0x9e3779b1u);
    frame.at(0x2e3406u);
    g[eax] = frame.flags.logic(g[eax] & g[edx], 4);
    g[ecx] = frame.read(0x2e3408u, g[esi] + g[eax] * 4u);
    frame.test(0x2e340bu, g[ecx]);
    frame.at(0x2e340du);
    if (!frame.flags.zf) {
        frame.at(0x2e340fu);
        do {
            frame.cmp(0x2e3410u, g[ecx], g[edi]);
            frame.at(0x2e3412u);
            if (frame.flags.zf) break;
            frame.adjust_register(0x2e3414u, eax, false);
            frame.at(0x2e3415u);
            g[eax] = frame.flags.logic(g[eax] & g[edx], 4);
            g[ecx] = frame.read(0x2e3417u, g[esi] + g[eax] * 4u);
            frame.test(0x2e341au, g[ecx]);
            frame.at(0x2e341cu);
        } while (!frame.flags.zf);
    }
    if (g[ecx] == 0) frame.copy(0x2e341eu, eax, g[edx] + 1u);
    frame.pop(0x2e3421u, edi);
    frame.pop(0x2e3422u, esi);
    frame.ret(0x2e3423u, 1);
}

template<class LockFrame>
void check_registry_index(LockFrame &frame) {
    auto &g = frame.gp;
    g[edx] = frame.read(0x2e3350u, g[ecx] + 8u);
    g[eax] = frame.read(0x2e3353u, frame.sp + 8u);
    frame.cmp(0x2e3357u, g[eax], g[edx]);
    g[eax] = frame.read(0x2e3359u, frame.sp + 4u);
    frame.at(0x2e335du);
    frame.state.set(ecx, frame.le(), 1);
    frame.write(0x2e3360u, g[eax], frame.state.reg(ecx, 1), 1);
    frame.ret(0x2e3362u, 2);
}

template<class LockFrame>
void read_registry_value(LockFrame &frame) {
    auto &g = frame.gp;
    g[eax] = frame.read(0x2e32e0u, g[ecx] + 8u);
    g[edx] = frame.read(0x2e32e3u, frame.sp + 4u);
    g[ecx] = frame.read(0x2e32e7u, g[ecx]);
    frame.at(0x2e32e9u);
    g[eax] = frame.flags.plus(g[eax], g[edx], 4);
    g[eax] = frame.read(0x2e32ebu, g[ecx] + g[eax] * 4u + 4u);
    frame.ret(0x2e32efu, 1);
}

template<class LockFrame>
void write_registry_value(LockFrame &frame) {
    auto &g = frame.gp;
    g[eax] = frame.read(0x2e3300u, g[ecx] + 8u);
    g[edx] = frame.read(0x2e3303u, frame.sp + 4u);
    g[ecx] = frame.read(0x2e3307u, g[ecx]);
    frame.at(0x2e3309u);
    g[eax] = frame.flags.plus(g[eax], g[edx], 4);
    g[edx] = frame.read(0x2e330bu, frame.sp + 8u);
    frame.write(0x2e330fu, g[ecx] + g[eax] * 4u + 4u, g[edx]);
    frame.ret(0x2e3313u, 2);
}

template<class LockFrame>
bool can_move_registry_slot(LockFrame &frame) {
    auto &g = frame.gp;
    // EAX is the candidate position, EDX its hash, EDI the hole, and ESI
    // the first slot in the cluster that contains the hole.
    frame.cmp(0x2e3496u, g[eax], g[esi]);
    frame.at(0x2e3498u);
    if (!frame.flags.cf) {
        frame.cmp(0x2e349au, g[edx], g[edi]);
        frame.at(0x2e349cu);
        if (!frame.flags.cf && !frame.flags.zf) return false;
    }
    frame.cmp(0x2e349eu, g[eax], g[edi]);
    frame.at(0x2e34a0u);
    if (frame.flags.cf) {
        frame.cmp(0x2e34a2u, g[edx], g[edi]);
        frame.at(0x2e34a4u);
        if (!frame.flags.cf && !frame.flags.zf) return false;
        frame.cmp(0x2e34a6u, g[edx], g[eax]);
        frame.at(0x2e34a8u);
        if (frame.flags.cf || frame.flags.zf) return false;
    }
    frame.cmp(0x2e34aau, g[edx], g[edi]);
    frame.at(0x2e34acu);
    if (frame.flags.cf || frame.flags.zf) return true;
    frame.cmp(0x2e34aeu, g[edx], g[esi]);
    frame.at(0x2e34b0u);
    return !frame.flags.cf;
}

template<class LockFrame>
void remove_registry_slot(LockFrame &frame) {
    auto &g = frame.gp;
    g[eax] = frame.read(0x2e3430u, g[ecx] + 4u);
    frame.push(0x2e3433u, g[ebx]);
    frame.adjust_register(0x2e3434u, eax);
    frame.push(0x2e3435u, g[ebp]);
    frame.write(0x2e3436u, g[ecx] + 4u, g[eax]);
    g[eax] = frame.read(0x2e3439u, g[ecx]);
    frame.push(0x2e343bu, g[esi]);
    frame.push(0x2e343cu, g[edi]);
    g[edi] = frame.read(0x2e343du, frame.sp + 0x14u);
    frame.write(0x2e3441u, g[eax] + g[edi] * 4u, 0);
    g[esi] = frame.read(0x2e3448u, g[ecx] + 8u);
    g[edx] = frame.read(0x2e344bu, g[ecx]);

    // Find the beginning of the occupied cluster before moving its entries.
    frame.copy(0x2e344du, eax, g[esi] + g[edi]);
    frame.at(0x2e3450u);
    g[eax] = frame.flags.logic(g[eax] & g[esi], 4);
    frame.flags.minus(frame.read(0x2e3452u, g[edx] + g[eax] * 4u), 0, 4);
    frame.at(0x2e3456u);
    if (!frame.flags.zf) {
        frame.copy(0x2e3458u, ebx, g[edx]);
        frame.at(0x2e345au);
        do {
            frame.at(0x2e3460u);
            g[eax] = frame.flags.plus(g[eax], g[esi], 4);
            frame.at(0x2e3462u);
            g[eax] = frame.flags.logic(g[eax] & g[esi], 4);
            frame.flags.minus(frame.read(0x2e3464u, g[ebx] + g[eax] * 4u), 0, 4);
            frame.at(0x2e3468u);
        } while (!frame.flags.zf);
    }
    frame.adjust_register(0x2e346au, eax, false);
    frame.at(0x2e346bu);
    g[eax] = frame.flags.logic(g[eax] & g[esi], 4);
    frame.write(0x2e346du, frame.sp + 0x14u, g[eax]);

    frame.copy(0x2e3471u, eax, g[edi] + 1u);
    frame.at(0x2e3474u);
    g[eax] = frame.flags.logic(g[eax] & g[esi], 4);
    frame.flags.minus(frame.read(0x2e3476u, g[edx] + g[eax] * 4u), 0, 4);
    frame.at(0x2e347au);
    if (!frame.flags.zf) {
        frame.at(0x2e347cu);
        do {
            g[ebx] = frame.read(0x2e3480u, g[ecx]);
            g[ebp] = frame.read(0x2e3482u, g[ebx] + g[eax] * 4u);
            frame.copy(0x2e3485u, edx, g[ebp]);
            frame.at(0x2e3487u);
            g[edx] = frame.flags.right(g[edx], 4u, 4, false);
            frame.at(0x2e348au);
            g[edx] = frame.flags.product(g[edx], 0x9e3779b1u);
            frame.at(0x2e3490u);
            g[edx] = frame.flags.logic(g[edx] & g[esi], 4);
            g[esi] = frame.read(0x2e3492u, frame.sp + 0x14u);
            if (can_move_registry_slot(frame)) {
                frame.write(0x2e34b2u, g[ebx] + g[edi] * 4u, g[ebp]);
                g[edx] = frame.read(0x2e34b5u, g[ecx] + 8u);
                g[esi] = frame.read(0x2e34b8u, g[ecx]);
                frame.copy(0x2e34bau, ebx, g[edx] + g[eax]);
                frame.at(0x2e34bdu);
                g[edx] = frame.flags.plus(g[edx], g[edi], 4);
                g[edi] = frame.read(0x2e34bfu, g[esi] + g[ebx] * 4u + 4u);
                frame.write(0x2e34c3u, g[esi] + g[edx] * 4u + 4u, g[edi]);
                g[edx] = frame.read(0x2e34c7u, g[ecx]);
                frame.write(0x2e34c9u, g[edx] + g[eax] * 4u, 0);
                frame.copy(0x2e34d0u, edi, g[eax]);
            }
            g[esi] = frame.read(0x2e34d2u, g[ecx] + 8u);
            g[edx] = frame.read(0x2e34d5u, g[ecx]);
            frame.adjust_register(0x2e34d7u, eax, false);
            frame.at(0x2e34d8u);
            g[eax] = frame.flags.logic(g[eax] & g[esi], 4);
            frame.flags.minus(frame.read(0x2e34dau, g[edx] + g[eax] * 4u), 0, 4);
            frame.at(0x2e34deu);
        } while (!frame.flags.zf);
    }
    frame.pop(0x2e34e0u, edi);
    frame.pop(0x2e34e1u, esi);
    frame.pop(0x2e34e2u, ebp);
    frame.pop(0x2e34e3u, ebx);
    frame.ret(0x2e34e4u, 1);
}

template<class LockFrame>
void insert_registry_slot(LockFrame &frame) {
    auto &g = frame.gp;
    frame.push(0x2e3370u, g[ebx]);
    frame.push(0x2e3371u, g[ebp]);
    frame.push(0x2e3372u, g[esi]);
    frame.copy(0x2e3373u, esi, g[ecx]);
    g[ecx] = frame.read(0x2e3375u, g[esi] + 4u);
    g[eax] = frame.read(0x2e3378u, g[esi] + 8u);
    frame.at(0x2e337bu);
    g[ecx] = frame.flags.shift(g[ecx], 1u, 4);
    frame.cmp(0x2e337du, g[ecx], g[eax]);
    frame.push(0x2e337fu, g[edi]);
    frame.at(0x2e3380u);
    if (!frame.le()) {
        frame.copy(0x2e3382u, edx, g[eax] + g[eax] + 2u);
        frame.push(0x2e3386u, g[edx]);
        frame.copy(0x2e3387u, ecx, g[esi]);
        frame.call(0x2e3389u, 0x2e3550u, 0x2e338eu);
    }
    g[edi] = frame.read(0x2e338eu, frame.sp + 0x14u);
    g[edx] = frame.read(0x2e3392u, g[esi] + 8u);
    g[ecx] = frame.read(0x2e3395u, g[esi]);
    frame.copy(0x2e3397u, eax, g[edi]);
    frame.at(0x2e3399u);
    g[eax] = frame.flags.right(g[eax], 4u, 4, false);
    frame.at(0x2e339cu);
    g[eax] = frame.flags.product(g[eax], 0x9e3779b1u);
    frame.at(0x2e33a2u);
    g[eax] = frame.flags.logic(g[eax] & g[edx], 4);
    frame.flags.minus(frame.read(0x2e33a4u, g[ecx] + g[eax] * 4u), 0, 4);
    frame.at(0x2e33a8u);
    if (!frame.flags.zf) {
        frame.at(0x2e33aau);
        do {
            frame.flags.minus(frame.read(0x2e33b0u, g[ecx] + g[eax] * 4u), g[edi], 4);
            frame.at(0x2e33b3u);
            if (frame.flags.zf) break;
            g[ebx] = frame.read(0x2e33b5u, g[esi]);
            frame.adjust_register(0x2e33b7u, eax, false);
            frame.at(0x2e33b8u);
            g[eax] = frame.flags.logic(g[eax] & g[edx], 4);
            frame.flags.minus(frame.read(0x2e33bau, g[ebx] + g[eax] * 4u), 0, 4);
            frame.at(0x2e33beu);
        } while (!frame.flags.zf);
    }
    g[ebp] = frame.read(0x2e33c0u, g[ecx] + g[eax] * 4u);
    g[ebx] = frame.read(0x2e33c3u, g[esi] + 4u);
    frame.at(0x2e33c6u);
    g[edx] = frame.flags.logic(0, 4);
    frame.cmp(0x2e33c8u, g[ebp], g[edi]);
    frame.at(0x2e33cau);
    frame.state.set(edx, !frame.flags.zf, 1);
    frame.at(0x2e33cdu);
    g[ebx] = frame.flags.plus(g[ebx], g[edx], 4);
    frame.write(0x2e33cfu, g[esi] + 4u, g[ebx]);
    frame.write(0x2e33d2u, g[ecx] + g[eax] * 4u, g[edi]);
    g[ecx] = frame.read(0x2e33d5u, g[esi] + 8u);
    g[edx] = frame.read(0x2e33d8u, g[esi]);
    frame.pop(0x2e33dau, edi);
    frame.pop(0x2e33dbu, esi);
    frame.at(0x2e33dcu);
    g[ecx] = frame.flags.plus(g[ecx], g[eax], 4);
    g[eax] = frame.read(0x2e33deu, frame.sp + 0x10u);
    frame.pop(0x2e33e2u, ebp);
    frame.write(0x2e33e3u, g[edx] + g[ecx] * 4u + 4u, g[eax]);
    frame.pop(0x2e33e7u, ebx);
    frame.ret(0x2e33e8u, 2);
}

template<class LockFrame>
void copy_registry_name(LockFrame &frame) {
    auto &g = frame.gp;
    frame.push(0x2e2e90u, g[esi]);
    frame.push(0x2e2e91u, g[edi]);
    g[edi] = frame.read(0x2e2e92u, frame.sp + 0xcu);
    frame.copy(0x2e2e96u, eax, g[edi]);
    frame.copy(0x2e2e98u, edx, g[eax] + 1u);
    frame.at(0x2e2e9bu);
    do {
        frame.state.set(ecx, frame.read(0x2e2ea0u, g[eax], 1), 1);
        frame.adjust_register(0x2e2ea2u, eax, false);
        frame.test(0x2e2ea3u, frame.state.reg(ecx, 1), 1);
        frame.at(0x2e2ea5u);
    } while (!frame.flags.zf);
    g[ecx] = frame.read(0x2e2ea7u, 0x48c938u);
    frame.at(0x2e2eadu);
    g[eax] = frame.flags.minus(g[eax], g[edx], 4);
    g[edx] = frame.read(0x2e2eafu, g[ecx]);
    frame.push(0x2e2eb1u, 0x11u);
    frame.adjust_register(0x2e2eb3u, eax, false);
    frame.push(0x2e2eb4u, g[eax]);
    frame.virtual_call(0x2e2eb5u, g[edx], 0x2e2eb7u);
    frame.copy(0x2e2eb7u, esi, g[eax]);
    frame.copy(0x2e2eb9u, ecx, g[edi]);
    frame.at(0x2e2ebbu);
    g[esi] = frame.flags.minus(g[esi], g[edi], 4);
    frame.at(0x2e2ebdu);
    do {
        frame.state.set(edx, frame.read(0x2e2ec0u, g[ecx], 1), 1);
        frame.write(0x2e2ec2u, g[esi] + g[ecx], frame.state.reg(edx, 1), 1);
        frame.adjust_register(0x2e2ec5u, ecx, false);
        frame.test(0x2e2ec6u, frame.state.reg(edx, 1), 1);
        frame.at(0x2e2ec8u);
    } while (!frame.flags.zf);
    frame.pop(0x2e2ecau, edi);
    frame.pop(0x2e2ecbu, esi);
    frame.ret(0x2e2eccu);
}

template<class LockFrame>
void release_raw_name(LockFrame &frame) {
    auto &g = frame.gp;
    frame.push(0x149c40u, g[esi]);
    g[esi] = frame.read(0x149c41u, frame.sp + 8u);
    frame.test(0x149c45u, g[esi]);
    frame.at(0x149c47u);
    if (!frame.flags.zf) {
        g[ecx] = frame.read(0x149c49u, 0x48606cu);
        frame.copy(0x149c4fu, eax, g[ecx] + 0x4340u);
        frame.cmp(0x149c55u, g[eax], g[esi]);
        frame.at(0x149c57u);
        if (frame.le()) {
            frame.copy(0x149c59u, eax, g[ecx] + 0xf0340u);
            frame.cmp(0x149c5fu, g[eax], g[esi]);
            frame.at(0x149c61u);
            if (!frame.lt()) {
                g[eax] = frame.read(0x149c65u, g[ecx]);
                frame.push(0x149c67u, g[esi]);
                frame.virtual_call(0x149c68u, g[eax] + 4u, 0x149c6bu);
                frame.pop(0x149c6bu, esi);
                frame.ret(0x149c6cu, 1);
                return;
            }
            frame.at(0x149c63u);
        }
        g[ecx] = frame.read(0x149c6fu, 0x486068u);
        frame.copy(0x149c75u, eax, g[ecx] + 0x30u);
        frame.cmp(0x149c78u, g[eax], g[esi]);
        frame.at(0x149c7au);
        if (frame.le()) {
            frame.copy(0x149c7cu, eax, g[ecx] + 0x15030u);
            frame.cmp(0x149c82u, g[eax], g[esi]);
            frame.at(0x149c84u);
            if (!frame.lt()) {
                g[edx] = frame.read(0x149c88u, g[ecx]);
                frame.push(0x149c8au, g[esi]);
                frame.virtual_call(0x149c8bu, g[edx] + 4u, 0x149c8eu);
                frame.pop(0x149c8eu, esi);
                frame.ret(0x149c8fu, 1);
                return;
            }
            frame.at(0x149c86u);
        }
        g[ecx] = frame.read(0x149c92u, 0x486070u);
        g[eax] = frame.read(0x149c98u, g[ecx] + 0x18u);
        frame.cmp(0x149c9bu, g[eax], g[esi]);
        frame.at(0x149c9du);
        if (frame.le()) {
            g[edx] = frame.read(0x149c9fu, g[ecx] + 0x1cu);
            frame.at(0x149ca2u);
            g[eax] = frame.flags.plus(g[eax], g[edx], 4);
            frame.cmp(0x149ca4u, g[eax], g[esi]);
            frame.at(0x149ca6u);
            if (!frame.lt()) {
                g[eax] = frame.read(0x149c65u, g[ecx]);
                frame.push(0x149c67u, g[esi]);
                frame.virtual_call(0x149c68u, g[eax] + 4u, 0x149c6bu);
                frame.pop(0x149c6bu, esi);
                frame.ret(0x149c6cu, 1);
                return;
            }
        }
        frame.call(0x149ca8u, 0x149930u, 0x149cadu);
        g[edx] = frame.read(0x149cadu, g[eax]);
        frame.copy(0x149cafu, ecx, g[eax]);
        frame.push(0x149cb1u, g[esi]);
        frame.virtual_call(0x149cb2u, g[edx] + 4u, 0x149cb5u);
    }
    frame.pop(0x149cb5u, esi);
    frame.ret(0x149cb6u, 1);
}

template<class LockFrame>
void release_tagged_name(LockFrame &frame) {
    auto &g = frame.gp;
    g[eax] = frame.read(0x2331a0u, frame.sp + 4u);
    frame.push(0x2331a4u, g[esi]);
    g[esi] = frame.read(0x2331a5u, g[eax] - 8u);
    frame.at(0x2331a8u);
    g[eax] = frame.flags.plus(g[eax], 0xfffffff0u, 4);
    frame.push(0x2331abu, g[esi]);
    g[esi] = frame.read(0x2331acu, g[eax] + 4u);
    frame.at(0x2331afu);
    g[esi] = frame.flags.plus(g[esi], 0x10u, 4);
    frame.push(0x2331b2u, g[esi]);
    frame.write(0x2331b3u, g[eax], 0xdeadbeefu);
    g[edx] = frame.read(0x2331b9u, g[ecx]);
    frame.push(0x2331bbu, g[eax]);
    frame.virtual_call(0x2331bcu, g[edx] + 0x14u, 0x2331bfu);
    frame.pop(0x2331bfu, esi);
    frame.ret(0x2331c0u, 1);
}

inline bool owns(std::uint32_t entry) {
    switch (entry) {
    case set_object_lock: case set_registry_name: case 0x2e33f0u: case 0x2e3350u:
    case 0x2e32e0u: case 0x2e3300u: case 0x2e3430u: case 0x2e3370u: case 0x2e2e90u:
    case native_tu15_base_lock_growth_frame::grow: case native_tu15_base_lock_growth_frame::fill:
    case 0x149c40u: case 0x2331a0u: case native_tu15_sized_release_frame::router:
    case native_tu15_sized_release_frame::primary_pool:
        return true;
    default:
        return false;
    }
}

template<class State, class Dispatch>
void run(State &state, std::uint32_t entry, const Dispatch &dispatch) {
    const auto route = [&](auto &live, auto target, auto site, bool tail) {
        if (owns(target)) native_tu15_base_lock_frame::run(live, target, dispatch);
        else dispatch(live, target, site, tail);
    };
    Frame frame{state, route, 0u};
    switch (entry) {
    case set_object_lock: write_object_lock_flag(frame); return;
    case set_registry_name: update_registry(frame); return;
    case 0x2e33f0u: find_registry_key(frame); return;
    case 0x2e3350u: check_registry_index(frame); return;
    case 0x2e32e0u: read_registry_value(frame); return;
    case 0x2e3300u: write_registry_value(frame); return;
    case 0x2e3430u: remove_registry_slot(frame); return;
    case 0x2e3370u: insert_registry_slot(frame); return;
    case 0x2e2e90u: copy_registry_name(frame); return;
    case native_tu15_base_lock_growth_frame::grow: native_tu15_base_lock_growth_frame::grow_table(frame); return;
    case native_tu15_base_lock_growth_frame::fill: native_tu15_base_lock_growth_frame::fill_keys(frame); return;
    case 0x149c40u: release_raw_name(frame); return;
    case 0x2331a0u: release_tagged_name(frame); return;
    case native_tu15_sized_release_frame::router: native_tu15_sized_release_frame::release(frame); return;
    case native_tu15_sized_release_frame::primary_pool: native_tu15_sized_release_frame::release_to_pool(frame); return;
    default: throw std::logic_error("Unknown native TU1.5 base-lock owner");
    }
}
} // namespace halo2::native_tu15_base_lock_frame
