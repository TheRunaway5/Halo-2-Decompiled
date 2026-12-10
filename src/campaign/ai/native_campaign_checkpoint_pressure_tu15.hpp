#pragma once

#include "native_campaign_ai_behavior_score_frame_tu15.hpp"
#include "physics/runtime/native_tu15_world_pressure_2335b0.hpp"

namespace halo2::native_campaign_checkpoint_pressure_tu15 {
using namespace native_campaign_ai_behavior_score_detail;
namespace metric = native_pool_pressure_metric;

inline bool less(const Frame &s) { return s.flags.sf != s.flags.of; }
inline bool at_most(const Frame &s) { return less(s) || s.flags.zf; }

inline void pool_usage(Frame &s) {
    struct SelectedFrame : physics_world_runtime_detail::WorldState {
        using WorldState::WorldState;
        const bool selected_observation_pcs = true;
    };
    SelectedFrame child{s.memory, s.observe, s.services, s.image};
    child.load(s.save());
    try {
        if (!native_world_pressure_2335b0::run(child))
            throw std::runtime_error("Checkpoint pressure requires its native pool-usage owner");
    } catch (...) {
        s.load(child.save());
        throw;
    }
    s.load(child.save());
}

inline void usage_level(Frame &s, Word continuation) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    eax = s.read(0x149ad0u, 0x486074u);
    s.push_word(0x149ad5u, ebx);
    s.push_word(0x149ad6u, edi);
    s.at(0x149ad7u);
    edi = flags.logic(0u, 4u);
    s.at(0x149ad9u);
    flags.logic(eax, 4u);
    s.at(0x149adbu);
    if (!flags.zf) {
        ecx = s.read(0x149addu, eax + 0x20u);
        s.at(0x149ae0u);
        flags.logic(ecx, 4u);
        s.at(0x149ae2u);
        if (!at_most(s)) {
            s.at(0x149ae4u);
            edi = 3u;
        }
    }
    eax = s.read(0x149ae9u, 0x486070u);
    s.at(0x149aeeu);
    ebx = flags.logic(0u, 4u);
    s.at(0x149af0u);
    flags.logic(eax, 4u);
    s.at(0x149af2u);
    if (!flags.zf) {
        ecx = s.read(0x149af4u, eax + 0x20u);
        s.at(0x149af7u);
        flags.logic(ecx, 4u);
        s.at(0x149af9u);
        if (!at_most(s)) {
            s.at(0x149afbu);
            ebx = 3u;
        }
    }
    eax = s.read(0x149b00u, 0x48606cu);
    s.at(0x149b05u);
    flags.logic(eax, 4u);
    s.at(0x149b07u);
    if (flags.zf) {
        s.at(0x149b69u);
        eax = flags.logic(0u, 4u);
    } else {
        s.xmm[0] = metric::convert(s.xmm[0], s.read(0x149b09u, eax + 0xf0340u));
        s.xmm[0] = metric::scale(s.xmm[0], s.read(0x149b11u, 0x46a144u));
        s.xmm[1] = s.scalar(0x149b19u, 0x456910u);
        s.at(0x149b21u);
        flags.scalar_compare(s.xmm[1], s.xmm[0], false);
        s.push_word(0x149b24u, esi);
        s.at(0x149b25u);
        esi = 3u;
        s.at(0x149b2au);
        if (!flags.cf && !flags.zf) {
            s.push_word(0x149b2cu, 0x149b31u);
            pool_usage(s);
            s.xmm[1] = s.scalar(0x149b31u, 0x46a140u);
            s.at(0x149b39u);
            flags.scalar_compare(s.xmm[1], s.xmm[0], false);
            s.at(0x149b3cu);
            if (!flags.cf && !flags.zf) {
                s.xmm[1] = s.scalar(0x149b3eu, 0x46a13cu);
                s.at(0x149b46u);
                flags.scalar_compare(s.xmm[1], s.xmm[0], false);
                s.at(0x149b49u);
                esi = 2u;
                s.at(0x149b4eu);
                if (!flags.cf && !flags.zf) {
                    s.xmm[1] = s.scalar(0x149b50u, 0x46a138u);
                    s.at(0x149b58u);
                    flags.scalar_compare(s.xmm[1], s.xmm[0], false);
                    s.at(0x149b5bu);
                    esi = 1u;
                    s.at(0x149b60u);
                    if (!flags.cf && !flags.zf) {
                        s.at(0x149b62u);
                        esi = flags.logic(0u, 4u);
                    }
                }
            }
        }
        s.at(0x149b64u);
        eax = esi;
        esi = s.pop_word(0x149b66u);
        s.at(0x149b67u);
    }
    s.at(0x149b6bu);
    flags.minus(eax, edi, 4u);
    s.at(0x149b6du);
    ecx = eax;
    s.at(0x149b6fu);
    if (at_most(s))
        ecx = edi;
    s.at(0x149b72u);
    flags.minus(ebx, ecx, 4u);
    s.at(0x149b74u);
    if (!at_most(s)) {
        edi = s.pop_word(0x149b76u);
        s.at(0x149b77u);
        eax = ebx;
        ebx = s.pop_word(0x149b79u);
        s.finish(0x149b7au, continuation);
        return;
    }
    s.at(0x149b7bu);
    flags.minus(eax, edi, 4u);
    s.at(0x149b7du);
    if (at_most(s)) {
        s.at(0x149b7fu);
        eax = edi;
    }
    edi = s.pop_word(0x149b81u);
    ebx = s.pop_word(0x149b82u);
    s.finish(0x149b83u, continuation);
}

inline void call_level(Frame &s, Word site, Word continuation) {
    s.push_word(site, continuation);
    usage_level(s, continuation);
}

inline void write_byte(Frame &s, Word pc, Word address, Word value) {
    s.at(pc);
    w(s.memory, s.observe, pc, address, 1u, value);
}

inline void cleanup_batch(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    ecx = s.read(0x1497ddu, 0x486070u);
    s.at(0x1497e3u);
    flags.logic(ecx, 4u);
    s.at(0x1497e5u);
    s.set(3, !flags.zf, 1u);
    s.call(0x1497e8u, 0x1cb330u, 0x1497edu);
    write_byte(s, 0x1497edu, 0x48b872u, 1u);
    s.call(0x1497f4u, 0x1cb220u, 0x1497f9u);
    s.at(0x1497f9u);
    flags.logic(ebx & 0xffu, 1u);
    write_byte(s, 0x1497fbu, 0x48b872u, 0u);
    s.at(0x149802u);
    if (!flags.zf) {
        eax = s.read(0x149804u, 0x486070u);
        s.at(0x149809u);
        flags.logic(eax, 4u);
        s.at(0x14980bu);
        if (flags.zf)
            s.call(0x14980du, 0x149680u, 0x149812u);
    }
    call_level(s, 0x149812u, 0x149817u);
    edx = s.read(0x149817u, 0x51df54u);
    esi = s.read(0x14981du, edx + 8u);
    s.at(0x149820u);
    edi = eax;
    s.store(0x149822u, 0x486058u, esi);
    s.at(0x149828u);
}

inline void select_reclamation_pass(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    s.at(0x14975fu);
    flags.minus(eax, 2u, 4u);
    write_byte(s, 0x149762u, esp + 0x13u, flags.zf);
    s.at(0x149767u);
    flags.minus(eax, 1u, 4u);
    s.at(0x14976au);
    s.set(0, !at_most(s), 1u);
    write_byte(s, 0x14976du, esp + 0x24u, eax);
    s.at(0x149771u);
    ebp = flags.logic(0u, 4u);
    for (;;) {
        s.at(0x149773u);
        flags.minus(esi, 0xffffffffu, 4u);
        s.at(0x149776u);
        bool recent = false;
        if (!flags.zf) {
            ecx = s.read(0x149778u, 0x51df54u);
            edx = s.read(0x14977eu, ecx + 8u);
            s.at(0x149781u);
            edx = flags.minus(edx, esi, 4u);
            s.at(0x149783u);
            flags.minus(edx, 10u, 4u);
            s.at(0x149786u);
            recent = less(s);
        }
        if (recent) {
            s.at(0x149788u);
            s.set(3, 1u, 1u);
            s.at(0x14978au);
        } else {
            s.at(0x14978cu);
            s.set(3, flags.logic(0u, 1u), 1u);
        }
        ecx = s.read(0x14978eu, esp + 0x24u);
        esi = s.read(0x149792u, esp + 0x18u);
        write_byte(s, 0x149796u, esp + 0x1cu, ebx);
        eax = s.read(0x14979au, esp + 0x1cu);
        s.push_word(0x14979eu, 0xffffffffu);
        s.push_word(0x1497a0u, eax);
        s.set(0, s.read(0x1497a1u, esp + 0x1bu, 1u), 1u);
        s.push_word(0x1497a5u, ecx);
        s.at(0x1497a6u);
        ecx = esi;
        s.call(0x1497a8u, 0x1ccbe0u, 0x1497adu, 12u);
        s.at(0x1497adu);
        flags.logic(eax & 0xffu, 1u);
        s.at(0x1497afu);
        if (flags.zf) {
            s.at(0x14983bu);
            flags.logic(esi, 4u);
            s.at(0x14983du);
            if (flags.zf) {
                s.at(0x14983fu);
                flags.logic(ebx & 0xffu, 1u);
                s.at(0x149841u);
                if (flags.zf) {
                    s.call(0x149843u, 0x1498a0u, 0x149848u);
                    call_level(s, 0x149848u, 0x14984du);
                    s.at(0x14984du);
                    edi = eax;
                    eax = s.read(0x14984fu, 0x51df54u);
                    esi = s.read(0x149854u, eax + 8u);
                    s.store(0x149857u, 0x486058u, esi);
                    s.at(0x14985du);
                    return;
                }
            }
            break;
        }
        call_level(s, 0x1497b5u, 0x1497bau);
        s.at(0x1497bau);
        edi = eax;
        s.at(0x1497bcu);
        flags.minus(edi, 2u, 4u);
        s.at(0x1497bfu);
        if (less(s))
            break;
        eax = s.read(0x1497c5u, esp + 0x20u);
        s.at(0x1497c9u);
        ebp = flags.increment(ebp, 4u, false);
        s.at(0x1497cau);
        eax = flags.increment(eax, 4u, false);
        s.store(0x1497cbu, esp + 0x20u, eax);
        s.at(0x1497cfu);
        eax = flags.logic(eax & 0x80000007u, 4u);
        s.at(0x1497d4u);
        if (flags.sf) {
            s.at(0x1497d6u);
            eax = flags.increment(eax, 4u, true);
            s.at(0x1497d7u);
            eax = flags.logic(eax | 0xfffffff8u, 4u);
            s.at(0x1497dau);
            eax = flags.increment(eax, 4u, false);
        }
        s.at(0x1497dbu);
        if (flags.zf)
            cleanup_batch(s);
        else
            esi = s.read(0x14982au, 0x486058u);
        s.at(0x149830u);
        flags.minus(ebp, 50u, 4u);
        s.at(0x149833u);
        if (!at_most(s)) {
            s.at(0x149839u);
            return;
        }
    }
    esi = s.read(0x14985fu, 0x486058u);
}

inline void drain_entered(Frame &s, Word continuation) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    s.set(0, s.read(0x1496f0u, 0x48b873u, 1u), 1u);
    s.at(0x1496f5u);
    esp = flags.minus(esp, 0x18u, 4u);
    s.at(0x1496f8u);
    flags.logic(eax & 0xffu, 1u);
    s.at(0x1496fau);
    if (flags.zf) {
        s.push_word(0x149700u, ebx);
        s.push_word(0x149701u, ebp);
        s.push_word(0x149702u, esi);
        s.push_word(0x149703u, edi);
        call_level(s, 0x149704u, 0x149709u);
        esi = s.read(0x149709u, 0x486058u);
        s.at(0x14970fu);
        edi = eax;
        write_byte(s, 0x149711u, 0x48b873u, 1u);
        s.store(0x149718u, esp + 0x18u, 0u);
        for (;;) {
            s.at(0x149720u);
            flags.minus(edi, 2u, 4u);
            s.at(0x149723u);
            if (less(s))
                break;
            s.at(0x149729u);
            flags.minus(edi, 3u, 4u);
            s.store(0x14972cu, esp + 0x20u, 0u);
            s.at(0x149734u);
            if (!less(s)) {
                s.push_word(0x149736u, 1u);
                s.call(0x149738u, 0x1cd130u, 0x14973du, 4u);
                esi = s.read(0x14973du, 0x486058u);
            }
            call_level(s, 0x149743u, 0x149748u);
            s.at(0x149748u);
            edi = eax;
            s.at(0x14974au);
            eax = flags.logic(0u, 4u);
            s.store(0x14974cu, esp + 0x14u, eax);
            s.at(0x149750u);
            for (;;) {
                s.at(0x149756u);
                flags.minus(edi, 2u, 4u);
                s.at(0x149759u);
                if (less(s))
                    break;
                select_reclamation_pass(s);
                eax = s.read(0x149865u, esp + 0x14u);
                s.at(0x149869u);
                eax = flags.increment(eax, 4u, false);
                s.at(0x14986au);
                flags.minus(eax, 3u, 4u);
                s.store(0x14986du, esp + 0x14u, eax);
                s.at(0x149871u);
                if (!less(s))
                    break;
                eax = s.read(0x149752u, esp + 0x14u);
            }
            eax = s.read(0x149877u, esp + 0x18u);
            s.at(0x14987bu);
            eax = flags.increment(eax, 4u, false);
            s.at(0x14987cu);
            flags.minus(eax, 3u, 4u);
            s.store(0x14987fu, esp + 0x18u, eax);
            s.at(0x149883u);
            if (!less(s))
                break;
        }
        edi = s.pop_word(0x149889u);
        esi = s.pop_word(0x14988au);
        ebp = s.pop_word(0x14988bu);
        write_byte(s, 0x14988cu, 0x48b873u, 0u);
        ebx = s.pop_word(0x149893u);
    }
    s.at(0x149894u);
    esp = flags.plus(esp, 0x18u, 4u);
    s.finish(0x149897u, continuation);
}

inline void drain(Frame &s, Word site, Word continuation) {
    s.push_word(site, continuation);
    drain_entered(s, continuation);
}
} // namespace halo2::native_campaign_checkpoint_pressure_tu15
