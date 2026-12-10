#pragma once

#include "campaign/native_campaign_bsp_pre_switch_objects_tu15.hpp"
#include "gameplay/objects/native_tu15_object_body_raw_frame.hpp"

namespace halo2::native_campaign_bsp_pre_switch_object_queries_tu15 {
using namespace native_campaign_ai_behavior_score_detail;
namespace outer = native_campaign_bsp_pre_switch_objects_tu15;

inline constexpr Word kind_descriptors = 0x474b90u;
inline constexpr Word scenario = 0x4ecc20u;

inline void resolve_scenario_placement(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    ecx = s.read(0xd77a0u, kind_descriptors + edx * 4u);
    s.push_word(0xd77a7u, edi);
    edi = flags.logic(outer::none, 4u);
    eax = flags.logic(0u, 4u);
    flags.minus(s.read(0xd77adu, ecx + 0xau, 2u), edi, 2u);
    if (!flags.zf) {
        flags.minus(s.read(0xd77b3u, ecx + 0xcu, 2u), edi, 2u);
        if (!flags.zf) {
            edx = outer::signed_word(s.read(0xd77b9u, ecx + 0xeu, 2u));
            ecx = outer::signed_word(s.read(0xd77bdu, ecx + 0xau, 2u));
            ecx = flags.plus(ecx, s.read(0xd77c1u, scenario), 4u);
            flags.logic(esi, 4u);
            bool in_bounds = false;
            if (flags.sf) {
                edi = flags.logic(0u, 4u);
            } else {
                edi = s.read(0xd77cfu, ecx);
                edi = flags.increment(edi, 4u, true);
                flags.minus(esi, edi, 4u);
                in_bounds = flags.zf || flags.sf != flags.of;
            }
            if (!in_bounds) {
                flags.minus(edi, esi, 4u);
                in_bounds = flags.zf;
            }
            if (in_bounds) {
                eax = s.read(0xd77dau, ecx + 4u);
                edx = flags.product(edx, esi);
                edx = flags.plus(edx, eax, 4u);
                eax = edx;
            }
        }
    }
    edi = s.pop_word(0xd77e4u);
    s.finish(0xd77e5u, 0xd7429u);
}

inline void test_structure_membership(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    s.push_word(0xd7a20u, ebx);
    ebx = s.read(0xd7a21u, outer::object_pool);
    ebx = s.read(0xd7a27u, ebx + 0x44u);
    edx = flags.logic(esi & 0xffffu, 4u) * 3u;
    edx = s.read(0xd7a35u, ebx + edx * 4u + 8u);
    edx = outer::signed_byte(s.read(0xd7a39u, edx + 0xb0u, 1u));
    s.push_word(0xd7a40u, edi);
    edi = eax;
    s.set(0, flags.logic(0u, 1u), 1u);
    edx = flags.increment(edx, 4u, false);
    flags.minus(edx, 3u, 4u);
    switch (edx) {
    case 0u:
        s.at(0xd7a84u);
        s.set(0, flags.logic(0u, 1u), 1u);
        break;
    case 1u:
        edi = ecx;
        ecx = s.read(0xd7a54u, esp + 0xcu);
        s.push_word(0xd7a58u, esi);
        s.call(0xd7a59u, 0xd79a0u, 0xd7a5eu, 4u);
        edi = s.pop_word(0xd7a5eu);
        ebx = s.pop_word(0xd7a5fu);
        s.finish(0xd7a60u, 0xd7450u, 4u);
        return;
    case 2u:
        flags.minus(ecx, s.read(0xd7a63u, edi + 0x2cu, 2u), 2u);
        edi = s.pop_word(0xd7a67u);
        s.set(0, flags.zf, 1u);
        ebx = s.pop_word(0xd7a6bu);
        s.finish(0xd7a6cu, 0xd7450u, 4u);
        return;
    case 3u:
        eax = s.read(0xd7a6fu, edi + 0x26u, 2u);
        edx = flags.shift(1u, ecx & 31u, 4u);
        edi = s.pop_word(0xd7a7au);
        ebx = s.pop_word(0xd7a7bu);
        flags.logic(edx & eax, 4u);
        s.set(0, !flags.zf, 1u);
        s.finish(0xd7a81u, 0xd7450u, 4u);
        return;
    default:
        break;
    }
    edi = s.pop_word(0xd7a86u);
    ebx = s.pop_word(0xd7a87u);
    s.finish(0xd7a88u, 0xd7450u, 4u);
}

inline Word live_control_row(const Frame &s, Word rows, Word limit, Word datum) {
    const auto index = datum & 0xffffu;
    if (index >= limit || datum == outer::none)
        return 0u;
    const auto row = rows + 12u * index;
    return r(s.memory, row, 2u) == (datum >> 16u) && (datum >> 16u) ? row : 0u;
}

inline bool can_query_object_control(const Frame &s, Word rows, Word limit, Word datum, Word &remaining) {
    const auto row = live_control_row(s, rows, limit, datum);
    if (!row || !remaining)
        return false;
    --remaining;
    const auto body = r(s.memory, row + 8u, 4u);
    if (!body)
        return false;
    const auto kind = r(s.memory, row + 3u, 1u);
    if ((kind & 31u) < 2u && r(s.memory, body + 0x13cu, 4u) != outer::none)
        return true;
    for (auto child = r(s.memory, body + 0x10u, 4u); child != outer::none;) {
        if (!can_query_object_control(s, rows, limit, child, remaining))
            return false;
        const auto child_row = live_control_row(s, rows, limit, child);
        child = r(s.memory, r(s.memory, child_row + 8u, 4u) + 0xcu, 4u);
    }
    auto ancestors = limit;
    for (auto parent = r(s.memory, body + 0x14u, 4u); parent != outer::none;) {
        const auto parent_row = live_control_row(s, rows, limit, parent);
        if (!parent_row || !ancestors)
            return false;
        --ancestors;
        const auto parent_body = r(s.memory, parent_row + 8u, 4u);
        if (!parent_body)
            return false;
        if ((r(s.memory, parent_row + 3u, 1u) & 31u) < 2u &&
            r(s.memory, parent_body + 0x13cu, 4u) != outer::none)
            return true;
        parent = r(s.memory, parent_body + 0x14u, 4u);
    }
    return true;
}

inline void query_object_control(Frame &s, Word continuation);

inline bool query_child_control(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    do {
        edx = s.read(0xc0bb3u, ebp + 0x44u);
        s.at(0xc0bb6u);
        eax = ecx;
        s.at(0xc0bb8u);
        eax = flags.logic(eax & 0xffffu, 4u);
        s.at(0xc0bbdu);
        eax *= 3u;
        esi = s.read(0xc0bc0u, edx + eax * 4u + 8u);
        s.push_word(0xc0bc4u, ecx);
        s.push_word(0xc0bc5u, 0xc0bcau);
        query_object_control(s, 0xc0bcau);
        s.at(0xc0bcau);
        flags.logic(eax & 0xffu, 1u);
        s.at(0xc0bccu);
        if (!flags.zf)
            return true;
        ecx = s.read(0xc0bd2u, esi + 0xcu);
        s.at(0xc0bd5u);
        flags.minus(ecx, outer::none, 4u);
        ebp = s.read(0xc0bd8u, outer::object_pool);
        s.at(0xc0bdeu);
    } while (!flags.zf);
    return false;
}

inline void resolve_control_ancestor(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    s.at(0xc0bf0u);
    eax = edx;
    s.at(0xc0bf2u);
    eax = flags.logic(eax & 0xffffu, 4u);
    s.at(0xc0bf7u);
    ecx = eax * 3u;
    ebx = s.read(0xc0bfau, edi + ecx * 4u + 8u);
    s.at(0xc0bfeu);
    esi = flags.logic(0u, 4u);
    s.at(0xc0c00u);
    flags.minus(edx, outer::none, 4u);
    s.at(0xc0c03u);
    if (flags.zf)
        return;
    flags.minus(eax, s.read(0xc0c05u, ebp + 0x38u), 4u);
    s.at(0xc0c08u);
    if (flags.sf == flags.of)
        return;
    ecx = s.read(0xc0c0au, ebp + 0x24u);
    s.at(0xc0c0du);
    ecx = flags.product(ecx, eax);
    s.set(0, s.read(0xc0c10u, ecx + edi, 2u), 2u);
    s.at(0xc0c14u);
    ecx = flags.plus(ecx, edi, 4u);
    s.at(0xc0c16u);
    flags.logic(eax & 0xffffu, 2u);
    s.at(0xc0c19u);
    if (flags.zf)
        return;
    s.at(0xc0c1bu);
    eax = Word(std::bit_cast<std::int16_t>(std::uint16_t(eax)));
    s.at(0xc0c1eu);
    edx = flags.right(edx, 16u, 4u, true);
    s.at(0xc0c21u);
    flags.minus(eax, edx, 4u);
    s.at(0xc0c23u);
    if (flags.zf) {
        s.at(0xc0c25u);
        esi = ecx;
    }
}

inline bool query_parent_control(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    edi = s.read(0xc0be8u, ebp + 0x44u);
    s.at(0xc0bebu);
    do {
        resolve_control_ancestor(s);
        s.at(0xc0c27u);
        flags.logic(esi, 4u);
        s.at(0xc0c29u);
        if (!flags.zf) {
            s.set(1, s.read(0xc0c2bu, esi + 3u, 1u), 1u);
            s.at(0xc0c2eu);
            edx = 1u;
            s.at(0xc0c33u);
            edx = flags.shift(edx, ecx & 31u, 4u);
            s.at(0xc0c35u);
            flags.logic(edx & 3u, 1u);
            s.at(0xc0c38u);
            if (!flags.zf) {
                esi = s.read(0xc0c3au, esi + 8u);
                s.at(0xc0c3du);
                flags.logic(esi, 4u);
                s.at(0xc0c3fu);
                if (!flags.zf) {
                    flags.minus(s.read(0xc0c41u, esi + 0x13cu), outer::none, 4u);
                    s.at(0xc0c48u);
                    if (!flags.zf)
                        return true;
                }
            }
        }
        edx = s.read(0xc0c4au, ebx + 0x14u);
        s.at(0xc0c4du);
        flags.minus(edx, outer::none, 4u);
        s.at(0xc0c50u);
    } while (!flags.zf);
    edi = s.read(0xc0c52u, esp + 0x10u);
    s.set(3, s.read(0xc0c56u, esp + 0x18u, 1u), 1u);
    return false;
}

inline void query_object_control(Frame &s, Word continuation) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    s.push_word(0xc0b60u, ecx);
    eax = s.read(0xc0b61u, esp + 8u);
    s.push_word(0xc0b65u, ebx);
    s.push_word(0xc0b66u, ebp);
    ebp = s.read(0xc0b67u, outer::object_pool);
    edx = s.read(0xc0b6du, ebp + 0x44u);
    ecx = flags.logic(eax & 0xffffu, 4u);
    s.push_word(0xc0b78u, edi);
    ecx *= 3u;
    edi = s.read(0xc0b7cu, edx + ecx * 4u + 8u);
    s.push_word(0xc0b80u, 3u);
    outer::store(s, 0xc0b82u, esp + 0x10u, edi, 4u);
    s.push_word(0xc0b86u, 0xc0b8bu);
    native_object_body_detail::run_raw_frame(s);
    ecx = flags.logic(outer::none, 4u);
    flags.logic(eax, 4u);
    if (!flags.zf)
        ecx = s.read(0xc0b92u, eax + 0x13cu);
    flags.minus(ecx, outer::none, 4u);
    s.set(3, !flags.zf, 1u);
    flags.logic(ebx & 0xffu, 1u);
    outer::store(s, 0xc0ba0u, esp + 0x14u, ebx, 1u);
    if (!flags.zf) {
        edi = s.pop_word(0xc0c8du);
        ebp = s.pop_word(0xc0c8eu);
        s.set(0, ebx, 1u);
        ebx = s.pop_word(0xc0c91u);
        ecx = s.pop_word(0xc0c92u);
        s.finish(0xc0c93u, continuation, 4u);
        return;
    }
    ecx = s.read(0xc0baau, edi + 0x10u);
    flags.minus(ecx, outer::none, 4u);
    s.push_word(0xc0bb0u, esi);
    s.at(0xc0bb1u);
    bool controlled = !flags.zf && query_child_control(s);
    if (!controlled) {
        edx = s.read(0xc0be0u, edi + 0x14u);
        flags.minus(edx, outer::none, 4u);
        s.at(0xc0be6u);
        controlled = !flags.zf && query_parent_control(s);
    }
    if (!controlled) {
        s.set(1, s.read(0xc0c5au, edi + 0xaau, 1u), 1u);
        eax = flags.shift(1u, ecx & 31u, 4u);
        flags.logic(eax & 0x1cu, 1u);
        if (!flags.zf) {
            s.set(1, s.read(0xc0c6bu, edi + 0x12cu, 1u), 1u);
            s.set(1, flags.right(ecx & 0xffu, 3u, 1u, false), 1u);
            flags.logic(ecx & 1u, 1u);
            controlled = !flags.zf;
        }
    }
    if (controlled) {
        esi = s.pop_word(0xc0c83u);
        edi = s.pop_word(0xc0c84u);
        ebp = s.pop_word(0xc0c85u);
        s.set(0, 1u, 1u);
        ebx = s.pop_word(0xc0c88u);
        ecx = s.pop_word(0xc0c89u);
        s.finish(0xc0c8au, continuation, 4u);
    } else {
        esi = s.pop_word(0xc0c79u);
        edi = s.pop_word(0xc0c7au);
        ebp = s.pop_word(0xc0c7bu);
        s.set(0, ebx, 1u);
        ebx = s.pop_word(0xc0c7eu);
        ecx = s.pop_word(0xc0c7fu);
        s.finish(0xc0c80u, continuation, 4u);
    }
}

inline bool try_run(SourcePhysicsContactMemory &memory, const SourcePhysicsContactRuntimeCall &call,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp, const SourcePhysicsWorldRuntimeServices &services,
    const SourcePhysicsContactRecordObserver &observe = {}) {
    if (call.tail)
        return false;
    struct Owner {
        Word continuation{};
        void (*body)(Frame &){};
    } owner;
    if (call.instruction == 0xd7424u && call.target == 0xd77a0u)
        owner = {0xd7429u, resolve_scenario_placement};
    else if (call.instruction == 0xd744bu && call.target == 0xd7a20u)
        owner = {0xd7450u, test_structure_membership};
    else if (call.instruction == 0xd7455u && call.target == 0xc0b60u)
        owner = {0xd745au, [](Frame &s) { query_object_control(s, 0xd745au); }};
    if (!owner.body || r(memory, abi.gp[4], 4u) != owner.continuation)
        return false;
    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    if (call.target == 0xc0b60u) {
        const auto datum = r(memory, abi.gp[4] + 4u, 4u);
        const auto pool = r(memory, outer::object_pool, 4u);
        const auto limit = r(memory, pool + 0x38u, 4u);
        auto remaining = limit;
        if (r(memory, pool + 0x24u, 4u) != 12u ||
            !can_query_object_control(frame, r(memory, pool + 0x44u, 4u), limit, datum, remaining))
            return false;
    }
    try {
        owner.body(frame);
    } catch (...) {
        abi = frame.save();
        throw;
    }
    abi = frame.save();
    return true;
}
} // namespace halo2::native_campaign_bsp_pre_switch_object_queries_tu15
