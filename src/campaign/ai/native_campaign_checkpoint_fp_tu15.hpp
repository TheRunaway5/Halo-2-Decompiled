#pragma once

#include "native_campaign_ai_behavior_score_frame_tu15.hpp"

namespace halo2::native_campaign_checkpoint_fp_tu15 {
using namespace native_campaign_ai_behavior_score_detail;

struct ExceptionMapping {
    Word test, mask, merge, result;
};

inline void exceptions_to_crt(Frame &s, Word source, const ExceptionMapping (&map)[6]) {
    for (const auto &field : map) {
        s.at(field.test);
        s.flags.logic(source & field.mask, 1u);
        s.at(field.test + 3u);
        if (s.flags.zf)
            continue;
        if (field.result == 0x10u) {
            s.push_word(field.merge, field.result);
            s.gp[0] = s.pop_word(field.merge + 2u);
        } else {
            s.at(field.merge);
            s.gp[0] = s.flags.logic(s.gp[0] | field.result, 4u);
        }
    }
}

inline void decode_control(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    constexpr ExceptionMapping masks[] = {{0x32b26eu, 1u, 0x32b273u, 0x10u},
        {0x32b276u, 4u, 0x32b27bu, 8u}, {0x32b27eu, 8u, 0x32b283u, 4u},
        {0x32b286u, 0x10u, 0x32b28bu, 2u}, {0x32b28eu, 0x20u, 0x32b293u, 1u},
        {0x32b296u, 2u, 0x32b29bu, 0x80000u}};
    s.at(0x32b26cu);
    eax = flags.logic(0u, 4u);
    exceptions_to_crt(s, ebx, masks);
    s.push_word(0x32b2a0u, ebp);
    s.at(0x32b2a1u);
    edx = ebx & 0xffffu;
    s.push_word(0x32b2a4u, esi);
    s.at(0x32b2a5u);
    ecx = edx;
    s.at(0x32b2a7u);
    esi = 0xc00u;
    s.at(0x32b2acu);
    ecx = flags.logic(ecx & esi, 4u);
    s.push_word(0x32b2aeu, edi);
    s.at(0x32b2afu);
    edi = 0x300u;
    s.at(0x32b2b4u);
    ebp = 0x200u;
    s.at(0x32b2b9u);
    if (ecx) {
        const Word value = ecx >> 2u;
        constexpr Word sites[] = {0x32b2d7u, 0x32b2d3u, 0x32b2cfu};
        s.at(sites[(value >> 8u) - 1u]);
        eax = flags.logic(eax | value, 4u);
    }
    s.at(0x32b2dcu);
    edx = flags.logic(edx & edi, 4u);
    s.at(0x32b2deu);
    if (edx == 0u || edx == ebp) {
        s.at(edx ? 0x32b2e4u : 0x32b2ebu);
        eax = flags.logic(eax | (edx ? 0x10000u : 0x20000u), 4u);
    }
    s.at(0x32b2f0u);
    flags.logic((ebx >> 8u) & 0x10u, 1u);
    edi = s.pop_word(0x32b2f3u);
    esi = s.pop_word(0x32b2f4u);
    ebp = s.pop_word(0x32b2f5u);
    s.at(0x32b2f6u);
    if (!flags.zf) {
        s.at(0x32b2f8u);
        eax = flags.logic(eax | 0x40000u, 4u);
    }
    s.finish(0x32b2fdu, 0x32b3e7u);
}

inline void encode_control(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    constexpr ExceptionMapping masks[] = {{0x32b300u, 0x10u, 0x32b305u, 1u},
        {0x32b306u, 8u, 0x32b30bu, 4u}, {0x32b30eu, 4u, 0x32b313u, 8u},
        {0x32b316u, 2u, 0x32b31bu, 0x10u}, {0x32b31eu, 1u, 0x32b323u, 0x20u},
        {0x32b326u, 0x80000u, 0x32b32eu, 2u}};
    s.at(0x32b2feu);
    eax = flags.logic(0u, 4u);
    for (const auto &field : masks) {
        s.at(field.test);
        flags.logic(ebx & field.mask, field.mask > 0xffu ? 4u : 1u);
        s.at(field.merge - 2u);
        if (!flags.zf) {
            s.at(field.merge);
            eax = field.result == 1u ? flags.increment(eax, 4u, false)
                                     : flags.logic(eax | field.result, 4u);
        }
    }
    s.at(0x32b331u);
    ecx = ebx;
    s.at(0x32b333u);
    edx = 0x300u;
    s.at(0x32b338u);
    ecx = flags.logic(ecx & edx, 4u);
    s.push_word(0x32b33au, esi);
    s.at(0x32b33bu);
    esi = 0x200u;
    s.at(0x32b340u);
    if (ecx) {
        constexpr Word sites[] = {0x32b360u, 0x32b359u, 0x32b352u};
        s.at(sites[(ecx >> 8u) - 1u]);
        eax = flags.logic(eax | (ecx << 2u), 4u);
    }
    s.at(0x32b365u);
    ecx = ebx;
    s.at(0x32b367u);
    ecx = flags.logic(ecx & 0x30000u, 4u);
    s.at(0x32b36du);
    if (ecx == 0u || ecx == 0x10000u) {
        s.at(ecx ? 0x32b377u : 0x32b37bu);
        eax = flags.logic(eax | (ecx ? esi : edx), 4u);
    }
    s.at(0x32b37du);
    flags.logic(ebx & 0x40000u, 4u);
    esi = s.pop_word(0x32b383u);
    s.at(0x32b384u);
    if (!flags.zf) {
        s.at(0x32b386u);
        eax = flags.logic(eax | 0x1000u, 4u);
    }
    s.finish(0x32b38bu, 0x32b3fdu);
}

inline void control(Frame &s, Word continuation) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    s.require_x87();
    s.push_word(0x32b3d6u, ebp);
    s.at(0x32b3d7u);
    ebp = esp;
    s.push_word(0x32b3d9u, ecx);
    s.push_word(0x32b3dau, ebx);
    s.at(0x32b3dbu);
    std::uint16_t control{};
    asm volatile("fnstcw %0" : "=m"(control));
    s.at(0x32b3dcu);
    w(s.memory, s.observe, 0x32b3dcu, ebp - 4u, 2u, control);
    ebx = s.read(0x32b3dfu, ebp - 4u);
    s.push_word(0x32b3e2u, 0x32b3e7u);
    decode_control(s);
    s.at(0x32b3e7u);
    ebx = eax;
    eax = s.read(0x32b3e9u, ebp + 0xcu);
    s.at(0x32b3ecu);
    eax = ~eax;
    s.at(0x32b3eeu);
    ebx = flags.logic(ebx & eax, 4u);
    eax = s.read(0x32b3f0u, ebp + 8u);
    eax = flags.logic(eax & s.read(0x32b3f3u, ebp + 0xcu), 4u);
    s.at(0x32b3f6u);
    ebx = flags.logic(ebx | eax, 4u);
    s.push_word(0x32b3f8u, 0x32b3fdu);
    encode_control(s);
    s.store(0x32b3fdu, ebp + 0xcu, eax);
    control = std::uint16_t(s.read(0x32b400u, ebp + 0xcu, 2u));
    asm volatile("fldcw %0" :: "m"(control) : "memory");
    s.at(0x32b403u);
    eax = ebx;
    ebx = s.pop_word(0x32b405u);
    esp = ebp;
    ebp = s.pop_word(0x32b406u);
    s.finish(0x32b407u, continuation);
}

inline void clear(Frame &s, Word continuation) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    constexpr ExceptionMapping status[] = {{0x32b392u, 1u, 0x32b397u, 0x10u},
        {0x32b39au, 4u, 0x32b39fu, 8u}, {0x32b3a2u, 8u, 0x32b3a7u, 4u},
        {0x32b3aau, 0x10u, 0x32b3afu, 2u}, {0x32b3b2u, 0x20u, 0x32b3b7u, 1u},
        {0x32b3bau, 2u, 0x32b3bfu, 0x80000u}};
    s.require_x87();
    s.push_word(0x32b3c5u, ecx);
    s.at(0x32b3c6u);
    w(s.memory, s.observe, 0x32b3c6u, esp, 2u, s.fp.word());
    s.at(0x32b3c9u);
    asm volatile("fnclex" ::: "memory");
    s.fp.status &= 0x7f00u;
    const auto argument = s.read(0x32b3cbu, esp);
    s.push_word(0x32b3cbu, argument);
    s.push_word(0x32b3ceu, 0x32b3d3u);
    s.set(1, s.read(0x32b38cu, esp + 4u, 1u), 1u);
    s.at(0x32b390u);
    eax = s.flags.logic(0u, 4u);
    exceptions_to_crt(s, ecx, status);
    s.finish(0x32b3c4u, 0x32b3d3u);
    ecx = s.pop_word(0x32b3d3u);
    ecx = s.pop_word(0x32b3d4u);
    s.finish(0x32b3d5u, continuation);
}
} // namespace halo2::native_campaign_checkpoint_fp_tu15
