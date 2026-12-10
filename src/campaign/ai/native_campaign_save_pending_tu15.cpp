#include "halo2/native_campaign_save_pending_tu15.hpp"

#include "native_campaign_ai_behavior_score_frame_tu15.hpp"

namespace halo2 {
namespace {
using namespace native_campaign_ai_behavior_score_detail;

constexpr Word game = 0x4f3218u;
constexpr Word pending = 0x556e00u;
constexpr Word hud = 0x51df94u;
constexpr Word hud_queues = 0x50eeccu;
constexpr Word locals = 0x4f54f0u;
constexpr Word clock = 0x51df54u;
constexpr Word none = 0xffffffffu;

void store(Frame &s, Word pc, Word address, Word value, unsigned bytes) {
    s.at(pc);
    w(s.memory, s.observe, pc, address, bytes, value);
}

void clear_hud_queues(Frame &s, Word continuation) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    eax = s.read(0x25acb2u, hud_queues);
    s.push_word(0x25acb7u, esi);
    s.push_word(0x25acb8u, 4u);
    s.at(0x25acbau);
    eax = flags.plus(eax, 0x82u, 4u);
    esi = s.pop_word(0x25acbfu);
    do {
        s.push_word(0x25acc0u, 4u);
        s.at(0x25acc2u);
        ecx = eax;
        edx = s.pop_word(0x25acc4u);
        do {
            store(s, 0x25acc5u, ecx, 0u, 1u);
            s.at(0x25acc8u);
            ecx = flags.plus(ecx, 0x88u, 4u);
            s.at(0x25acceu);
            edx = flags.increment(edx, 4u, true);
            s.at(0x25accfu);
        } while (edx);
        s.at(0x25acd1u);
        eax = flags.plus(eax, 0x4e0u, 4u);
        s.at(0x25acd6u);
        esi = flags.increment(esi, 4u, true);
        s.at(0x25acd7u);
    } while (esi);
    esi = s.pop_word(0x25acd9u);
    s.finish(0x25acdau, continuation);
}

// 25ABDE with the two zero keys supplied by 25AAF1. A keyed caller has a
// separate string-comparison path and does not use this save binding.
void select_unkeyed_hud_row(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    s.push_word(0x25abdeu, ebp);
    s.at(0x25abdfu);
    ebp = esp;
    s.push_word(0x25abe1u, ecx);
    s.push_word(0x25abe2u, ecx);
    s.push_word(0x25abe3u, ebx);
    s.push_word(0x25abe4u, esi);
    s.at(0x25abe5u);
    ebx = flags.logic(0u, 4u);
    s.push_word(0x25abe7u, edi);
    s.store(0x25abe8u, ebp - 4u, 0x7fffffffu);
    s.store(0x25abefu, ebp - 8u, ebx);
    s.at(0x25abf2u);
    edi = flags.logic(0u, 4u);
    for (;;) {
        s.at(0x25abf4u);
        esi = std::bit_cast<std::int16_t>(std::uint16_t(edi));
        s.at(0x25abf7u);
        esi = flags.product(esi, 0x88u);
        esi = flags.plus(esi, s.read(0x25abfdu, ebp + 8u), 4u);
        flags.minus(s.read(0x25ac00u, esi + 0x82u, 1u), 0u, 1u);
        s.at(0x25ac06u);
        if (!flags.zf) {
            flags.minus(s.read(0x25ac08u, esi + 0x84u, 1u), 0u, 1u);
            s.at(0x25ac0eu);
            if (!flags.zf) {
                flags.minus(s.read(0x25ac10u, esi + 0x85u, 1u), 0u, 1u);
                s.at(0x25ac16u);
                if (flags.zf) {
                    flags.minus(s.read(0x25ac18u, ebp + 0xcu), 0u, 4u);
                    s.at(0x25ac1bu);
                    if (!flags.zf)
                        throw std::runtime_error("Save HUD row selection requires its unkeyed caller");
                }
            }
            flags.minus(s.read(0x25ac43u, esi + 0x82u, 1u), 0u, 1u);
            s.at(0x25ac49u);
        }
        if (flags.zf) {
            s.at(0x25ac79u);
            eax = esi;
            s.at(0x25ac7bu);
            break;
        }
        esi = s.read(0x25ac4bu, esi);
        flags.minus(s.read(0x25ac4du, ebp - 4u), esi, 4u);
        s.at(0x25ac50u);
        if (!flags.zf && flags.sf == flags.of) {
            s.store(0x25ac52u, ebp - 4u, esi);
            s.store(0x25ac55u, ebp - 8u, edi);
        }
        s.at(0x25ac58u);
        edi = flags.increment(edi, 4u, false);
        s.at(0x25ac59u);
        flags.minus(edi & 0xffffu, 4u, 2u);
        s.at(0x25ac5du);
        if (!flags.cf) {
            eax = std::bit_cast<std::int16_t>(std::uint16_t(s.read(0x25ac5fu, ebp - 8u, 2u)));
            s.at(0x25ac63u);
            eax = flags.product(eax, 0x88u);
            eax = flags.plus(eax, s.read(0x25ac69u, ebp + 8u), 4u);
            store(s, 0x25ac6cu, eax + 0x82u, 0u, 1u);
            break;
        }
    }
    edi = s.pop_word(0x25ac72u);
    esi = s.pop_word(0x25ac73u);
    ebx = s.pop_word(0x25ac74u);
    s.at(0x25ac75u);
    esp = ebp;
    ebp = s.pop();
    s.finish(0x25ac76u, 0x25ab22u, 12u);
}

void copy_utf16_row(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    ecx = s.read(0x32a8edu, esp + 12u);
    s.at(0x32a8f1u);
    flags.logic(ecx, 4u);
    s.push_word(0x32a8f3u, esi);
    s.push_word(0x32a8f4u, edi);
    edi = s.read(0x32a8f5u, esp + 12u);
    s.at(0x32a8f9u);
    esi = edi;
    s.at(0x32a8fbu);
    if (ecx) {
        edx = s.read(0x32a8fdu, esp + 16u);
        for (;;) {
            const auto value = s.read(0x32a901u, edx, 2u);
            s.set(0, value, 2u);
            store(s, 0x32a904u, edi, value, 2u);
            s.at(0x32a907u);
            edi = flags.increment(edi, 4u, false);
            s.at(0x32a908u);
            edi = flags.increment(edi, 4u, false);
            s.at(0x32a909u);
            edx = flags.increment(edx, 4u, false);
            s.at(0x32a90au);
            edx = flags.increment(edx, 4u, false);
            s.at(0x32a90bu);
            flags.logic(value, 2u);
            s.at(0x32a90eu);
            if (!value)
                break;
            s.at(0x32a910u);
            ecx = flags.increment(ecx, 4u, true);
            s.at(0x32a911u);
            if (!ecx)
                break;
        }
        s.at(0x32a913u);
        flags.logic(ecx, 4u);
        s.at(0x32a915u);
        if (ecx) {
            s.at(0x32a917u);
            ecx = flags.increment(ecx, 4u, true);
            s.at(0x32a918u);
            if (ecx) {
                s.at(0x32a91au);
                eax = flags.logic(0u, 4u);
                s.at(0x32a91cu);
                ecx = flags.right(ecx, 1u, 4u, false);
                const bool reverse = s.other_flags & 0x400u;
                s.at(0x32a91eu);
                while (ecx) {
                    w(s.memory, s.observe, 0x32a91eu, edi, 4u, 0u);
                    edi += reverse ? 0xfffffffcu : 4u;
                    --ecx;
                }
                s.at(0x32a920u);
                ecx = flags.plus(0u, unsigned(flags.cf), 4u);
                s.at(0x32a922u);
                if (ecx) {
                    w(s.memory, s.observe, 0x32a922u, edi, 2u, 0u);
                    edi += reverse ? 0xfffffffeu : 2u;
                    ecx = 0u;
                }
            }
        }
    }
    edi = s.pop_word(0x32a925u);
    s.at(0x32a926u);
    eax = esi;
    esi = s.pop_word(0x32a928u);
    s.finish(0x32a929u, 0x1425abu);
}

void copy_notice(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    s.at(0x1425a0u);
    eax = esi - 1u;
    s.push_word(0x1425a3u, eax);
    s.push_word(0x1425a4u, ecx);
    s.push_word(0x1425a5u, edi);
    s.push_word(0x1425a6u, 0x1425abu);
    copy_utf16_row(s);
    s.at(0x1425abu);
    esp = s.flags.plus(esp, 12u, 4u);
    store(s, 0x1425aeu, edi + esi * 2u - 2u, 0u, 2u);
    s.finish(0x1425b5u, 0x25ab32u);
}

void submit_hud_notice(Frame &s, Word continuation) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    s.push_word(0x25aaf1u, ebp);
    s.at(0x25aaf2u);
    ebp = esp;
    s.push_word(0x25aaf4u, ecx);
    s.at(0x25aaf5u);
    flags.minus(eax, none, 4u);
    s.at(0x25aaf8u);
    if (!flags.zf) {
        edx = s.read(0x25aafau, ebp + 8u);
        s.at(0x25aafdu);
        ecx = flags.logic(0u, 4u);
        s.at(0x25aaffu);
        flags.minus(edx, ecx, 4u);
        s.at(0x25ab01u);
        if (!flags.zf) {
            flags.minus(s.read(0x25ab03u, edx, 2u), 0u, 2u);
            s.at(0x25ab06u);
            if (!flags.zf) {
                s.push_word(0x25ab08u, ebx);
                s.at(0x25ab09u);
                eax = flags.product(eax, 0x4e0u);
                eax = flags.plus(eax, s.read(0x25ab0fu, hud_queues), 4u);
                s.push_word(0x25ab15u, esi);
                s.push_word(0x25ab16u, edi);
                s.push_word(0x25ab17u, ecx);
                s.push_word(0x25ab18u, ecx);
                s.push_word(0x25ab19u, eax);
                s.store(0x25ab1au, ebp - 4u, eax);
                s.push_word(0x25ab1du, 0x25ab22u);
                select_unkeyed_hud_row(s);
                ecx = s.read(0x25ab22u, ebp + 8u);
                s.at(0x25ab25u);
                ebx = eax;
                s.push_word(0x25ab27u, 0x3fu);
                s.at(0x25ab29u);
                edi = ebx + 4u;
                esi = s.pop_word(0x25ab2cu);
                s.push_word(0x25ab2du, 0x25ab32u);
                copy_notice(s);
                eax = s.read(0x25ab32u, clock);
                eax = s.read(0x25ab37u, eax + 8u);
                s.store(0x25ab3au, ebx, eax);
                eax = s.read(0x25ab3cu, hud_queues);
                store(s, 0x25ab41u, ebx + 0x82u, 1u, 1u);
                store(s, 0x25ab48u, ebx + 0x84u, 0u, 1u);
                store(s, 0x25ab4fu, ebx + 0x85u, 0u, 1u);
                s.at(0x25ab56u);
                eax = flags.plus(eax, 0x1385u, 4u);
                s.set(1, s.read(0x25ab5bu, eax, 1u), 1u);
                store(s, 0x25ab5du, ebx + 0x83u, s.reg(1, 1u), 1u);
                const auto sequence = s.read(0x25ab63u, eax, 1u);
                w(s.memory, s.observe, 0x25ab63u, eax, 1u, flags.increment(sequence, 1u, false));
                eax = s.read(0x25ab65u, ebp - 4u);
                edi = s.pop_word(0x25ab68u);
                esi = s.pop_word(0x25ab69u);
                store(s, 0x25ab6au, eax + 0x44eu, 0u, 1u);
                ebx = s.pop_word(0x25ab71u);
            }
        }
    }
    s.at(0x25ab72u);
    esp = ebp;
    ebp = s.pop();
    s.finish(0x25ab73u, continuation, 4u);
}

void publish_save_pending(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    ecx = s.read(0x12e2a0u, game);
    s.at(0x12e2a6u);
    eax = 1u;
    store(s, 0x12e2abu, pending, eax, 1u);
    edx = s.read(0x12e2b0u, ecx + 8u);
    s.at(0x12e2b3u);
    esp = flags.minus(esp, 0x200u, 4u);
    s.at(0x12e2b9u);
    flags.minus(edx, eax, 4u);
    s.at(0x12e2bbu);
    if (flags.zf) {
        s.push_word(0x12e2c1u, 0x12e2c6u);
        clear_hud_queues(s, 0x12e2c6u);
        ecx = s.read(0x12e2c6u, hud);
        eax = s.read(0x12e2ccu, ecx + 0x394u);
        s.at(0x12e2d2u);
        flags.minus(eax, none, 4u);
        s.at(0x12e2d5u);
        if (!flags.zf) {
            const auto volume = s.read(0x12e2d7u, 0x46a0d0u);
            s.xmm[0] = _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<std::int32_t>(volume)));
            s.push_word(0x12e2dfu, eax);
            s.call(0x12e2e0u, 0x18c4b0u, 0x12e2e5u, 4u);
            ecx = s.read(0x12e2e5u, hud);
        }
        s.push_word(0x12e2ebu, ebp);
        s.push_word(0x12e2ecu, esi);
        s.push_word(0x12e2edu, edi);
        s.at(0x12e2eeu);
        ebp = flags.logic(0u, 4u);
        s.at(0x12e2f0u);
        esi = 0xcu;
        do {
            s.at(0x12e2f5u);
            flags.minus(esi, 8u, 4u);
            s.at(0x12e2f8u);
            if (!flags.zf) {
                edx = s.read(0x12e2fau, locals);
                flags.minus(s.read(0x12e300u, esi + edx), none, 4u);
                s.at(0x12e304u);
                s.set(0, !flags.zf, 1u);
                s.at(0x12e307u);
                flags.logic(s.reg(0, 1u), 1u);
                s.at(0x12e309u);
                if (!flags.zf) {
                    s.at(0x12e30bu);
                    flags.logic(ecx, 4u);
                    store(s, 0x12e30du, esp + 0xcu, 0u, 2u);
                    s.at(0x12e314u);
                    if (!flags.zf) {
                        eax = s.read(0x12e316u, ecx + 0x3fcu);
                        s.at(0x12e31cu);
                        flags.minus(eax, none, 4u);
                        s.at(0x12e31fu);
                        if (!flags.zf) {
                            s.at(0x12e321u);
                            ecx = esp + 0xcu;
                            s.push_word(0x12e325u, ecx);
                            s.at(0x12e326u);
                            edi = 0x120006a0u;
                            s.call(0x12e32bu, 0x1a9d90u, 0x12e330u, 4u);
                        }
                    }
                    s.at(0x12e330u);
                    edx = esp + 0xcu;
                    s.push_word(0x12e334u, edx);
                    s.at(0x12e335u);
                    eax = ebp;
                    s.push_word(0x12e337u, 0x12e33cu);
                    submit_hud_notice(s, 0x12e33cu);
                    ecx = s.read(0x12e33cu, hud);
                }
            }
            s.at(0x12e342u);
            esi = flags.plus(esi, 4u, 4u);
            s.at(0x12e345u);
            ebp = flags.increment(ebp, 4u, false);
            s.at(0x12e346u);
            flags.minus(esi, 0x1cu, 4u);
            s.at(0x12e349u);
        } while (flags.sf != flags.of);
        edi = s.pop_word(0x12e34bu);
        esi = s.pop_word(0x12e34cu);
        ebp = s.pop_word(0x12e34du);
    }
    s.at(0x12e34eu);
    esp = flags.plus(esp, 0x200u, 4u);
    static_cast<void>(s.pop_word(0x12e354u));
}

void consume_save_pending(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    eax = s.read(0x12e630u, game);
    s.at(0x12e635u);
    esp = flags.minus(esp, 0x200u, 4u);
    s.push_word(0x12e63bu, ebx);
    s.at(0x12e63cu);
    ebx = flags.logic(0u, 4u);
    s.at(0x12e63eu);
    flags.minus(eax, ebx, 4u);
    s.at(0x12e640u);
    if (!flags.zf) {
        flags.minus(s.read(0x12e642u, eax + 0x1120u, 1u), ebx, 1u);
        s.at(0x12e648u);
        if (!flags.zf) {
            s.call(0x12e64au, 0x126930u, 0x12e64fu);
            eax = s.read(0x12e64fu, game);
        }
    }
    flags.minus(s.read(0x12e654u, eax + 8u), 1u, 4u);
    s.at(0x12e658u);
    if (flags.zf) {
        s.push_word(0x12e65au, ebp);
        s.push_word(0x12e65bu, esi);
        s.push_word(0x12e65cu, edi);
        s.push_word(0x12e65du, 0x12e662u);
        clear_hud_queues(s, 0x12e662u);
        s.at(0x12e662u);
        ebp = flags.logic(0u, 4u);
        s.at(0x12e664u);
        esi = 0xcu;
        s.at(0x12e669u);
        do {
            s.at(0x12e670u);
            flags.minus(esi, 8u, 4u);
            s.at(0x12e673u);
            if (!flags.zf) {
                eax = s.read(0x12e675u, locals);
                flags.minus(s.read(0x12e67au, esi + eax), none, 4u);
                s.at(0x12e67eu);
                s.set(0, !flags.zf, 1u);
                s.at(0x12e681u);
                flags.minus(eax & 0xffu, ebx & 0xffu, 1u);
                s.at(0x12e683u);
                if (!flags.zf) {
                    eax = s.read(0x12e685u, hud);
                    s.at(0x12e68au);
                    flags.minus(eax, ebx, 4u);
                    store(s, 0x12e68cu, esp + 0x10u, ebx, 2u);
                    s.at(0x12e691u);
                    if (!flags.zf) {
                        eax = s.read(0x12e693u, eax + 0x3fcu);
                        s.at(0x12e699u);
                        flags.minus(eax, none, 4u);
                        s.at(0x12e69cu);
                        if (!flags.zf) {
                            s.at(0x12e69eu);
                            ecx = esp + 0x10u;
                            s.push_word(0x12e6a2u, ecx);
                            s.at(0x12e6a3u);
                            edi = 0x100006a1u;
                            s.call(0x12e6a8u, 0x1a9d90u, 0x12e6adu, 4u);
                        }
                    }
                    s.at(0x12e6adu);
                    edx = esp + 0x10u;
                    s.push_word(0x12e6b1u, edx);
                    s.at(0x12e6b2u);
                    eax = ebp;
                    s.push_word(0x12e6b4u, 0x12e6b9u);
                    submit_hud_notice(s, 0x12e6b9u);
                }
            }
            s.at(0x12e6b9u);
            esi = flags.plus(esi, 4u, 4u);
            s.at(0x12e6bcu);
            ebp = flags.increment(ebp, 4u, false);
            s.at(0x12e6bdu);
            flags.minus(esi, 0x1cu, 4u);
            s.at(0x12e6c0u);
        } while (flags.sf != flags.of);
        edi = s.pop_word(0x12e6c2u);
        esi = s.pop_word(0x12e6c3u);
        ebp = s.pop_word(0x12e6c4u);
    }
    store(s, 0x12e6c5u, pending, ebx, 1u);
    ebx = s.pop_word(0x12e6cbu);
    s.at(0x12e6ccu);
    esp = flags.plus(esp, 0x200u, 4u);
    static_cast<void>(s.pop_word(0x12e6d2u));
}

void run_save_owner(void (*owner)(Frame &), SourcePhysicsContactMemory &memory,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    try {
        owner(frame);
    } catch (...) {
        abi = frame.save();
        throw;
    }
    abi = frame.save();
}

} // namespace

void native_campaign_save_pending_tu15(SourcePhysicsContactMemory &memory,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
    run_save_owner(publish_save_pending, memory, abi, fp, services, observe);
}

void native_campaign_save_consume_pending_tu15(SourcePhysicsContactMemory &memory,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
    run_save_owner(consume_save_pending, memory, abi, fp, services, observe);
}

} // namespace halo2
