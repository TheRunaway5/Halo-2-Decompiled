#include "halo2/native_campaign_save_notice_locale_tu15.hpp"

#include "native_campaign_ai_behavior_score_frame_tu15.hpp"

namespace halo2 {
namespace {
using namespace native_campaign_ai_behavior_score_detail;

constexpr Word language_cache = 0x48c750u;
constexpr Word tag_table = 0x4f0414u;
constexpr Word globals = 0x4ecc1cu;
constexpr Word fallback_text = 0x4486a1u;
constexpr Word none = 0xffffffffu;

void store_word(Frame &s, Word pc, Word address, Word value) {
    s.at(pc);
    w(s.memory, s.observe, pc, address, 2u, value);
}

bool signed_less(const Frame &s) {
    return s.flags.sf != s.flags.of;
}

// 11F440 owns the platform-to-game ordinal conversion. Read the existing
// authenticated source jump table, including source default branches.
void select_game_language(Frame &s) {
    auto &eax = s.gp[0];
    s.at(0x11f440u);
    eax = s.flags.increment(eax, 4u, true);
    s.at(0x11f441u);
    s.flags.minus(eax, 8u, 4u);
    s.at(0x11f444u);
    Word branch = 0x11f477u;
    if (s.flags.cf || s.flags.zf)
        branch = s.read(0x11f446u, 0x11f47cu + eax * 4u);
    switch (branch) {
    case 0x11f44du: case 0x11f453u: case 0x11f459u: case 0x11f45fu:
    case 0x11f465u: case 0x11f46bu: case 0x11f471u:
        s.at(branch);
        eax = (branch - 0x11f44du) / 6u + 1u;
        s.finish(branch + 5u, 0x1a9dacu);
        return;
    case 0x11f477u:
        s.at(branch);
        eax = s.flags.logic(0u, 4u);
        s.finish(0x11f479u, 0x1a9dacu);
        return;
    default:
        throw std::runtime_error("TU1.5 save notice language branch is unowned");
    }
}

// 1A9EE0 searches the selected tag's signed start/count range in the
// original register order. The first matching entry owns the byte offset.
void find_string(Frame &s, Word key) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    s.push_word(0x1a9ee0u, esi);
    s.at(0x1a9ee1u);
    esi = eax + ecx;
    s.at(0x1a9ee4u);
    flags.minus(eax, esi, 4u);
    s.at(0x1a9ee6u);
    while (signed_less(s)) {
        s.at(0x1a9ee8u);
        flags.logic(eax, 4u);
        s.at(0x1a9eeau);
        bool search;
        if (flags.sf) {
            s.at(0x1a9eecu);
            ecx = flags.logic(0u, 4u);
            s.at(0x1a9eeeu);
            search = false;
        } else {
            ecx = s.read(0x1a9ef0u, edx + 8u);
            s.at(0x1a9ef3u);
            ecx = flags.increment(ecx, 4u, true);
            s.at(0x1a9ef4u);
            flags.minus(eax, ecx, 4u);
            s.at(0x1a9ef6u);
            search = signed_less(s) || flags.zf;
        }
        if (!search) {
            s.at(0x1a9ef8u);
            flags.minus(ecx, eax, 4u);
            s.at(0x1a9efau);
            search = flags.zf;
        }
        if (search) {
            ecx = s.read(0x1a9efcu, edx);
            flags.minus(s.read(0x1a9efeu, ecx + eax * 8u), key, 4u);
            s.at(0x1a9f01u);
            if (flags.zf) {
                ecx = s.read(0x1a9f0fu, edx);
                eax = s.read(0x1a9f11u, ecx + eax * 8u + 4u);
                ecx = s.read(0x1a9f15u, edx + 4u);
                esi = s.pop_word(0x1a9f18u);
                s.at(0x1a9f19u);
                eax = flags.plus(eax, ecx, 4u);
                s.finish(0x1a9f1bu, 0x1a9f83u);
                return;
            }
        }
        s.at(0x1a9f03u);
        eax = flags.increment(eax, 4u, false);
        s.at(0x1a9f04u);
        flags.minus(eax, esi, 4u);
        s.at(0x1a9f06u);
    }
    esi = s.pop_word(0x1a9f08u);
    s.at(0x1a9f09u);
    eax = fallback_text;
    s.finish(0x1a9f0eu, 0x1a9f83u);
}

// 142F40 consumes a single byte after a rejected lead or continuation,
// truncates a decoded scalar to one UTF-16 unit, and terminates at capacity.
void decode_utf8(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    s.at(0x142f40u);
    esp = flags.minus(esp, 8u, 4u);
    eax = s.read(0x142f43u, esp + 0xcu);
    s.set(1, s.read(0x142f47u, eax, 1u), 1u);
    s.push_word(0x142f49u, ebp);
    s.at(0x142f4au);
    ebp = flags.logic(0u, 4u);
    s.at(0x142f4cu);
    flags.logic(s.reg(1, 1u), 1u);
    s.store(0x142f4eu, esp + 4u, ebp);
    s.store(0x142f52u, esp + 8u, ebp);
    s.at(0x142f56u);
    if (!flags.zf) {
        ecx = s.read(0x142f5cu, esp + 0x14u);
        s.push_word(0x142f60u, ebx);
        s.push_word(0x142f61u, esi);
        s.push_word(0x142f62u, edi);
        do {
            eax = s.read(0x142f63u, esp + 0x1cu);
            edx = s.read(0x142f67u, esp + 0x10u);
            s.at(0x142f6bu);
            edi = edx + eax;
            eax = s.read(0x142f6eu, edi, 1u);
            s.at(0x142f71u);
            flags.logic(eax, 1u);
            s.at(0x142f73u);
            s.set(3, 1u, 1u);
            s.at(0x142f75u);
            if (flags.sf) {
                s.at(0x142fd7u);
                edx = eax;
                s.at(0x142fd9u);
                edx = flags.logic(edx & 0xe0u, 4u);
                s.at(0x142fdfu);
                flags.minus(edx, 0xc0u, 1u);
                s.at(0x142fe2u);
                if (flags.zf) {
                    s.at(0x142fe4u);
                    eax = flags.logic(eax & 0x1fu, 4u);
                    s.at(0x142fe9u);
                    ecx = eax;
                    s.at(0x142febu);
                    esi = 2u;
                    s.at(0x142ff0u);
                } else {
                    s.at(0x142ff2u);
                    edx = eax;
                    s.at(0x142ff4u);
                    edx = flags.logic(edx & 0xf0u, 4u);
                    s.at(0x142ffau);
                    flags.minus(edx, 0xe0u, 1u);
                    s.at(0x142ffdu);
                    if (flags.zf) {
                        s.at(0x142fffu);
                        eax = flags.logic(eax & 0xfu, 4u);
                        s.at(0x143004u);
                        ecx = eax;
                        s.at(0x143006u);
                        esi = 3u;
                        s.at(0x14300bu);
                    } else {
                        s.at(0x143010u);
                        edx = eax;
                        s.at(0x143012u);
                        edx = flags.logic(edx & 0xf8u, 4u);
                        s.at(0x143018u);
                        flags.minus(edx, 0xf0u, 1u);
                        s.at(0x14301bu);
                        if (flags.zf) {
                            s.at(0x14301du);
                            eax = flags.logic(eax & 7u, 4u);
                            s.at(0x143022u);
                            ecx = eax;
                            s.at(0x143024u);
                            esi = 4u;
                            s.at(0x143029u);
                        } else {
                            s.at(0x14302eu);
                            s.set(3, flags.logic(0u, 1u), 1u);
                            s.at(0x143030u);
                        }
                    }
                }
            } else {
                s.at(0x142f77u);
                ecx = eax;
                s.at(0x142f79u);
                esi = 1u;
            }
            if (s.reg(3, 1u)) {
                s.at(0x142f7eu);
                edx = 1u;
                for (;;) {
                    s.at(0x142f83u);
                    flags.minus(edx, esi, 4u);
                    s.at(0x142f85u);
                    if (!signed_less(s)) {
                        s.at(0x143035u);
                        flags.logic(s.reg(3, 1u), 1u);
                        s.at(0x143037u);
                        break;
                    }
                    eax = s.read(0x142f8bu, edi + edx, 1u);
                    s.at(0x142f8fu);
                    ebp = eax;
                    s.at(0x142f91u);
                    ebp = flags.logic(ebp & 0x3fu, 4u);
                    s.at(0x142f97u);
                    ecx = flags.shift(ecx, 6u, 4u);
                    s.at(0x142f9au);
                    s.set(0, flags.logic(eax & 0xc0u, 1u), 1u);
                    s.at(0x142f9cu);
                    ecx = flags.logic(ecx | ebp, 4u);
                    s.at(0x142f9eu);
                    flags.minus(eax & 0xffu, 0x80u, 1u);
                    s.at(0x142fa0u);
                    if (!flags.zf) {
                        s.at(0x142fa2u);
                        s.set(3, flags.logic(0u, 1u), 1u);
                    }
                    ebp = s.read(0x142fa4u, esp + 0x14u);
                    s.at(0x142fa8u);
                    edx = flags.increment(edx, 4u, false);
                    s.at(0x142fa9u);
                    flags.logic(s.reg(3, 1u), 1u);
                    s.at(0x142fabu);
                    if (flags.zf)
                        break;
                }
            }
            if (s.reg(3, 1u)) {
                eax = s.read(0x14303du, esp + 0x10u);
                s.at(0x143041u);
                eax = flags.plus(eax, esi, 4u);
                s.at(0x143043u);
            } else {
                eax = s.read(0x142fadu, esp + 0x10u);
                s.at(0x142fb1u);
                eax = flags.increment(eax, 4u, false);
            }
            s.at(0x142fb2u);
            flags.logic(s.reg(3, 1u), 1u);
            s.store(0x142fb4u, esp + 0x10u, eax);
            s.at(0x142fb8u);
            if (!flags.zf) {
                flags.minus(ebp, s.read(0x142fbeu, esp + 0x24u), 4u);
                s.at(0x142fc2u);
                if (signed_less(s)) {
                    s.at(0x142fc8u);
                    flags.minus(ecx, none, 4u);
                    s.at(0x142fcbu);
                    eax = s.read(0x142fcdu, esp + 0x20u);
                    store_word(s, 0x142fd1u, eax + ebp * 2u, ecx);
                    s.at(0x142fd5u);
                    s.at(0x143052u);
                    ebp = flags.increment(ebp, 4u, false);
                    s.store(0x143053u, esp + 0x14u, ebp);
                }
            }
            eax = s.read(0x143057u, esp + 0x1cu);
            edx = s.read(0x14305bu, esp + 0x10u);
            flags.minus(s.read(0x14305fu, edx + eax, 1u), 0u, 1u);
            s.at(0x143063u);
        } while (!flags.zf);
        edi = s.pop_word(0x143069u);
        esi = s.pop_word(0x14306au);
        ebx = s.pop_word(0x14306bu);
    }
    flags.minus(ebp, s.read(0x14306cu, esp + 0x18u), 4u);
    s.at(0x143070u);
    if (signed_less(s)) {
        eax = s.read(0x143072u, esp + 0x14u);
        store_word(s, 0x143076u, eax + ebp * 2u, 0u);
        ebp = s.pop_word(0x14307cu);
        s.at(0x14307du);
        esp = flags.plus(esp, 8u, 4u);
        s.finish(0x143080u, 0x1a9f89u, 12u);
    } else {
        s.at(0x143083u);
        flags.logic(ebp, 4u);
        s.at(0x143085u);
        if (!flags.zf && !flags.sf) {
            ecx = s.read(0x143087u, esp + 0x14u);
            store_word(s, 0x14308bu, ecx + ebp * 2u - 2u, 0u);
        }
        ebp = s.pop_word(0x143092u);
        s.at(0x143093u);
        esp = flags.plus(esp, 8u, 4u);
        s.finish(0x143096u, 0x1a9f89u, 12u);
    }
}

// 32A8ED's bounded copy and the original word/dword zero fill.
void copy_locale(Frame &s) {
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
            store_word(s, 0x32a904u, edi, value);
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
    s.finish(0x32a929u, 0x1a9f99u);
}

void write_localized_string(Frame &s, Word key) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    s.set(0, s.read(0x1a9f60u, edx + 0x18u, 1u), 1u);
    s.at(0x1a9f63u);
    esp = flags.minus(esp, 0x200u, 4u);
    s.at(0x1a9f69u);
    flags.logic(eax & 0xffu, 1u);
    s.at(0x1a9f6bu);
    if (!flags.zf) {
        s.push_word(0x1a9f6du, 0x100u);
        s.at(0x1a9f72u);
        eax = esp + 4u;
        s.push_word(0x1a9f76u, eax);
        eax = s.read(0x1a9f77u, esp + 0x20cu);
        s.push_word(0x1a9f7eu, 0x1a9f83u);
        find_string(s, key);
        s.push_word(0x1a9f83u, eax);
        s.push_word(0x1a9f84u, 0x1a9f89u);
        decode_utf8(s);
        s.push_word(0x1a9f89u, 0xffu);
        s.at(0x1a9f8eu);
        ecx = esp + 4u;
        s.push_word(0x1a9f92u, ecx);
        s.push_word(0x1a9f93u, esi);
        s.push_word(0x1a9f94u, 0x1a9f99u);
        copy_locale(s);
        s.at(0x1a9f99u);
        esp = flags.plus(esp, 12u, 4u);
        store_word(s, 0x1a9f9cu, esi + 0x1feu, 0u);
    }
    s.at(0x1a9fa5u);
    esp = flags.plus(esp, 0x200u, 4u);
    s.finish(0x1a9fabu, 0x1a9de5u, 4u);
}

void lookup(Frame &s, Word continuation, std::optional<Word> resident_key) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    s.push_word(0x1a9d90u, esi);
    s.at(0x1a9d91u);
    esi = eax;
    s.at(0x1a9d93u);
    flags.minus(esi, none, 4u);
    s.at(0x1a9d96u);
    if (!flags.zf) {
        eax = s.read(0x1a9d98u, language_cache);
        s.at(0x1a9d9du);
        flags.minus(eax, none, 4u);
        s.at(0x1a9da0u);
        if (flags.zf) {
            s.call(0x1a9da2u, 0x33a4a6u, 0x1a9da7u);
            s.push_word(0x1a9da7u, 0x1a9dacu);
            select_game_language(s);
            s.store(0x1a9dacu, language_cache, eax);
        }
        ecx = s.read(0x1a9db1u, tag_table);
        s.at(0x1a9db7u);
        esi = flags.logic(esi & 0xffffu, 4u);
        s.at(0x1a9dbdu);
        esi = flags.shift(esi, 4u, 4u);
        esi = s.read(0x1a9dc0u, esi + ecx + 8u);
        edx = std::bit_cast<std::int16_t>(std::uint16_t(s.read(0x1a9dc4u, esi + eax * 4u + 0x10u, 2u)));
        ecx = std::bit_cast<std::int16_t>(std::uint16_t(s.read(0x1a9dc9u, esi + eax * 4u + 0x12u, 2u)));
        esi = s.read(0x1a9dceu, esp + 8u);
        s.push_word(0x1a9dd2u, edx);
        s.at(0x1a9dd3u);
        edx = eax + 0xeu;
        eax = s.read(0x1a9dd6u, globals);
        s.at(0x1a9ddbu);
        edx = flags.product(edx, 0x1cu);
        s.at(0x1a9ddeu);
        edx = flags.plus(edx, eax, 4u);
        s.push_word(0x1a9de0u, 0x1a9de5u);
        write_localized_string(s, resident_key.value_or(edi));
    }
    esi = s.pop_word(0x1a9de5u);
    s.finish(0x1a9de6u, continuation, 4u);
}
} // namespace

void native_campaign_save_notice_locale_tu15(SourcePhysicsContactMemory &memory,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe,
    std::optional<std::uint32_t> resident_key) {
    const auto continuation = r(memory, abi.gp[4], 4u);
    if (continuation != 0x12e330u && continuation != 0x12e6adu)
        throw std::runtime_error("TU1.5 save notice requires its original save HUD frame");
    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    try {
        lookup(frame, continuation, resident_key);
    } catch (...) {
        abi = frame.save();
        throw;
    }
    abi = frame.save();
}
} // namespace halo2
