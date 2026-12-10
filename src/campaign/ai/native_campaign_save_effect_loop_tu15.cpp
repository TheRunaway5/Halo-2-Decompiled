#include "halo2/native_campaign_save_effect_loop_tu15.hpp"

#include "halo2/native_campaign_save_effect_entry_tu15.hpp"
#include "halo2/source_effect_location_admission.hpp"
#include "native_campaign_ai_behavior_score_frame_tu15.hpp"

namespace halo2 {
namespace {
using namespace native_campaign_ai_behavior_score_detail;

enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };
constexpr Word none = 0xffffffffu;
constexpr Word effects = 0x4f720cu;
constexpr Word locations = 0x4f7208u;
constexpr Word players = 0x4f54f4u;
constexpr Word object_pool = 0x4ecbd0u;
constexpr Word tags = 0x4f0414u;
constexpr Word effect_return = 0x22cbfau;

std::int32_t signed_word(Word value) {
    return std::bit_cast<std::int32_t>(value);
}

Word signed_half(Word value) {
    return Word(std::bit_cast<std::int16_t>(std::uint16_t(value)));
}

// Both loops use the original signed horizon and bitmap cursor. The result
// leaves the selected index and the last bitmap word/mask in the caller ABI.
bool scan_occupied(Frame &frame, Word pool, Register horizon, Register mask,
    Word horizon_site, Word bitmap_site, Word test_site) {
    auto &g = frame.gp;
    g[horizon] = frame.read(horizon_site, pool + 0x38u);
    frame.flags.minus(g[eax], g[horizon], 4u);
    if (signed_word(g[eax]) >= signed_word(g[horizon]))
        return false;
    g[edx] = frame.read(bitmap_site, pool + 0x48u);
    do {
        g[mask] = 1u << (g[eax] & 31u);
        g[ecx] = frame.flags.right(g[eax], 5u, 4u, true);
        const auto occupied = frame.read(test_site, g[edx] + g[ecx] * 4u);
        if (frame.flags.logic(occupied & g[mask], 4u))
            return true;
        g[eax] = frame.flags.increment(g[eax], 4u, false);
        frame.flags.minus(g[eax], g[horizon], 4u);
    } while (signed_word(g[eax]) < signed_word(g[horizon]));
    return false;
}

bool select_next_effect(Frame &frame) {
    auto &g = frame.gp;
    g[eax] = frame.read(0x17a82bu, g[esp] + 0x14u);
    g[esi] = frame.flags.logic(none, 4u);
    frame.flags.minus(g[eax], g[esi], 4u);
    if (g[eax] == none) {
        g[eax] = frame.flags.logic(0, 4u);
    } else {
        g[eax] = frame.read(0x17aa1fu, g[esp] + 0x1cu);
        g[eax] = frame.flags.increment(g[eax], 4u, false);
    }
    frame.flags.logic(g[eax], 4u);
    g[ebp] = frame.read(0x17aa26u, effects);
    if (signed_word(g[eax]) >= 0 && scan_occupied(frame, g[ebp], edi, ebx, 0x17aa2eu, 0x17aa35u, 0x17aa51u))
        g[esi] = g[eax];
    g[eax] = frame.flags.logic(none, 4u);
    frame.flags.minus(g[esi], none, 4u);
    if (g[esi] != none) {
        g[edx] = frame.read(0x17aa67u, g[ebp] + 0x24u);
        g[eax] = frame.read(0x17aa6au, g[ebp] + 0x44u);
        g[edx] = frame.flags.product(g[edx], g[esi]);
        g[eax] = signed_half(frame.read(0x17aa70u, g[edx] + g[eax], 2u));
        g[eax] = frame.flags.shift(g[eax], 16u, 4u);
        g[eax] = frame.flags.logic(g[eax] | g[esi], 4u);
    }
    frame.flags.minus(g[eax], none, 4u);
    frame.store(0x17aa7cu, g[esp] + 0x14u, g[eax]);
    return g[eax] != none;
}

// 17DD50's admitted WORLD-matrix branch. Its actual object, signed node
// offset, copied words and saved-register stack remain the original owners.
void copy_world_matrix(Frame &frame) {
    auto &g = frame.gp;
    const auto node = frame.reg(eax, 2u);
    frame.push_word(0x17dd54u, g[esi]);
    frame.push_word(0x17dd55u, g[edi]);
    g[edi] = g[ecx];
    g[esi] = g[edx];
    g[edx] = g[eax] = frame.flags.logic(node & 0x7fffu, 4u);
    g[eax] = frame.read(0x17dd87u, g[esi] + 0x48u);
    g[eax] = frame.flags.logic(g[eax] & 0xffffu, 4u);
    g[ecx] = g[eax] * 3u;
    g[eax] = frame.read(0x17dd92u, object_pool);
    g[eax] = frame.read(0x17dd97u, g[eax] + 0x44u);
    g[ecx] = frame.read(0x17dd9au, g[eax] + g[ecx] * 4u + 8u);
    g[eax] = signed_half(frame.read(0x17dd9eu, g[ecx] + 0x116u, 2u));
    g[esi] = frame.flags.product(signed_half(g[edx]), 0x34u);
    g[eax] = frame.flags.plus(g[eax], g[ecx], 4u);
    g[esi] = frame.flags.plus(g[esi], g[eax], 4u);
    g[ecx] = 13u;
    const auto step = frame.other_flags & 0x400u ? Word(-4) : 4u;
    while (g[ecx]) {
        const auto value = frame.read(0x17ddb4u, g[esi]);
        frame.store(0x17ddb4u, g[edi], value);
        g[esi] += step;
        g[edi] += step;
        --g[ecx];
    }
    g[edi] = frame.pop_word(0x17ddb6u);
    g[esi] = frame.pop_word(0x17ddb7u);
    frame.finish(0x17ddb8u, 0x17a8e4u);
}

bool unordered_or_unequal(Frame &frame, __m128 first, __m128 second) {
    frame.flags.scalar_compare(first, second, true);
    frame.set(eax, (frame.flags.bits() & 0xd5u) | 2u, 1u, 8u);
    frame.flags.logic(frame.reg(eax, 1u, 8u) & 0x44u, 1u);
    return frame.flags.pf;
}

void transform_location(Frame &frame, Word stack) {
    auto &g = frame.gp;
    auto &x = frame.xmm;
    g[ecx] = stack + 0x2cu;
    g[edx] = g[edi];
    frame.push_word(0x17a8dfu, 0x17a8e4u);
    copy_world_matrix(frame);

    x[0] = frame.scalar(0x17a8e4u, stack + 0x2cu);
    const auto one = frame.scalar(0x17a8eau, 0x46a0d0u);
    frame.flags.scalar_compare(x[0], one, true);
    x[3] = frame.scalar(0x17a8f1u, g[esi] + 0x30u);
    x[4] = frame.scalar(0x17a8f6u, g[esi] + 0x34u);
    x[5] = frame.scalar(0x17a8fbu, g[esi] + 0x38u);
    frame.set(eax, (frame.flags.bits() & 0xd5u) | 2u, 1u, 8u);
    frame.flags.logic(frame.reg(eax, 1u, 8u) & 0x44u, 1u);
    if (frame.flags.pf) {
        x[3] = _mm_mul_ss(x[0], x[3]);
        x[4] = _mm_mul_ss(x[0], x[4]);
        x[5] = _mm_mul_ss(x[0], x[5]);
    }

    // Preserve the MOVSS upper-lane clearing and the original independent
    // X/Y and Z accumulation orders, including the remaining XMM5 product.
    x[2] = frame.scalar(0x17a921u, stack + 0x3cu);
    x[0] = frame.scalar(0x17a927u, stack + 0x30u);
    x[1] = frame.scalar(0x17a92du, stack + 0x40u);
    x[2] = _mm_add_ss(_mm_mul_ss(x[2], x[4]), _mm_mul_ss(x[0], x[3]));
    x[0] = frame.scalar(0x17a93fu, stack + 0x48u);
    x[2] = _mm_add_ss(x[2], _mm_mul_ss(x[0], x[5]));
    x[0] = frame.scalar(0x17a94du, stack + 0x34u);
    x[2] = _mm_add_ss(x[2], frame.scalar(0x17a953u, stack + 0x54u));
    x[1] = _mm_add_ss(_mm_mul_ss(x[1], x[4]), _mm_mul_ss(x[0], x[3]));
    x[0] = frame.scalar(0x17a965u, stack + 0x4cu);
    x[1] = _mm_add_ss(x[1], _mm_mul_ss(x[0], x[5]));
    x[0] = frame.scalar(0x17a973u, stack + 0x50u);
    x[1] = _mm_add_ss(x[1], frame.scalar(0x17a979u, stack + 0x58u));
    x[0] = _mm_mul_ss(x[0], x[5]);
    x[5] = _mm_mul_ss(frame.scalar(0x17a983u, stack + 0x44u), x[4]);
    x[4] = frame.scalar(0x17a98du, stack + 0x38u);
    x[0] = _mm_add_ss(_mm_add_ss(_mm_add_ss(x[0], x[5]), _mm_mul_ss(x[4], x[3])),
        frame.scalar(0x17a99fu, stack + 0x5cu));
}

bool touches_location(Frame &frame) {
    auto &g = frame.gp;
    auto &x = frame.xmm;
    const auto stack = g[esp];
    const auto node = frame.read(0x17a8cbu, g[esi] + 2u, 2u);
    g[eax] = node;
    frame.flags.minus(node, 0xffffu, 2u);
    if (node != 0xffffu) {
        transform_location(frame, stack);
    } else {
        g[esi] += 0x30u;
        g[edx] = frame.read(0x17a9aau, g[esi]);
        g[eax] = frame.read(0x17a9acu, g[esi] + 4u);
        g[ecx] = frame.read(0x17a9afu, g[esi] + 8u);
        frame.store(0x17a9b2u, stack + 0x20u, g[edx]);
        x[2] = frame.scalar(0x17a9b6u, stack + 0x20u);
        frame.store(0x17a9bcu, stack + 0x24u, g[eax]);
        x[1] = frame.scalar(0x17a9c0u, stack + 0x24u);
        frame.store(0x17a9c6u, stack + 0x28u, g[ecx]);
        x[0] = frame.scalar(0x17a9cau, stack + 0x28u);
    }
    x[0] = _mm_sub_ss(x[0], frame.scalar(0x17a9d0u, g[ebp] + 0x38u));
    x[1] = _mm_sub_ss(x[1], frame.scalar(0x17a9d5u, g[ebp] + 0x34u));
    x[2] = _mm_sub_ss(x[2], frame.scalar(0x17a9dau, g[ebp] + 0x30u));
    g[edx] = frame.read(0x17a9dfu, stack + 0x18u);
    x[3] = frame.scalar(0x17a9e3u, g[ebp] + 0x3cu);
    x[3] = _mm_add_ss(x[3], frame.scalar(0x17a9e8u, g[edx] + 8u));
    x[4] = _mm_add_ss(_mm_add_ss(_mm_mul_ss(x[0], x[0]), _mm_mul_ss(x[1], x[1])), _mm_mul_ss(x[2], x[2]));
    x[0] = _mm_mul_ss(x[3], x[3]);
    frame.at(0x17aa11u);
    frame.flags.scalar_compare(x[0], x[4], false);
    return !frame.flags.cf;
}

bool touches_current_player(Frame &frame) {
    auto &g = frame.gp;
    g[esi] = frame.read(0x17a85du, g[edi] + 0x7cu);
    g[eax] = frame.flags.logic(g[eax] & 0xffffu, 4u);
    g[edx] = g[eax] * 3u;
    g[eax] = frame.read(0x17a868u, object_pool);
    g[ecx] = frame.read(0x17a86du, g[eax] + 0x44u);
    g[ebp] = frame.read(0x17a870u, g[ecx] + g[edx] * 4u + 8u);
    frame.store(0x17a874u, g[esp] + 0x10u, g[esi]);
    while (true) {
        frame.flags.minus(g[esi], none, 4u);
        if (g[esi] == none)
            return false;
        g[edx] = frame.read(0x17a889u, locations);
        g[eax] = frame.read(0x17a88fu, g[edx] + 0x44u);
        g[esi] = frame.flags.logic(g[esi] & 0xffffu, 4u);
        g[esi] = frame.flags.product(g[esi], 60u);
        g[esi] = frame.flags.plus(g[esi], g[eax], 4u);
        g[eax] = frame.read(0x17a89du, g[esi] + 4u);
        frame.store(0x17a8a0u, g[esp] + 0x10u, g[eax]);
        const auto node = frame.read(0x17a8a4u, g[esi] + 2u, 2u);
        frame.set(eax, node, 2u);
        frame.flags.minus(node, 0xffffu, 2u);
        if (node != 0xffffu) {
            frame.flags.logic(node >> 8u, 1u);
            if (!source_effect_world_location_admitted_tu15(std::uint16_t(node))) {
                const auto cursor = g[esp] + 0x10u;
                frame.push_word(0x17a8b2u, 0);
                g[ecx] = cursor;
                frame.push_word(0x17a8b8u, cursor);
                frame.push_word(0x17a8b9u, g[edi]);
                frame.call(0x17a8bau, 0x17dce0u, 0x17a8bfu, 12u);
                g[esi] = g[eax];
            }
        }
        if (!frame.flags.logic(g[esi], 4u))
            return false;
        if (touches_location(frame))
            return true;
        g[esi] = frame.read(0x17aa16u, g[esp] + 0x10u);
    }
}

bool touches_players(Frame &frame) {
    auto &g = frame.gp;
    g[ebx] = frame.flags.logic(none, 4u);
    for (;;) {
        g[eax] = g[ebx] + 1u;
        frame.flags.logic(g[eax], 4u);
        if (signed_word(g[eax]) < 0)
            return false;
        g[ebx] = frame.read(0x17a7fau, players);
        if (!scan_occupied(frame, g[ebx], esi, ebp, 0x17a800u, 0x17a807u, 0x17a821u))
            return false;
        frame.flags.minus(g[eax], none, 4u);
        if (g[eax] == none)
            return false;
        g[ecx] = frame.read(0x17a846u, g[ebx] + 0x24u);
        g[edx] = frame.read(0x17a849u, g[ebx] + 0x44u);
        g[ecx] = frame.flags.product(g[ecx], g[eax]);
        g[ecx] = frame.flags.plus(g[ecx], g[edx], 4u);
        g[ebx] = g[eax];
        if (!g[ecx])
            return false;
        g[eax] = frame.read(0x17a855u, g[ecx] + 0x2cu);
        frame.flags.minus(g[eax], none, 4u);
        if (g[eax] != none && touches_current_player(frame))
            return true;
    }
}

bool scan_effects(Frame &frame) {
    auto &g = frame.gp;
    frame.push_word(0x17a79du, g[esi]);
    frame.push_word(0x17a79eu, g[edi]);
    bool veto = false;
    do {
        g[edi] = frame.read(0x17a7a0u, g[esp] + 0x14u);
        g[eax] = frame.read(0x17a7a4u, g[ebp] + 0x44u);
        g[ecx] = frame.read(0x17a7a7u, tags);
        g[edi] = frame.flags.logic(g[edi] & 0xffffu, 4u);
        frame.store(0x17a7b3u, g[esp] + 0x1cu, g[edi]);
        g[edi] = frame.flags.product(g[edi], 0x190u);
        frame.set(edx, frame.read(0x17a7bdu, g[edi] + g[eax] + 2u, 1u), 1u);
        g[edi] = frame.flags.plus(g[edi], g[eax], 4u);
        g[eax] = frame.read(0x17a7c3u, g[edi] + 4u);
        g[eax] = frame.flags.logic(g[eax] & 0xffffu, 4u);
        g[eax] = frame.flags.shift(g[eax], 4u, 4u);
        g[eax] = frame.read(0x17a7ceu, g[eax] + g[ecx] + 8u);
        frame.set(edx, frame.flags.right(frame.reg(edx, 1u), 2u, 1u, false), 1u);
        const auto masked = frame.flags.logic(frame.reg(edx, 1u) & 1u, 1u) != 0;
        frame.store(0x17a7d8u, g[esp] + 0x18u, g[eax]);
        if (masked)
            continue;
        frame.xmm[0] = frame.scalar(0x17a7deu, g[eax] + 8u);
        if (unordered_or_unequal(frame, frame.xmm[0], frame.scalar(0x17a7e3u, 0x46a0e8u)) && touches_players(frame)) {
            veto = true;
            break;
        }
    } while (select_next_effect(frame));
    g[edi] = frame.pop_word(veto ? 0x17aa90u : 0x17aa86u);
    g[esi] = frame.pop_word(veto ? 0x17aa91u : 0x17aa87u);
    g[ebp] = frame.pop_word(veto ? 0x17aa92u : 0x17aa88u);
    frame.set(eax, veto ? 1u : frame.flags.logic(0u, 1u), 1u);
    g[ebx] = frame.pop_word(veto ? 0x17aa95u : 0x17aa8bu);
    g[esp] = frame.flags.plus(g[esp], 0x50u, 4u);
    frame.finish(veto ? 0x17aa99u : 0x17aa8fu, effect_return);
    return veto;
}
} // namespace

NativeCampaignSaveEffectStageTu15 native_campaign_save_effect_stage_tu15(
    SourcePhysicsContactMemory &memory, SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
    using Stage = NativeCampaignSaveEffectStageTu15;
    if (native_campaign_save_effect_entry_tu15(memory, abi, fp, services, observe) ==
        NativeCampaignSaveEffectEntryTu15::next_safety_pending)
        return Stage::next_safety_pending;

    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    bool veto{};
    try {
        veto = scan_effects(frame);
        frame.at(effect_return);
        frame.flags.logic(frame.reg(eax, 1u), 1u);
        frame.at(0x22cbfcu);
        if (veto) {
            frame.at(0x22cc61u);
            frame.set(ebx, frame.flags.logic(0u, 1u), 1u);
            frame.at(0x22cc63u);
            frame.set(eax, frame.reg(ebx, 1u), 1u);
            frame.gp[ebx] = frame.pop_word(0x22cc65u);
            static_cast<void>(frame.pop_word(0x22cc66u));
        }
    } catch (...) {
        abi = frame.save();
        throw;
    }
    abi = frame.save();
    return veto ? Stage::effect_veto : Stage::next_safety_pending;
}
} // namespace halo2
