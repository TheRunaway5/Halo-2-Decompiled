#pragma once

#include "campaign/native_campaign_map_participant_identities_tu15.hpp"

namespace halo2::native_campaign_map_player_record_tu15 {
using namespace native_campaign_ai_behavior_score_detail;
namespace identity = native_campaign_map_participant_identities_tu15;

inline constexpr Word entry = 0x14ebe0u;
inline constexpr Word continuation = 0x14e74cu;
inline constexpr Word player_stride = 0x21cu;

inline void store(Frame &s, Word pc, Word address, Word value, unsigned width = 4u) {
    s.at(pc);
    w(s.memory, s.observe, pc, address, width, value);
}

inline Word signed_word(Word word) {
    return std::uint32_t(std::bit_cast<std::int16_t>(std::uint16_t(word)));
}

inline void find_machine(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    ecx = s.read(0x14ec1bu, identity::players);
    edi = s.read(0x14ec21u, ecx + 0x2cu);
    s.at(0x14ec24u);
    eax = flags.logic(0u, 4u);
    s.at(0x14ec26u);
    ecx = flags.plus(ecx, 0x30u, 4u);
    store(s, 0x14ec29u, esp + 0x18u, edi);
    store(s, 0x14ec2du, esp + 0x10u, ecx);
    do {
        s.at(0x14ec31u);
        ecx = eax;
        edi = 1u;
        s.at(0x14ec38u);
        edi = flags.shift(edi, ecx & 31u, 4u);
        ecx = s.read(0x14ec3au, esp + 0x18u);
        s.at(0x14ec3eu);
        flags.logic(ecx & edi, 4u);
        s.at(0x14ec40u);
        if (flags.zf) {
            ecx = s.read(0x14ec6bu, identity::player_pool);
        } else {
            edi = s.read(0x14ec42u, esp + 0x10u);
            s.at(0x14ec46u);
            esi = flags.plus(esi, 8u, 4u);
            s.at(0x14ec49u);
            edx = flags.logic(0u, 4u);
            s.set(2, s.read(0x14ec4bu, esp + 0x28u, 1u), 1u);
            s.at(0x14ec4fu);
            ecx = 3u;
            identity::compare_keys(s, 0x14ec54u);
            ecx = s.read(0x14ec57u, identity::player_pool);
            esi = s.read(0x14ec5du, esp + 0x2cu);
            s.at(0x14ec61u);
            if (flags.zf) {
                store(s, 0x14ec63u, esp + 0x14u, eax);
                s.at(0x14ec67u);
                eax = ebx;
                return;
            }
        }
        edi = s.read(0x14ec71u, esp + 0x10u);
        s.at(0x14ec75u);
        eax = flags.increment(eax, 4u, false);
        s.at(0x14ec76u);
        edi = flags.plus(edi, 6u, 4u);
        s.at(0x14ec79u);
        flags.minus(eax, identity::slots, 4u);
        store(s, 0x14ec7cu, esp + 0x10u, edi);
        s.at(0x14ec80u);
    } while (identity::smaller(s));
    s.at(0x14ec82u);
    eax = ebx;
}

inline void scan_active_slots(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    for (;;) {
        s.at(0x14ec90u);
        eax = flags.increment(eax, 4u, false);
        s.at(0x14ec91u);
        if (flags.sf)
            return;
        edi = s.read(0x14ec93u, ecx + 0x38u);
        s.at(0x14ec96u);
        flags.minus(eax, edi, 4u);
        store(s, 0x14ec98u, esp + 0x28u, edi);
        s.at(0x14ec9cu);
        if (!identity::smaller(s))
            return;
        esi = s.read(0x14ec9eu, ecx + 0x48u);
        bool occupied;
        do {
            s.at(0x14eca1u);
            ecx = eax;
            s.at(0x14eca3u);
            ecx = flags.logic(ecx & 31u, 4u);
            edi = 1u;
            s.at(0x14ecabu);
            edi = flags.shift(edi, ecx & 31u, 4u);
            s.at(0x14ecadu);
            ecx = eax;
            s.at(0x14ecafu);
            ecx = flags.right(ecx, 5u, 4u, true);
            flags.logic(s.read(0x14ecb2u, esi + 4u * ecx) & edi, 4u);
            s.at(0x14ecb5u);
            occupied = !flags.zf;
            if (occupied)
                break;
            ecx = s.read(0x14ecb7u, esp + 0x28u);
            s.at(0x14ecbbu);
            eax = flags.increment(eax, 4u, false);
            s.at(0x14ecbcu);
            flags.minus(eax, ecx, 4u);
            s.at(0x14ecbeu);
        } while (identity::smaller(s));
        if (occupied) {
            s.at(0x14ecc2u);
            flags.minus(eax, ebx, 4u);
            s.at(0x14ecc4u);
            if (!flags.zf) {
                ecx = s.read(0x14ecc6u, identity::player_pool);
                esi = s.read(0x14ecccu, ecx + 0x24u);
                edi = s.read(0x14eccfu, ecx + 0x44u);
                s.at(0x14ecd2u);
                esi = flags.product(esi, eax);
                s.at(0x14ecd5u);
                esi = flags.plus(esi, edi, 4u);
                store(s, 0x14ecd7u, esp + 0x28u, esi);
                s.at(0x14ecdbu);
                if (!flags.zf) {
                    esi = s.read(0x14ec86u, esp + 0x2cu);
                    continue;
                }
            }
        }
        esi = s.read(0x14ecddu, esp + 0x2cu);
        return;
    }
}

inline void seed_player_record(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    s.at(0x14ece1u);
    eax = flags.logic(0u, 4u);
    s.at(0x14ece3u);
    s.set(2, flags.minus(0u, edx & 0xffu, 1u), 1u);
    store(s, 0x14ece5u, ebp + 2u, eax, 2u);
    s.xmm[0] = s.scalar(0x14ece9u, 0x46a0d0u);
    store(s, 0x14ecf1u, ebp + 0x10u, ebx);
    s.at(0x14ecf4u);
    ecx = ebp + 4u;
    s.at(0x14ecf7u);
    edx = flags.borrow(edx, edx, 4u);
    s.at(0x14ecf9u);
    edx = flags.logic(edx & 8u, 4u);
    store(s, 0x14ecfcu, ebp + 2u, edx, 2u);
    s.at(0x14ed00u);
    edx = esi + 0xeu;
    edi = s.read(0x14ed03u, edx);
    store(s, 0x14ed05u, ecx, edi);
    edi = s.read(0x14ed07u, edx + 4u);
    store(s, 0x14ed0au, ecx + 4u, edi);
    edx = s.read(0x14ed0du, edx + 8u);
    store(s, 0x14ed10u, ecx + 8u, edx);
    s.set(1, s.read(0x14ed13u, esp + 0x14u, 2u), 2u);
    store(s, 0x14ed18u, ebp + 0x1au, ecx, 2u);
    s.at(0x14ed1cu);
    edx = esi + 8u;
    edi = s.read(0x14ed1fu, edx);
    s.at(0x14ed21u);
    ecx = ebp + 0x14u;
    store(s, 0x14ed24u, ecx, edi);
    s.set(2, s.read(0x14ed26u, edx + 4u, 2u), 2u);
    store(s, 0x14ed2au, ecx + 4u, edx, 2u);
    s.set(1, s.read(0x14ed2eu, esi + 2u, 2u), 2u);
    store(s, 0x14ed32u, ebp + 0x1cu, ecx, 2u);
    edx = s.read(0x14ed36u, esi + 4u);
    store(s, 0x14ed39u, ebp + 0x3eu, 0u, 1u);
    store(s, 0x14ed3cu, ebp + 0x17eu, 0u, 2u);
    store(s, 0x14ed43u, ebp + 0x17cu, 0u, 2u);
    store(s, 0x14ed4au, ebp + 0x194u, 0u);
    store(s, 0x14ed50u, ebp + 0x18cu, 0u);
    store(s, 0x14ed56u, ebp + 0x1a7u, 0u, 1u);
    store(s, 0x14ed5cu, ebp + 0x190u, 0u);
    store(s, 0x14ed62u, ebp + 0x20u, edx);
    store(s, 0x14ed65u, ebp + 0x28u, ebx, 2u);
    store(s, 0x14ed69u, ebp + 0x24u, ebx);
    store(s, 0x14ed6cu, ebp + 0x2cu, ebx);
    store(s, 0x14ed6fu, ebp + 0x30u, ebx);
    store(s, 0x14ed72u, ebp + 0x34u, ebx);
    store(s, 0x14ed75u, ebp + 0x2au, ebx, 2u);
    store(s, 0x14ed79u, ebp + 0x174u, ebx);
    store(s, 0x14ed7fu, ebp + 0x184u, ebx);
    store(s, 0x14ed85u, ebp + 0x188u, ebx, 2u);
    store(s, 0x14ed8cu, ebp + 0x19cu, std::bit_cast<Word>(_mm_cvtss_f32(s.xmm[0])));
    store(s, 0x14ed94u, ebp + 0x1a4u, ebx, 2u);
    store(s, 0x14ed9bu, ebp + 0x1a0u, ebx);
    store(s, 0x14eda1u, ebp + 0x1b0u, ebx);
    store(s, 0x14eda7u, ebp + 0x1a8u, ebx, 1u);
    s.at(0x14edadu);
    eax = ebp + 0x1d8u;
    s.at(0x14edb3u);
    ecx = 8u;
    do {
        store(s, 0x14edb8u, eax, ebx, 2u);
        s.at(0x14edbbu);
        eax = flags.plus(eax, 8u, 4u);
        s.at(0x14edbeu);
        ecx = flags.increment(ecx, 4u, true);
        s.at(0x14edbfu);
    } while (!flags.zf);
}

inline void assign_controller(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    s.set(0, s.read(0x14edceu, ebp + 0x1au, 2u), 2u);
    s.at(0x14edd2u);
    flags.minus(eax, ebx, 2u);
    s.at(0x14edd5u);
    if (flags.zf)
        return;
    s.at(0x14edd7u);
    edx = signed_word(eax);
    eax = s.read(0x14eddau, identity::players);
    flags.minus(edx, s.read(0x14eddfu, eax + 0x98u), 4u);
    s.at(0x14ede5u);
    if (!flags.zf)
        return;
    esi = s.read(0x14ede7u, esp + 0x2cu);
    ecx = signed_word(s.read(0x14edebu, esi + 2u, 2u));
    edx = s.read(0x14edefu, esp + 0x24u);
    s.push_word(0x14edf3u, ecx);
    s.push_word(0x14edf4u, edx);
    s.call(0x14edf5u, 0x151c90u, 0x14edfau, 8u);
    edi = s.read(0x14edfau, esi + 4u);
    eax = s.read(0x14edfdu, identity::player_pool);
    esi = s.read(0x14ee02u, eax + 0x44u);
    edx = s.read(0x14ee05u, esp + 0x1cu);
    eax = s.read(0x14ee09u, esi + edx + 0x24u);
    s.at(0x14ee0du);
    esi = flags.plus(esi, edx, 4u);
    s.at(0x14ee0fu);
    flags.minus(eax, edi, 4u);
    s.at(0x14ee11u);
    if (flags.zf)
        return;
    s.at(0x14ee13u);
    flags.minus(edi, ebx, 4u);
    s.at(0x14ee15u);
    if (flags.zf) {
        ecx = s.read(0x14ee17u, identity::players);
        store(s, 0x14ee1du, ecx + eax * 4u + 0x1cu, ebx);
        const auto count = flags.increment(s.read(0x14ee21u, ecx + 0xau, 2u), 2u, true);
        store(s, 0x14ee21u, ecx + 0xau, count, 2u);
        store(s, 0x14ee25u, esi + 0x24u, ebx);
    } else {
        s.push_word(0x14ee2au, ebx);
        ebx = s.read(0x14ee2bu, esp + 0x28u);
        s.push_word(0x14ee2fu, ebx);
        s.call(0x14ee30u, 0x151d30u, 0x14ee35u, 8u);
        eax = s.read(0x14ee35u, identity::players);
        store(s, 0x14ee3au, esi + 0x24u, edi);
        store(s, 0x14ee3du, eax + edi * 4u + 0x1cu, ebx);
        const auto count = flags.increment(s.read(0x14ee41u, eax + 0xau, 2u), 2u, false);
        store(s, 0x14ee41u, eax + 0xau, count, 2u);
    }
}

inline void initialize_record(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    s.at(entry);
    esp = flags.minus(esp, 0x10u, 4u);
    eax = s.read(0x14ebe3u, esp + 0x14u);
    ecx = s.read(0x14ebe7u, identity::player_pool);
    s.set(2, s.read(0x14ebedu, esp + 0x18u, 1u), 1u);
    s.at(0x14ebf1u);
    eax = flags.logic(eax & 0xffffu, 4u);
    s.at(0x14ebf6u);
    eax = flags.product(eax, player_stride);
    s.push_word(0x14ebfcu, ebx);
    s.push_word(0x14ebfdu, ebp);
    ebp = s.read(0x14ebfeu, ecx + 0x44u);
    s.push_word(0x14ec01u, esi);
    esi = s.read(0x14ec02u, esp + 0x28u);
    s.at(0x14ec06u);
    ebp = flags.plus(ebp, eax, 4u);
    store(s, 0x14ec08u, esp + 0x18u, eax);
    s.set(0, s.read(0x14ec0cu, esi + 1u, 1u), 1u);
    s.at(0x14ec0fu);
    ebx = flags.logic(identity::none, 4u);
    s.at(0x14ec12u);
    flags.logic(eax & 0xffu, 1u);
    s.push_word(0x14ec14u, edi);
    store(s, 0x14ec15u, esp + 0x14u, ebx);
    s.at(0x14ec19u);
    if (flags.zf) {
        find_machine(s);
    } else {
        s.at(0x14ec67u);
        eax = ebx;
    }
    scan_active_slots(s);
    seed_player_record(s);
    ecx = s.read(0x14edc1u, esp + 0x24u);
    s.at(0x14edc5u);
    eax = esi + 0x1cu;
    s.push_word(0x14edc8u, ecx);
    s.call(0x14edc9u, 0x14e9e0u, 0x14edceu, 4u);
    assign_controller(s);
    ecx = s.read(0x14ee45u, esp + 0x2cu);
    s.set(0, s.read(0x14ee49u, ecx + 1u, 1u), 1u);
    s.at(0x14ee4cu);
    flags.logic(eax & 0xffu, 1u);
    s.at(0x14ee4eu);
    if (!flags.zf) {
        edx = s.read(0x14ee50u, 0x51df54u);
        const auto marked = flags.logic(s.read(0x14ee56u, ebp + 2u, 1u) | 2u, 1u);
        store(s, 0x14ee56u, ebp + 2u, marked, 1u);
        eax = s.read(0x14ee5au, edx + 8u);
        store(s, 0x14ee5du, ebp + 0x10u, eax);
    }
    edi = s.pop_word(0x14ee60u);
    esi = s.pop_word(0x14ee61u);
    ebp = s.pop_word(0x14ee62u);
    ebx = s.pop_word(0x14ee63u);
    s.at(0x14ee64u);
    esp = flags.plus(esp, 0x10u, 4u);
    s.finish(0x14ee67u, continuation, 12u);
}

inline void run(SourcePhysicsContactMemory &memory, SourcePhysicsWorldRuntimeAbi &abi,
    SourcePhysicsFactoryFloatingPoint fp, const SourcePhysicsWorldRuntimeServices &services,
    const SourcePhysicsContactRecordObserver &observe = {}) {
    if (r(memory, abi.gp[4], 4u) != continuation)
        throw std::runtime_error("Campaign player record requires its original player creation caller");
    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    try {
        initialize_record(frame);
    } catch (...) {
        abi = frame.save();
        throw;
    }
    abi = frame.save();
}
} // namespace halo2::native_campaign_map_player_record_tu15
