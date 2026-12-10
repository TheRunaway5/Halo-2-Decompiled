#pragma once

#include "native_campaign_ai_behavior_score_frame_tu15.hpp"

namespace halo2::native_campaign_checkpoint_controller_refresh_detail {
using namespace native_campaign_ai_behavior_score_detail;

class ControllerRefresh {
    static constexpr Word controllers = 0x55d770u, stride = 0xc74u, members = 0x4da128u;
    static constexpr Word none = 0xffffffffu, marks_enabled = 0x4d61d8u, marks_ready = 0x48377cu;
    Frame &s;
    Word &eax, &ecx, &edx, &ebx, &esp, &ebp, &esi, &edi;

    void put(Word site, Word address, Word value, unsigned width) {
        s.at(site);
        w(s.memory, s.observe, site, address, width, value);
    }
    void fill_string(Word site, unsigned width) {
        s.at(site);
        const auto advance = s.other_flags & 0x400u ? Word(0u - width) : Word(width);
        while (ecx) {
            w(s.memory, s.observe, site, edi, width, eax);
            edi += advance;
            --ecx;
        }
    }
    void copy_word(Word site) {
        const auto value = s.read(site, esi);
        w(s.memory, s.observe, site, edi, 4u, value);
        const auto advance = s.other_flags & 0x400u ? 0xfffffffcu : 4u;
        esi += advance;
        edi += advance;
    }
    void copy_words(Word site) {
        while (ecx) {
            copy_word(site);
            --ecx;
        }
    }
    void copy_utf16(Word continuation) {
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
            do {
                const auto value = s.read(0x32a901u, edx, 2u);
                s.set(0, value, 2u);
                put(0x32a904u, edi, value, 2u);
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
            } while (ecx);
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
                    fill_string(0x32a91eu, 4u);
                    s.at(0x32a920u);
                    ecx = flags.plus(0u, unsigned(flags.cf), 4u);
                    fill_string(0x32a922u, 2u);
                }
            }
        }
        edi = s.pop_word(0x32a925u);
        s.at(0x32a926u);
        eax = esi;
        esi = s.pop_word(0x32a928u);
        s.finish(0x32a929u, continuation);
    }
    // 1425A0 adds an explicit final UTF-16 terminator after the CRT copy.
    void copy_name(Word continuation) {
        s.at(0x1425a0u);
        eax = esi - 1u;
        s.push_word(0x1425a3u, eax);
        s.push_word(0x1425a4u, ecx);
        s.push_word(0x1425a5u, edi);
        s.push_word(0x1425a6u, 0x1425abu);
        copy_utf16(0x1425abu);
        s.at(0x1425abu);
        esp = s.flags.plus(esp, 12u, 4u);
        put(0x1425aeu, edi + esi * 2u - 2u, 0u, 2u);
        s.finish(0x1425b5u, continuation);
    }
    void initialize_member(Word continuation) {
        s.at(0x156320u);
        eax = s.flags.logic(0u, 4u);
        s.push_word(0x156322u, edi);
        s.at(0x156323u);
        ecx = 0x24u;
        s.at(0x156328u);
        edi = edx;
        fill_string(0x15632au, 4u);
        s.at(0x15632cu);
        ecx = edx + 0x40u;
        s.store(0x15632fu, ecx, eax);
        s.store(0x156331u, ecx + 4u, eax);
        s.store(0x156334u, ecx + 8u, eax);
        s.store(0x156337u, ecx + 12u, eax);
        s.at(0x15633au);
        ecx = edx + 0x70u;
        s.store(0x15633du, ecx, eax);
        s.store(0x15633fu, ecx + 4u, eax);
        s.store(0x156342u, ecx + 8u, eax);
        s.at(0x156345u);
        eax = s.flags.logic(none, 4u);
        s.at(0x156348u);
        s.set(1, s.flags.logic(0u, 1u), 1u);
        put(0x15634au, edx + 0x7cu, ecx, 1u);
        put(0x15634du, edx + 0x7eu, eax, 1u);
        put(0x156350u, edx + 0x7fu, eax, 1u);
        s.store(0x156353u, edx + 0x84u, eax);
        s.store(0x156359u, edx + 0x8cu, eax);
        put(0x15635fu, edx + 0x88u, eax, 2u);
        put(0x156366u, edx + 0x8au, eax, 2u);
        put(0x15636du, edx + 0x7du, ecx, 1u);
        edi = s.pop_word(0x156370u);
        s.finish(0x156371u, continuation);
    }
    void read_member() {
        auto &flags = s.flags;
        s.at(0x65850u);
        edx = flags.product(edx, 0xd0u);
        s.at(0x65856u);
        s.set(0, flags.logic(0u, 1u), 1u);
        flags.minus(s.read(0x65858u, members + edx, 1u), eax & 0xffu, 1u);
        s.push_word(0x6585eu, edi);
        edi = s.read(0x6585fu, esp + 8u);
        s.at(0x65863u);
        if (!flags.zf) {
            s.at(0x65865u);
            flags.logic(ecx, 4u);
            s.at(0x65867u);
            if (ecx) {
                eax = s.read(0x65869u, members + edx + 0x10u);
                s.store(0x6586fu, ecx, eax);
            }
            s.at(0x65871u);
            flags.logic(edi, 4u);
            s.at(0x65873u);
            if (edi) {
                s.push_word(0x65875u, esi);
                s.at(0x65876u);
                esi = members + edx + 0x14u;
                s.at(0x6587cu);
                ecx = 0x24u;
                copy_words(0x65881u);
                esi = s.pop_word(0x65883u);
            }
            s.at(0x65884u);
            flags.logic(ebx, 4u);
            s.at(0x65886u);
            if (ebx) {
                ecx = s.read(0x65888u, members + edx + 0xa4u);
                s.store(0x6588eu, ebx, ecx);
            }
            s.at(0x65890u);
            s.set(0, 1u, 1u);
        }
        edi = s.pop_word(0x65892u);
        s.finish(0x65893u, 0x192c0fu, 4u);
    }
    void profile_presence() {
        s.at(0x192b91u);
        eax = s.flags.product(eax, stride);
        s.flags.minus(s.read(0x192b97u, 0x51d2c8u, 1u), 0u, 1u);
        eax = s.read(0x192b9eu, eax + controllers + 0x204u);
        s.at(0x192ba4u);
        if (!s.flags.zf) {
            s.push_word(0x192ba6u, 4u);
            eax = s.pop_word(0x192ba8u);
        }
        s.finish(0x192ba9u, 0x192c87u);
    }
    // 192BAA converts the selected local controller to the actual member
    // wire structure, preserving any already-allocated member subfields.
    void convert_member() {
        auto &flags = s.flags;
        s.push_word(0x192baau, ebp);
        s.at(0x192babu);
        ebp = esp;
        s.at(0x192badu);
        esp = flags.minus(esp, 0x10u, 4u);
        s.push_word(0x192bb0u, ebx);
        ebx = s.read(0x192bb1u, ebp + 8u);
        s.at(0x192bb4u);
        ebx = flags.product(ebx, stride);
        s.push_word(0x192bbau, esi);
        s.at(0x192bbbu);
        ebx = flags.plus(ebx, controllers, 4u);
        s.push_word(0x192bc1u, edi);
        s.at(0x192bc2u);
        edi = eax;
        eax = s.read(0x192bc4u, ebx + 4u);
        s.at(0x192bc7u);
        flags.logic(eax, 4u);
        s.store(0x192bc9u, ebp - 8u, ebx);
        s.at(0x192bccu);
        if (!flags.sf) {
            s.at(0x192bceu);
            flags.minus(eax, 4u, 4u);
            put(0x192bd1u, ebp - 1u, 1u, 1u);
            s.at(0x192bd5u);
        }
        if (std::bit_cast<std::int32_t>(eax) < 0 || eax >= 4u)
            put(0x192bd7u, ebp - 1u, 0u, 1u);
        s.at(0x192bdbu);
        flags.logic(edi, 4u);
        s.at(0x192bddu);
        if (edi) {
            s.at(0x192bdfu);
            esi = ebx + 8u;
            copy_word(0x192be2u);
            copy_word(0x192be3u);
            copy_word(0x192be4u);
        }
        edi = s.read(0x192be5u, ebp + 0xcu);
        s.at(0x192be8u);
        flags.logic(edi, 4u);
        s.at(0x192beau);
        if (edi) {
            s.at(0x192bf0u);
            edx = edi;
            s.push_word(0x192bf2u, 0x192bf7u);
            initialize_member(0x192bf7u);
            flags.minus(s.read(0x192bf7u, ebp - 1u, 1u), 0u, 1u);
            s.at(0x192bfbu);
            if (!flags.zf) {
                eax = s.read(0x192bfdu, ebp - 8u);
                edx = s.read(0x192c00u, eax + 4u);
                s.push_word(0x192c03u, edi);
                s.at(0x192c04u);
                ebx = ebp - 0xcu;
                s.at(0x192c07u);
                ecx = ebp - 0x10u;
                s.push_word(0x192c0au, 0x192c0fu);
                read_member();
                s.at(0x192c0fu);
                flags.logic(eax & 0xffu, 1u);
                ebx = s.read(0x192c11u, ebp - 8u);
                s.at(0x192c14u);
            }
            if (flags.zf) {
                s.at(0x192c16u);
                edx = edi;
                s.push_word(0x192c18u, 0x192c1du);
                initialize_member(0x192c1du);
            }
            s.push_word(0x192c1du, 0x20u);
            s.at(0x192c1fu);
            ecx = ebx + 0xc1cu;
            esi = s.pop_word(0x192c25u);
            s.push_word(0x192c26u, 0x192c2bu);
            copy_name(0x192c2bu);
            edx = s.read(0x192c2bu, ebp + 0xcu);
            s.at(0x192c2eu);
            esi = ebx + 0x130u;
            s.at(0x192c34u);
            edi = edx + 0x40u;
            for (Word pc = 0x192c37u; pc <= 0x192c3au; ++pc)
                copy_word(pc);
            s.at(0x192c3bu);
            esi = ebx + 0x4e0u;
            eax = s.read(0x192c41u, esi);
            eax = flags.logic(eax | s.read(0x192c43u, esi + 4u), 4u);
            s.push_word(0x192c46u, 8u);
            s.at(0x192c48u);
            edi = edx + 0x70u;
            ecx = s.pop_word(0x192c4bu);
            s.at(0x192c4cu);
            if (!flags.zf) {
                for (Word pc = 0x192c4eu; pc <= 0x192c50u; ++pc)
                    copy_word(pc);
                s.at(0x192c51u);
                esi = ebx + 0x4ecu;
                s.at(0x192c57u);
                edi = edx + 0x50u;
                copy_words(0x192c5au);
                s.at(0x192c5cu);
            } else {
                s.at(0x192c5eu);
                eax = flags.logic(0u, 4u);
                const auto advance = s.other_flags & 0x400u ? 0xfffffffcu : 4u;
                for (Word pc = 0x192c60u; pc <= 0x192c62u; ++pc) {
                    s.store(pc, edi, eax);
                    edi += advance;
                }
                s.at(0x192c63u);
                eax = flags.logic(0u, 4u);
                s.at(0x192c65u);
                edi = edx + 0x50u;
                fill_string(0x192c68u, 4u);
            }
            s.set(0, s.read(0x192c6au, ebx + 0x200u, 1u), 1u);
            put(0x192c70u, edx + 0x7du, eax, 1u);
            s.set(0, s.read(0x192c73u, ebx + 0x46cu, 1u), 1u);
            put(0x192c79u, edx + 0x80u, eax, 1u);
            eax = s.read(0x192c7fu, ebp + 8u);
            s.push_word(0x192c82u, 0x192c87u);
            profile_presence();
            put(0x192c87u, edx + 0x81u, eax, 1u);
            ebx = s.read(0x192c8du, ebx + 0x1fcu);
            s.at(0x192c93u);
            flags.minus(ebx, none, 4u);
            s.at(0x192c96u);
            if (flags.zf) {
                put(0x192c98u, edx + 0x7cu, ebx, 1u);
                s.at(0x192c9bu);
            } else {
                s.at(0x192c9du);
                flags.logic(ebx, 4u);
                s.at(0x192c9fu);
                if (flags.sf) {
                    s.at(0x192ca1u);
                    ebx = flags.logic(0u, 4u);
                    s.at(0x192ca3u);
                } else {
                    s.at(0x192ca5u);
                    flags.minus(ebx, 16u, 4u);
                    s.at(0x192ca8u);
                    if (!flags.zf && flags.sf == flags.of) {
                        s.push_word(0x192caau, 16u);
                        ebx = s.pop_word(0x192cacu);
                    }
                }
                put(0x192cadu, edx + 0x7cu, ebx, 1u);
            }
        }
        edi = s.pop_word(0x192cb0u);
        esi = s.pop_word(0x192cb1u);
        ebx = s.pop_word(0x192cb2u);
        leave(0x192cb3u);
        s.finish(0x192cb4u, 0x192ce5u, 8u);
    }

    void leave(Word site) {
        s.at(site);
        esp = ebp;
        ebp = s.pop();
    }

    // The ordinary marks-off path returns native zero. The active route
    // still consumes the original 54B60 selected multiplayer owner.
    void read_input_marks() {
        auto &flags = s.flags;
        s.set(1, s.read(0x54f30u, marks_enabled, 1u), 1u);
        s.at(0x54f36u);
        eax = flags.logic(0u, 4u);
        s.at(0x54f38u);
        flags.logic(ecx & 0xffu, 1u);
        s.at(0x54f3au);
        if (!flags.zf) {
            s.set(1, s.read(0x54f3cu, marks_ready, 1u), 1u);
            s.at(0x54f42u);
            flags.logic(ecx & 0xffu, 1u);
            s.at(0x54f44u);
            if (!flags.zf) {
                eax = s.read(0x54f46u, esp + 4u);
                s.push_word(0x54f4au, eax);
                s.call(0x54f4bu, 0x54b60u, 0x54f50u, 4u);
                s.at(0x54f50u);
                edx = flags.logic(0u, 4u);
                s.at(0x54f52u);
                ecx = flags.logic(0u, 4u);
                s.at(0x54f54u);
                flags.minus(eax, none, 4u);
                s.at(0x54f57u);
                if (!flags.zf) {
                    s.set(1, s.read(0x54f59u, 0x4d6188u + eax * 2u, 2u), 2u);
                    s.set(2, s.read(0x54f61u, 0x4d61a8u + eax * 2u, 2u), 2u);
                }
                s.at(0x54f69u);
                eax = edx & 0xffffu;
                s.at(0x54f6cu);
                ecx &= 0xffffu;
                s.at(0x54f6fu);
                eax = flags.shift(eax, 16u, 4u);
                s.at(0x54f72u);
                eax = flags.logic(eax | ecx, 4u);
            }
        }
        s.finish(0x54f74u, 0x192cebu, 4u);
    }
    void publish_member() {
        s.at(0x658c0u);
        eax = s.flags.product(eax, 0xd0u);
        s.push_word(0x658c6u, esi);
        esi = s.read(0x658c7u, esp + 8u);
        s.push_word(0x658cbu, edi);
        s.store(0x658ccu, members + eax + 0x10u, ecx);
        s.at(0x658d2u);
        edi = members + eax + 0x14u;
        s.at(0x658d8u);
        ecx = 0x24u;
        copy_words(0x658ddu);
        edi = s.pop_word(0x658dfu);
        s.store(0x658e0u, members + eax + 0xa4u, edx);
        esi = s.pop_word(0x658e6u);
        s.finish(0x658e7u, 0x192cfeu, 4u);
    }
    void refresh_member() {
        s.push_word(0x192cb7u, ebp);
        s.at(0x192cb8u);
        ebp = esp;
        s.at(0x192cbau);
        esp = s.flags.minus(esp, 0x9cu, 4u);
        s.push_word(0x192cc0u, esi);
        s.at(0x192cc1u);
        esi = edi;
        s.at(0x192cc3u);
        esi = s.flags.product(esi, stride);
        s.at(0x192cc9u);
        esi = s.flags.plus(esi, controllers, 4u);
        s.flags.minus(s.read(0x192ccfu, esi + 4u), none, 4u);
        s.at(0x192cd3u);
        if (!s.flags.zf) {
            s.at(0x192cd5u);
            eax = ebp - 0x9cu;
            s.push_word(0x192cdbu, eax);
            s.push_word(0x192cdcu, edi);
            s.at(0x192cddu);
            eax = ebp - 0xcu;
            s.push_word(0x192ce0u, 0x192ce5u);
            convert_member();
            s.push_word(0x192ce5u, edi);
            s.push_word(0x192ce6u, 0x192cebu);
            read_input_marks();
            s.at(0x192cebu);
            ecx = ebp - 0x9cu;
            s.push_word(0x192cf1u, ecx);
            s.at(0x192cf2u);
            edx = eax;
            eax = s.read(0x192cf4u, esi + 4u);
            s.at(0x192cf7u);
            ecx = edi;
            s.push_word(0x192cf9u, 0x192cfeu);
            publish_member();
        }
        esi = s.pop_word(0x192cfeu);
        leave(0x192cffu);
        s.finish(0x192d00u, 0x193db2u);
    }
    void format_online_name() {
        auto &flags = s.flags;
        s.at(0x193cfcu);
        edi = ebx + 0x470u;
        s.at(0x193d02u);
        eax = flags.logic(0u, 4u);
        s.at(0x193d04u);
        flags.logic(edi, 4u);
        s.at(0x193d06u);
        if (edi)
            eax = edi;
        flags.logic(s.read(0x193d09u, eax + 8u, 1u) & 3u, 1u);
        s.at(0x193d0du);
        if (!flags.zf) {
            s.at(0x193d0fu);
            eax = flags.logic(0u, 4u);
            s.at(0x193d11u);
            flags.logic(edi, 4u);
            s.at(0x193d13u);
            if (edi)
                eax = edi;
            eax = std::bit_cast<std::int8_t>(std::uint8_t(s.read(0x193d16u, eax + 8u, 1u)));
            static_cast<void>(s.read(0x193d1au, ebp - 0x204u, 2u));
            w(s.memory, s.observe, 0x193d1au, ebp - 0x204u, 2u, flags.logic(0u, 2u));
            s.at(0x193d22u);
            eax = flags.logic(eax & 3u, 4u);
            s.store(0x193d25u, ebp - 4u, eax);
            s.at(0x193d28u);
            esi = ebp - 0x204u;
            s.at(0x193d2eu);
            eax = 0x2d000231u;
            s.call(0x193d33u, 0x23cbf2u, 0x193d38u);
            s.at(0x193d38u);
            flags.logic(edi, 4u);
            s.at(0x193d3au);
            eax = 0x4486a1u;
            s.at(0x193d3fu);
            if (edi) {
                s.at(0x193d41u);
                eax = edi + 0xcu;
            }
            s.push_word(0x193d44u, eax);
            eax = std::bit_cast<std::int16_t>(std::uint16_t(s.read(0x193d45u, ebp - 4u, 2u)));
            s.push_word(0x193d49u, eax);
            s.at(0x193d4au);
            eax = ebp - 0x204u;
            s.push_word(0x193d50u, eax);
            s.push_word(0x193d51u, 0x20u);
            s.at(0x193d53u);
            edi = ebx + 0xc1cu;
            esi = s.pop_word(0x193d59u);
            s.call(0x193d5au, 0x142650u, 0x193d5fu);
            s.at(0x193d5fu);
            esp = flags.plus(esp, 12u, 4u);
            s.at(0x193d62u);
        } else {
            s.at(0x193d64u);
            flags.logic(edi, 4u);
            s.at(0x193d66u);
            eax = 0x4486a1u;
            s.at(0x193d6bu);
            if (edi) {
                s.at(0x193d6du);
                eax = edi + 0xcu;
            }
            s.push_word(0x193d70u, eax);
            s.push_word(0x193d71u, 0x45fa60u);
            s.push_word(0x193d76u, 0x20u);
            s.at(0x193d78u);
            edi = ebx + 0xc1cu;
            esi = s.pop_word(0x193d7eu);
            s.call(0x193d7fu, 0x142650u, 0x193d84u);
            ecx = s.pop_word(0x193d84u);
            ecx = s.pop_word(0x193d85u);
            s.at(0x193d86u);
        }
    }
    bool marks_allowed(Word site) {
        auto &flags = s.flags;
        s.set(0, s.read(site, marks_enabled, 1u), 1u);
        s.at(site + 5u);
        flags.logic(eax & 0xffu, 1u);
        s.at(site + 7u);
        if (flags.zf)
            return false;
        s.set(0, s.read(site + 9u, marks_ready, 1u), 1u);
        s.at(site + 14u);
        flags.logic(eax & 0xffu, 1u);
        s.at(site + 16u);
        return !flags.zf;
    }
public:
    explicit ControllerRefresh(Frame &frame): s(frame), eax(s.gp[0]), ecx(s.gp[1]), edx(s.gp[2]), ebx(s.gp[3]),
        esp(s.gp[4]), ebp(s.gp[5]), esi(s.gp[6]), edi(s.gp[7]) {}

    void refresh() {
        auto &flags = s.flags;
        s.push_word(0x193cd1u, ebp);
        s.at(0x193cd2u);
        ebp = esp;
        s.at(0x193cd4u);
        esp = flags.minus(esp, 0x204u, 4u);
        s.push_word(0x193cdau, ebx);
        ebx = s.read(0x193cdbu, ebp + 8u);
        s.at(0x193cdeu);
        ebx = flags.product(ebx, stride);
        s.at(0x193ce4u);
        ebx += controllers;
        eax = s.read(0x193ceau, ebx);
        s.at(0x193cecu);
        ecx = eax;
        s.at(0x193ceeu);
        ecx = flags.right(ecx, 5u, 4u, false);
        s.at(0x193cf1u);
        flags.logic(ecx & 1u, 1u);
        s.push_word(0x193cf4u, esi);
        s.push_word(0x193cf5u, edi);
        s.at(0x193cf6u);
        if (!flags.zf) {
            format_online_name();
        } else {
            s.at(0x193d88u);
            eax = flags.right(eax, 4u, 4u, false);
            s.at(0x193d8bu);
            flags.logic(eax & 1u, 1u);
            s.at(0x193d8du);
            if (!flags.zf) {
                s.push_word(0x193d8fu, 0x20u);
                s.at(0x193d91u);
                ecx = ebx + 0x20u;
                s.at(0x193d94u);
                edi = ebx + 0xc1cu;
                esi = s.pop_word(0x193d9au);
                s.push_word(0x193d9bu, 0x193da0u);
                copy_name(0x193da0u);
                s.at(0x193da0u);
            } else {
                static_cast<void>(s.read(0x193da2u, ebx + 0xc1cu, 2u));
                w(s.memory, s.observe, 0x193da2u, ebx + 0xc1cu, 2u, flags.logic(0u, 2u));
            }
        }
        edi = s.read(0x193daau, ebp + 8u);
        s.push_word(0x193dadu, 0x193db2u);
        refresh_member();
        edi = s.pop_word(0x193db2u);
        esi = s.pop_word(0x193db3u);
        ebx = s.pop_word(0x193db4u);
        leave(0x193db5u);
        s.finish(0x193db6u, 0x1929c1u, 4u);
    }

    void publish_first_mark() {
        if (marks_allowed(0x53840u)) {
            eax = s.read(0x53852u, esp + 4u);
            s.push_word(0x53856u, ebx);
            s.push_word(0x53857u, esi);
            s.at(0x53858u);
            esi = ecx;
            s.at(0x5385au);
            esi = s.flags.shift(esi, 4u, 4u);
            s.at(0x5385du);
            esi = s.flags.plus(esi, 0x449f08u, 4u);
            s.at(0x53863u);
            ebx = 0x483778u;
            s.call(0x53868u, 0x55e30u, 0x5386du);
            esi = s.pop_word(0x5386du);
            ebx = s.pop_word(0x5386eu);
        }
        s.finish(0x5386fu, 0x1929f1u, 4u);
    }
    void publish_second_mark() {
        if (marks_allowed(0x54fb0u)) {
            eax = s.read(0x54fc2u, esp + 4u);
            s.store(0x54fc6u, 0x4d61c8u + ecx * 4u, eax);
        }
        s.finish(0x54fcdu, 0x1929feu, 4u);
    }
};
} // namespace halo2::native_campaign_checkpoint_controller_refresh_detail
