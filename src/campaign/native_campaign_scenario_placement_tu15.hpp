#pragma once

#include "campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp"
#include "campaign/native_campaign_bsp_object_retirement_tu15.hpp"

namespace halo2::native_campaign_scenario_placement_tu15 {
using namespace native_campaign_ai_behavior_score_detail;

inline constexpr Word entry = 0xd7aa0u;
inline constexpr Word call_site = 0x191dfeu;
inline constexpr Word join = 0x191e03u;
inline constexpr Word scenario = 0x4ecc20u;
inline constexpr Word descriptors = 0x474b90u;

inline Word signed_short(Word value) {
    return Word(std::bit_cast<std::int16_t>(std::uint16_t(value)));
}

inline Word signed_byte(Word value) {
    return Word(std::bit_cast<std::int8_t>(std::uint8_t(value)));
}

inline void store_byte(Frame &s, Word site, Word address, Word byte) {
    s.at(site);
    w(s.memory, s.observe, site, address, 1u, byte);
}

inline bool admitted_placement_kind(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    s.at(0xd7de8u);
    flags.minus(ecx & 0xffffu, 0xffffu, 2u);
    s.at(0xd7decu);
    if (flags.zf)
        return false;
    s.at(0xd7deeu);
    edx = signed_short(ecx);
    ecx = signed_byte(s.read(0xd7df1u, esi + 0x2eu, 1u));
    s.at(0xd7df5u);
    flags.logic(ecx, 4u);
    s.at(0xd7df7u);
    if (flags.sf != flags.of) {
        s.at(0xd7df9u);
        esi = flags.logic(0u, 4u);
        s.at(0xd7dfbu);
    } else {
        s.at(0xd7dfdu);
        flags.minus(ecx, 12u, 4u);
        s.at(0xd7e00u);
        if (flags.zf || flags.sf != flags.of)
            return true;
        s.at(0xd7e02u);
        esi = 12u;
    }
    s.at(0xd7e07u);
    flags.minus(esi, ecx, 4u);
    s.at(0xd7e09u);
    return flags.zf;
}

inline void get_placement_palette_row(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    ecx = s.read(0xd7e0bu, descriptors + ecx * 4u);
    s.set(1, s.read(0xd7e12u, ecx + 0xcu, 2u), 2u);
    s.at(0xd7e16u);
    flags.minus(ecx & 0xffffu, 0xffffu, 2u);
    s.at(0xd7e1au);
    if (flags.zf)
        return;
    esi = s.read(0xd7e1cu, esp + 8u);
    s.at(0xd7e20u);
    ecx = signed_short(ecx);
    s.at(0xd7e23u);
    ecx = flags.plus(ecx, esi, 4u);
    s.at(0xd7e25u);
    flags.logic(edx, 4u);
    s.at(0xd7e27u);
    bool in_range = false;
    if (flags.sf != flags.of) {
        s.at(0xd7e29u);
        esi = flags.logic(0u, 4u);
        s.at(0xd7e2bu);
    } else {
        esi = s.read(0xd7e2du, ecx);
        s.at(0xd7e2fu);
        esi = flags.increment(esi, 4u, true);
        s.at(0xd7e30u);
        flags.minus(edx, esi, 4u);
        s.at(0xd7e32u);
        in_range = flags.zf || flags.sf != flags.of;
    }
    if (!in_range) {
        s.at(0xd7e34u);
        flags.minus(esi, edx, 4u);
        s.at(0xd7e36u);
        if (!flags.zf)
            return;
    }
    eax = s.read(0xd7e38u, ecx + 4u);
    s.at(0xd7e3bu);
    edx *= 5u;
    s.at(0xd7e3eu);
    eax += edx * 8u;
}

inline void placement_palette_row(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    s.push_word(0xd7de0u, esi);
    s.at(0xd7de1u);
    esi = eax;
    s.set(1, s.read(0xd7de3u, esi, 2u), 2u);
    s.at(0xd7de6u);
    eax = s.flags.logic(0u, 4u);
    if (admitted_placement_kind(s))
        get_placement_palette_row(s);
    esi = s.pop_word(0xd7e41u);
    s.finish(0xd7e42u, 0xd7f5eu, 4u);
}

inline void placement_policy(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    ecx = signed_byte(s.read(0xd7fb0u, edx + 0x30u, 1u));
    s.at(0xd7fb4u);
    eax = flags.logic(0xffffffffu, 4u);
    s.at(0xd7fb7u);
    ecx = flags.minus(ecx, 0u, 4u);
    s.at(0xd7fbau);
    if (!flags.zf) {
        s.at(0xd7fbcu);
        ecx = flags.increment(ecx, 4u, true);
        s.at(0xd7fbdu);
        if (!flags.zf) {
            s.at(0xd7fbfu);
            ecx = flags.increment(ecx, 4u, true);
            s.at(0xd7fc0u);
            if (flags.zf) {
                s.at(0xd7fc2u);
                eax = 2u;
                s.finish(0xd7fc7u, 0xd7f84u);
                return;
            }
            s.finish(0xd7ff3u, 0xd7f84u);
            return;
        }
    } else {
        ecx = signed_byte(s.read(0xd7fcbu, edx + 0x2fu, 1u));
        s.at(0xd7fcfu);
        ecx = flags.minus(ecx, 0u, 4u);
        s.at(0xd7fd2u);
        if (!flags.zf) {
            s.at(0xd7fd4u);
            ecx = flags.increment(ecx, 4u, true);
            s.at(0xd7fd5u);
            if (!flags.zf) {
                s.finish(0xd7ff3u, 0xd7f84u);
                return;
            }
            flags.minus(s.read(0xd7fd7u, edx + 0x2cu, 2u), eax & 0xffffu, 2u);
            s.at(0xd7fdbu);
            if (!flags.zf) {
                s.set(1, s.read(0xd7fddu, edx + 0x2eu, 1u), 1u);
                s.at(0xd7fe0u);
                eax = 1u;
                s.at(0xd7fe5u);
                eax = flags.shift(eax, ecx & 31u, 4u);
                s.at(0xd7fe7u);
                flags.logic(eax & 0x181fu, 4u);
                s.at(0xd7fecu);
                if (flags.zf) {
                    s.at(0xd7feeu);
                    eax = 1u;
                    s.finish(0xd7ff3u, 0xd7f84u);
                    return;
                }
            }
        } else {
            s.at(0xd7feeu);
            eax = 1u;
            s.finish(0xd7ff3u, 0xd7f84u);
            return;
        }
    }
    s.at(0xd7fc8u);
    eax = flags.logic(0u, 4u);
    s.finish(0xd7fcau, 0xd7f84u);
}

inline void placement_eligible(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    s.push_word(0xd7f30u, ecx);
    s.push_word(0xd7f31u, ebx);
    s.set(3, s.read(0xd7f32u, esi + 4u, 1u), 1u);
    s.push_word(0xd7f35u, edi);
    s.set(7, s.read(0xd7f36u, esi + 2u, 2u), 2u);
    s.at(0xd7f3au);
    s.set(3, ~ebx, 1u);
    s.at(0xd7f3cu);
    s.set(3, flags.logic(ebx & 1u, 1u), 1u);
    s.at(0xd7f3fu);
    flags.minus(edi & 0xffffu, 0xffffu, 2u);
    store_byte(s, 0xd7f43u, esp + 11u, 0u);
    s.at(0xd7f48u);
    if (!flags.zf) {
        store_byte(s, 0xd7f4au, esp + 11u, 1u);
        s.at(0xd7f4fu);
    } else {
        eax = s.read(0xd7f51u, scenario);
        s.push_word(0xd7f56u, eax);
        s.at(0xd7f57u);
        eax = esi;
        s.push_word(0xd7f59u, 0xd7f5eu);
        placement_palette_row(s);
        s.at(0xd7f5eu);
        flags.logic(eax, 4u);
        s.at(0xd7f60u);
        if (!flags.zf) {
            edx = s.read(0xd7f62u, eax + 4u);
            s.at(0xd7f65u);
            flags.minus(edx, 0xffffffffu, 4u);
            s.at(0xd7f68u);
            if (!flags.zf) {
                ecx = signed_byte(s.read(0xd7f6au, esi + 0x2eu, 1u));
                s.push_word(0xd7f6eu, 0xd7f73u);
                native_campaign_bsp_object_retirement_tu15::classify_object_definition(s, 0xd7f73u);
                store_byte(s, 0xd7f73u, esp + 11u, eax);
            }
        }
    }
    s.at(0xd7f77u);
    flags.minus(edi & 0xffffu, 0xffffu, 2u);
    s.at(0xd7f7bu);
    bool include = true;
    if (flags.zf) {
        s.at(0xd7f7du);
        edx = esi;
        s.push_word(0xd7f7fu, 0xd7f84u);
        placement_policy(s);
        s.at(0xd7f84u);
        flags.minus(eax, 1u, 4u);
        s.at(0xd7f87u);
        if (flags.zf) {
            s.at(0xd7f89u);
            s.set(0, flags.logic(0u, 1u), 1u);
            s.at(0xd7f8bu);
            include = false;
        }
    }
    if (include) {
        s.at(0xd7f8du);
        s.set(0, 1u, 1u);
    }
    edi = s.pop_word(0xd7f8fu);
    s.at(0xd7f90u);
    flags.logic(ebx & 255u, 1u);
    ebx = s.pop_word(0xd7f92u);
    s.at(0xd7f93u);
    if (!flags.zf) {
        s.set(1, s.read(0xd7f95u, esp + 3u, 1u), 1u);
        s.at(0xd7f99u);
        flags.logic(ecx & 255u, 1u);
        s.at(0xd7f9bu);
        if (flags.zf) {
            s.at(0xd7f9du);
            flags.logic(eax & 255u, 1u);
            s.at(0xd7f9fu);
        }
        if (!flags.zf) {
            s.at(0xd7fa1u);
            eax = 1u;
            ecx = s.pop_word(0xd7fa6u);
            s.finish(0xd7fa7u, 0xd7b16u);
            return;
        }
    }
    s.at(0xd7fa8u);
    eax = flags.logic(0u, 4u);
    ecx = s.pop_word(0xd7faau);
    s.finish(0xd7fabu, 0xd7b16u);
}

inline void construct_placement(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    ecx = s.read(0xd7b05u, ebp + 4u);
    s.at(0xd7b08u);
    esi = ebx;
    esi = s.flags.product(esi, s.read(0xd7b0au, esp + 0x1cu));
    s.at(0xd7b0fu);
    esi = s.flags.plus(esi, ecx, 4u);
    s.push_word(0xd7b11u, 0xd7b16u);
    placement_eligible(s);
    store_byte(s, 0xd7b16u, esp + 0x13u, eax);
    s.set(0, s.read(0xd7b1au, esp + 0x2cu, 1u), 1u);
    s.at(0xd7b1eu);
    s.flags.logic(eax & 255u, 1u);
    s.at(0xd7b20u);
    if (!s.flags.zf) {
        s.at(0xd7b22u);
        edi = esi + 0x28u;
        s.call(0xd7b25u, 0xc1790u, 0xd7b2au);
        s.at(0xd7b2au);
        s.flags.minus(eax, 0xffffffffu, 4u);
        edi = s.read(0xd7b2du, esp + 0x14u);
        s.at(0xd7b31u);
        if (!s.flags.zf)
            return;
    }
    s.set(0, s.read(0xd7b33u, esp + 0x13u, 1u), 1u);
    s.at(0xd7b37u);
    s.flags.logic(eax & 255u, 1u);
    s.at(0xd7b39u);
    if (!s.flags.zf) {
        eax = s.read(0xd7b3bu, esp + 0x20u);
        s.push_word(0xd7b3fu, 1u);
        s.push_word(0xd7b41u, 1u);
        s.push_word(0xd7b43u, eax);
        s.push_word(0xd7b44u, ebx);
        s.push_word(0xd7b45u, edi);
        s.at(0xd7b46u);
        eax = esi;
        s.call(0xd7b48u, 0xc1120u, 0xd7b4du, 20u);
        s.call(0xd7b4du, 0xc13b0u, 0xd7b52u);
    }
}

inline void scan_type(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    ecx = s.read(0xd7ac0u, descriptors + edi * 4u);
    s.at(0xd7ac7u);
    eax = flags.logic(0xffffffffu, 4u);
    flags.minus(s.read(0xd7acau, ecx + 0xau, 2u), eax, 2u);
    s.at(0xd7aceu);
    if (flags.zf)
        return;
    flags.minus(s.read(0xd7ad4u, ecx + 0xcu, 2u), eax, 2u);
    s.at(0xd7ad8u);
    if (flags.zf)
        return;
    s.at(0xd7adeu);
    eax = ecx;
    esi = signed_short(s.read(0xd7ae0u, eax + 0xeu, 2u));
    ebp = signed_short(s.read(0xd7ae4u, eax + 0xau, 2u));
    eax = signed_short(s.read(0xd7ae8u, ecx + 0xcu, 2u));
    s.at(0xd7aecu);
    eax = flags.plus(eax, edx, 4u);
    s.at(0xd7aeeu);
    ebp = flags.plus(ebp, edx, 4u);
    s.store(0xd7af0u, esp + 0x20u, eax);
    eax = s.read(0xd7af4u, ebp);
    s.at(0xd7af7u);
    ebx = flags.logic(0u, 4u);
    s.at(0xd7af9u);
    flags.minus(eax, ebx, 4u);
    s.store(0xd7afbu, esp + 0x1cu, esi);
    s.store(0xd7affu, esp + 0x18u, ebx);
    s.at(0xd7b03u);
    if (flags.zf || flags.sf != flags.of)
        return;
    do {
        construct_placement(s);
        eax = s.read(0xd7b52u, esp + 0x18u);
        s.at(0xd7b56u);
        eax = flags.increment(eax, 4u, false);
        s.at(0xd7b57u);
        ebx = signed_short(eax);
        s.store(0xd7b5au, esp + 0x18u, eax);
        flags.minus(ebx, s.read(0xd7b5eu, ebp), 4u);
        s.at(0xd7b61u);
    } while (flags.sf != flags.of);
    edx = s.read(0xd7b63u, esp + 0x24u);
}

inline void scan(Frame &s, Word continuation) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    s.at(entry);
    esp = flags.minus(esp, 0x18u, 4u);
    edx = s.read(0xd7aa3u, scenario);
    s.push_word(0xd7aa9u, ebx);
    s.push_word(0xd7aaau, ebp);
    s.push_word(0xd7aabu, esi);
    s.push_word(0xd7aacu, edi);
    s.at(0xd7aadu);
    edi = flags.logic(0u, 4u);
    s.store(0xd7aafu, esp + 0x24u, edx);
    s.store(0xd7ab3u, esp + 0x14u, edi);
    s.at(0xd7ab7u);
    do {
        scan_type(s);
        s.at(0xd7b67u);
        edi = flags.increment(edi, 4u, false);
        s.at(0xd7b68u);
        flags.minus(edi, 13u, 4u);
        s.store(0xd7b6bu, esp + 0x14u, edi);
        s.at(0xd7b6fu);
    } while (flags.sf != flags.of);
    edi = s.pop_word(0xd7b75u);
    esi = s.pop_word(0xd7b76u);
    ebp = s.pop_word(0xd7b77u);
    ebx = s.pop_word(0xd7b78u);
    s.at(0xd7b79u);
    esp = flags.plus(esp, 0x18u, 4u);
    s.finish(0xd7b7cu, continuation, 4u);
}

inline void run(SourcePhysicsContactMemory &memory, SourcePhysicsWorldRuntimeAbi &abi,
    SourcePhysicsFactoryFloatingPoint fp, const SourcePhysicsWorldRuntimeServices &services,
    const SourcePhysicsContactRecordObserver &observe = {}) {
    const auto continuation = r(memory, abi.gp[4], 4u);
    if (continuation != join && continuation != 0x6c5d3u && continuation != 0x15ca97u)
        throw std::runtime_error("Automatic scenario placement requires its original caller frame");
    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    try {
        scan(frame, continuation);
    } catch (...) {
        abi = frame.save();
        throw;
    }
    abi = frame.save();
}

} // namespace halo2::native_campaign_scenario_placement_tu15
