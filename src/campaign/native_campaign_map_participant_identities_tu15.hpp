#pragma once

#include "campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp"

namespace halo2::native_campaign_map_participant_identities_tu15 {
using namespace native_campaign_ai_behavior_score_detail;

inline constexpr Word players = 0x4f54f0u;
inline constexpr Word player_pool = 0x4f54f4u;
inline constexpr Word slots = 16u;
inline constexpr Word key_bytes = 6u;
inline constexpr Word none = 0xffffffffu;

inline bool smaller(const Frame &s) { return s.flags.sf != s.flags.of; }

inline bool cold_pool(const Frame &s) {
    const auto pool = r(s.memory, player_pool, 4u);
    return std::bit_cast<std::int32_t>(r(s.memory, pool + 0x38u, 4u)) <= 0;
}

inline void copy_keys(Frame &s, Word site) {
    auto &count = s.gp[1];
    auto &source = s.gp[6];
    auto &destination = s.gp[7];
    const Word stride = s.other_flags & 0x400u ? 0xfffffffcu : 4u;
    s.at(site);
    while (count) {
        const auto value = r(s.memory, source, 4u);
        const auto commit = [&] {
            source += stride;
            destination += stride;
            --count;
        };
        if (s.observe) {
            const SourcePhysicsContactRecordObserver after = [&](const auto &store) { commit();s.observe(store); };
            w(s.memory, after, site, destination, 4u, value);
        } else {
            w(s.memory, {}, site, destination, 4u, value);
            commit();
        }
        s.at(site);
    }
}

inline void compare_keys(Frame &s, Word site) {
    auto &count = s.gp[1];
    auto &source = s.gp[6];
    auto &destination = s.gp[7];
    const Word stride = s.other_flags & 0x400u ? 0xfffffffeu : 2u;
    s.at(site);
    do {
        const auto left = r(s.memory, source, 2u);
        s.flags.minus(left, r(s.memory, destination, 2u), 2u);
        source += stride;
        destination += stride;
        --count;
        if (!s.flags.zf || !count)
            break;
        s.at(site);
    } while (true);
}

inline void restore(Frame &s, Word first, Word local_size, Word continuation, Word arguments) {
    s.gp[7] = s.pop_word(first);
    s.gp[6] = s.pop_word(first + 1u);
    s.gp[5] = s.pop_word(first + 2u);
    s.gp[3] = s.pop_word(first + 3u);
    s.at(first + 4u);
    s.gp[4] = s.flags.plus(s.gp[4], local_size, 4u);
    s.finish(first + (local_size == 0xcu ? 7u : 10u), continuation, arguments);
}

inline bool same_local_key(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    edx = s.read(0x14f434u, players);
    flags.minus(eax & 0xffu, s.read(0x14f43au, edx + 0x90u, 1u), 1u);
    s.at(0x14f440u);
    if (!flags.zf)
        return false;
    s.at(0x14f442u);
    flags.logic(eax & 0xffu, 1u);
    s.at(0x14f444u);
    if (!flags.zf) {
        s.at(0x14f446u);
        ecx = 3u;
        s.at(0x14f44bu);
        edi = edx + 0x91u;
        s.at(0x14f451u);
        esi = ebp;
        s.at(0x14f453u);
        eax = flags.logic(0u, 4u);
        compare_keys(s, 0x14f455u);
        s.at(0x14f458u);
        if (!flags.zf)
            return false;
    }
    ecx = s.read(0x14f45au, esp + 0x14u);
    flags.minus(ecx, s.read(0x14f45eu, edx + 0x98u), 4u);
    s.at(0x14f464u);
    return flags.zf;
}

inline void find_local_key(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    edx = s.read(0x14f3f0u, players);
    ecx = s.read(0x14f3f6u, edx + 0x2cu);
    s.at(0x14f3f9u);
    eax = flags.logic(0u, 4u);
    s.store(0x14f3fbu, esp + 0x18u, ecx);
    s.at(0x14f3ffu);
    edx = flags.plus(edx, 0x30u, 4u);
    do {
        s.at(0x14f402u);
        ecx = eax;
        s.at(0x14f404u);
        esi = 1u;
        s.at(0x14f409u);
        esi = flags.shift(esi, ecx, 4u);
        ecx = s.read(0x14f40bu, esp + 0x18u);
        s.at(0x14f40fu);
        flags.logic(ecx & esi, 4u);
        s.at(0x14f411u);
        if (!flags.zf) {
            s.at(0x14f413u);
            ecx = 3u;
            s.at(0x14f418u);
            edi = edx;
            s.at(0x14f41au);
            esi = ebp;
            s.at(0x14f41cu);
            ebx = flags.logic(0u, 4u);
            compare_keys(s, 0x14f41eu);
            s.at(0x14f421u);
            if (flags.zf)
                s.store(0x14f423u, esp + 0x14u, eax);
        }
        s.at(0x14f427u);
        eax = flags.increment(eax, 4u, false);
        s.at(0x14f428u);
        edx = flags.plus(edx, key_bytes, 4u);
        s.at(0x14f42bu);
        flags.minus(eax, slots, 4u);
        s.at(0x14f42eu);
    } while (smaller(s));
    s.set(0, s.read(0x14f430u, esp + 0x13u, 1u), 1u);
}

inline void publish_local_key(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    ebp = s.read(0x14f46au, player_pool);
    s.at(0x14f470u);
    ebx = flags.logic(none, 4u);
    s.at(0x14f473u);
    edx = ebx + 1u;
    s.at(0x14f476u);
    flags.logic(edx, 4u);
    s.at(0x14f478u);
    esi = s.read(0x14f47au, ebp + 0x38u);
    s.at(0x14f47du);
    flags.minus(edx, esi, 4u);
    s.at(0x14f47fu);
    if (smaller(s))
        throw std::runtime_error("Map startup local-machine selection reached a populated player pool");
    s.set(1, s.read(0x14f49fu, esp + 0x13u, 1u), 1u);
    eax = s.read(0x14f4a3u, players);
    edx = s.read(0x14f4a8u, esp + 0x14u);
    s.at(0x14f4acu);
    w(s.memory, s.observe, 0x14f4acu, eax + 0x90u, 1u, ecx);
    s.at(0x14f4b2u);
    flags.logic(ecx & 0xffu, 1u);
    s.store(0x14f4b4u, eax + 0x98u, edx);
    s.at(0x14f4bau);
    ecx = eax + 0x91u;
    s.at(0x14f4c0u);
    if (!flags.zf) {
        s.at(0x14f4c6u);
        edx = ecx;
        ecx = s.read(0x14f4c8u, esp + 0x20u);
        esi = s.read(0x14f4ccu, ecx);
        s.store(0x14f4ceu, edx, esi);
        s.set(1, s.read(0x14f4d0u, ecx + 4u, 2u), 2u);
        s.at(0x14f4d4u);
        w(s.memory, s.observe, 0x14f4d4u, edx + 4u, 2u, ecx);
        s.at(0x14f4d8u);
    } else {
        s.at(0x14f57cu);
        edx = flags.logic(0u, 4u);
        s.store(0x14f57eu, ecx, edx);
        s.at(0x14f580u);
        w(s.memory, s.observe, 0x14f580u, ecx + 4u, 2u, edx);
    }
    flags.minus(s.read(0x14f584u, eax + 0x98u), none, 4u);
    s.at(0x14f58bu);
    if (!flags.zf) {
        ebx = s.read(0x14f58du, player_pool);
        s.at(0x14f593u);
        ebp = flags.logic(none, 4u);
        s.at(0x14f596u);
        eax = ebp + 1u;
        s.at(0x14f599u);
        flags.logic(eax, 4u);
        s.at(0x14f59bu);
        esi = s.read(0x14f59du, ebx + 0x38u);
        s.at(0x14f5a0u);
        flags.minus(eax, esi, 4u);
        s.at(0x14f5a2u);
        if (smaller(s))
            throw std::runtime_error("Map startup local-machine publication reached a populated player pool");
    }
}

inline void select_local_key(Frame &s, Word continuation) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    s.at(0x14f3d0u);
    esp = flags.minus(esp, 0xcu, 4u);
    s.push_word(0x14f3d3u, ebx);
    s.push_word(0x14f3d4u, ebp);
    ebp = s.read(0x14f3d5u, esp + 0x18u);
    s.at(0x14f3d9u);
    flags.logic(ebp, 4u);
    s.at(0x14f3dbu);
    s.set(0, !flags.zf, 1u);
    s.at(0x14f3deu);
    flags.logic(ebp, 4u);
    s.push_word(0x14f3e0u, esi);
    s.push_word(0x14f3e1u, edi);
    s.at(0x14f3e2u);
    w(s.memory, s.observe, 0x14f3e2u, esp + 0x13u, 1u, eax);
    s.store(0x14f3e6u, esp + 0x14u, none);
    s.at(0x14f3eeu);
    if (!flags.zf)
        find_local_key(s);
    if (!same_local_key(s))
        publish_local_key(s);
    restore(s, 0x14f5cbu, 0xcu, continuation, 4u);
}

inline void map_old_keys(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    s.at(0x14f1bcu);
    do {
        s.at(0x14f1c0u);
        ecx = ebx;
        s.at(0x14f1c2u);
        eax = 1u;
        s.at(0x14f1c7u);
        eax = flags.shift(eax, ecx, 4u);
        ecx = s.read(0x14f1c9u, esp + 0x14u);
        s.at(0x14f1cdu);
        flags.logic(ecx & eax, 4u);
        s.at(0x14f1cfu);
        if (!flags.zf) {
            edx = s.read(0x14f1d1u, esp + 0xc0u);
            s.at(0x14f1d8u);
            eax = flags.logic(0u, 4u);
            s.at(0x14f1dau);
            for (;;) {
                s.at(0x14f1e0u);
                ecx = eax;
                s.at(0x14f1e2u);
                esi = 1u;
                s.at(0x14f1e7u);
                esi = flags.shift(esi, ecx, 4u);
                flags.logic(s.read(0x14f1e9u, esp + 0xbcu) & esi, 4u);
                s.at(0x14f1f0u);
                if (!flags.zf) {
                    edi = s.read(0x14f1f2u, esp + 0x10u);
                    s.at(0x14f1f6u);
                    ecx = 3u;
                    s.at(0x14f1fbu);
                    esi = edx;
                    s.at(0x14f1fdu);
                    ebp = flags.logic(0u, 4u);
                    compare_keys(s, 0x14f1ffu);
                    s.at(0x14f202u);
                    if (flags.zf) {
                        s.store(0x14f20fu, esp + ebx * 4u + 0x18u, eax);
                        break;
                    }
                }
                s.at(0x14f204u);
                eax = flags.increment(eax, 4u, false);
                s.at(0x14f205u);
                edx = flags.plus(edx, key_bytes, 4u);
                s.at(0x14f208u);
                flags.minus(eax, slots, 4u);
                s.at(0x14f20bu);
                if (!smaller(s)) {
                    s.at(0x14f20du);
                    break;
                }
            }
        }
        ecx = s.read(0x14f213u, esp + 0x10u);
        s.at(0x14f217u);
        ebx = flags.increment(ebx, 4u, false);
        s.at(0x14f218u);
        ecx = flags.plus(ecx, key_bytes, 4u);
        s.at(0x14f21bu);
        flags.minus(ebx, slots, 4u);
        s.store(0x14f21eu, esp + 0x10u, ecx);
        s.at(0x14f222u);
    } while (smaller(s));
}

inline void publish_machine_table(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    ebx = s.read(0x14f224u, player_pool);
    s.at(0x14f22au);
    esi = ebx;
    s.at(0x14f22cu);
    edi = flags.logic(none, 4u);
    s.at(0x14f22fu);
    s.at(0x14f230u);
    eax = edi + 1u;
    s.at(0x14f233u);
    flags.logic(eax, 4u);
    s.at(0x14f235u);
    edi = s.read(0x14f237u, esi + 0x38u);
    s.at(0x14f23au);
    flags.minus(eax, edi, 4u);
    s.at(0x14f23cu);
    if (smaller(s))
        throw std::runtime_error("Map startup machine remapping reached a populated player pool");
    ebp = s.read(0x14f260u, players);
    ecx = s.read(0x14f266u, esp + 0xbcu);
    esi = s.read(0x14f26du, esp + 0xc0u);
    s.store(0x14f274u, ebp + 0x2cu, ecx);
    s.at(0x14f277u);
    edi = ebp + 0x30u;
    s.at(0x14f27au);
    ecx = 24u;
    copy_keys(s, 0x14f27fu);
    s.at(0x14f281u);
    eax = flags.logic(none, 4u);
    s.at(0x14f284u);
    eax = flags.increment(eax, 4u, false);
    s.at(0x14f285u);
    esi = s.read(0x14f287u, ebx + 0x38u);
    s.at(0x14f28au);
    flags.minus(eax, esi, 4u);
    s.at(0x14f28cu);
    if (smaller(s))
        throw std::runtime_error("Map startup machine table changed to a populated player pool");
}

inline void remap_local_key(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    s.set(0, s.read(0x14f2b0u, ebp + 0x90u, 1u), 1u);
    s.at(0x14f2b6u);
    flags.logic(eax & 0xffu, 1u);
    s.at(0x14f2b8u);
    if (flags.zf) {
        restore(s, 0x14f3c2u, 0xa8u, 0x13a94au, 8u);
        return;
    }
    edx = s.read(0x14f2beu, esp + 0xc0u);
    s.at(0x14f2c5u);
    eax = flags.logic(0u, 4u);
    do {
        s.at(0x14f2c7u);
        ecx = eax;
        s.at(0x14f2c9u);
        esi = 1u;
        s.at(0x14f2ceu);
        esi = flags.shift(esi, ecx, 4u);
        ecx = s.read(0x14f2d0u, esp + 0xbcu);
        s.at(0x14f2d7u);
        flags.logic(ecx & esi, 4u);
        s.at(0x14f2d9u);
        if (!flags.zf) {
            s.at(0x14f2dbu);
            ecx = 3u;
            s.at(0x14f2e0u);
            edi = ebp + 0x91u;
            s.at(0x14f2e6u);
            esi = edx;
            s.at(0x14f2e8u);
            ebx = flags.logic(0u, 4u);
            compare_keys(s, 0x14f2eau);
            s.at(0x14f2edu);
            if (flags.zf) {
                s.at(0x14f395u);
                flags.minus(eax, none, 4u);
                s.at(0x14f398u);
                flags.minus(s.read(0x14f39au, ebp + 0x98u), none, 4u);
                s.at(0x14f3a1u);
                if (flags.zf) {
                    s.at(0x14f3a3u);
                    ebp = flags.plus(ebp, 0x91u, 4u);
                    s.push_word(0x14f3a9u, ebp);
                    s.push_word(0x14f3aau, 0x14f3afu);
                    select_local_key(s, 0x14f3afu);
                    restore(s, 0x14f3afu, 0xa8u, 0x13a94au, 8u);
                } else {
                    s.store(0x14f3bcu, ebp + 0x98u, eax);
                    restore(s, 0x14f3c2u, 0xa8u, 0x13a94au, 8u);
                }
                return;
            }
        }
        s.at(0x14f2f3u);
        eax = flags.increment(eax, 4u, false);
        s.at(0x14f2f4u);
        edx = flags.plus(edx, key_bytes, 4u);
        s.at(0x14f2f7u);
        flags.minus(eax, slots, 4u);
        s.at(0x14f2fau);
    } while (smaller(s));
    restore(s, 0x14f2fcu, 0xa8u, 0x13a94au, 8u);
}

inline void remap_machine_table(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    s.at(0x14f180u);
    esp = flags.minus(esp, 0xa8u, 4u);
    eax = s.read(0x14f186u, players);
    ecx = s.read(0x14f18bu, eax + 0x2cu);
    s.push_word(0x14f18eu, ebx);
    s.push_word(0x14f18fu, ebp);
    s.push_word(0x14f190u, esi);
    s.push_word(0x14f191u, edi);
    s.store(0x14f192u, esp + 0x14u, ecx);
    s.at(0x14f196u);
    esi = eax + 0x30u;
    s.at(0x14f199u);
    ecx = 24u;
    s.at(0x14f19eu);
    edi = esp + 0x58u;
    copy_keys(s, 0x14f1a2u);
    s.at(0x14f1a4u);
    eax = flags.logic(none, 4u);
    s.at(0x14f1a7u);
    ecx = slots;
    s.at(0x14f1acu);
    edi = esp + 0x18u;
    s.at(0x14f1b0u);
    edx = esp + 0x58u;
    do {
        s.store(0x14f1b4u, edi, eax);
        edi += 4u;
        --ecx;
    } while (ecx);
    s.at(0x14f1b6u);
    ebx = flags.logic(0u, 4u);
    s.store(0x14f1b8u, esp + 0x10u, edx);
    map_old_keys(s);
    publish_machine_table(s);
    remap_local_key(s);
}
} // namespace halo2::native_campaign_map_participant_identities_tu15
