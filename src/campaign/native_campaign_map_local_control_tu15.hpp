#pragma once

#include "campaign/native_campaign_map_local_control_profile_tu15.hpp"

namespace halo2::native_campaign_map_local_control_tu15 {
using namespace native_campaign_ai_behavior_score_detail;
namespace identity = native_campaign_map_participant_identities_tu15;
namespace profile = native_campaign_map_local_control_profile_tu15;

inline constexpr Word entry = 0x1ef660u;
inline constexpr Word call_site = 0x13a9a5u;
inline constexpr Word continuation = 0x191e15u;
inline constexpr unsigned local_slots = 4u;

inline void store_slot(Frame &s, Word pc, Word slot) {
    s.at(pc);
    w(s.memory, s.observe, pc, s.gp[4] + 0x14u, 4u, slot);
}

inline bool has_profile_storage(const SourcePhysicsContactMemory &memory, Word local, Word controller) {
    const auto views = r(memory, profile::view_settings, 4u);
    if (!views || views > UINT32_MAX - (local * profile::view_stride + 0x194u))
        return false;
    const auto view = views + local * profile::view_stride;
    std::array<std::byte, 0x80u> option_words{};
    std::array<std::byte, 0x24u> profile_data{};
    memory.read(view, option_words);
    memory.read(view + 0x170u, profile_data);
    const auto source = profile::controllers + controller * profile::controller_stride;
    if (r(memory, source, 1u) & 0x10u) {
        std::array<std::byte, 0x1e4u> controller_data{};
        memory.read(source + 0x18u, controller_data);
    }
    return true;
}

inline bool can_read_local_controllers(const SourcePhysicsContactMemory &memory, Word eflags) {
    const auto players = r(memory, identity::players, 4u);
    for (unsigned local = 0; local < local_slots; ++local) {
        const auto datum = r(memory, players + 0xcu + local * 4u, 4u);
        if (datum == identity::none)
            continue;
        const auto pool = r(memory, identity::player_pool, 4u);
        const auto index = datum & 0xffffu;
        if (index >= r(memory, pool + 0x20u, 4u))
            return false;
        const auto record = r(memory, pool + 0x44u, 4u) + index * 0x21cu;
        if (r(memory, record, 2u) != datum >> 16u)
            return false;
        const auto controller = r(memory, record + 0x24u, 4u);
        if (controller == identity::none)
            continue;
        if (controller >= profile::controller_count || (eflags & 0x400u))
            return false;
        // Assigned profiles require resident roster/controller state and the
        // real per-local-user view allocation before the source can publish.
        try {
            const auto bitmap = r(memory, pool + 0x48u, 4u);
            if (!bitmap || !(r(memory, bitmap + 4u * (index / 32u), 4u) & (1u << (index & 31u))) ||
                !has_profile_storage(memory, local, controller))
                return false;
        } catch (const std::runtime_error &) {
            return false;
        }
    }
    return true;
}

inline void find_first_slot(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    edx = flags.logic(identity::none, 4u);
    ebp = flags.logic(0u, 4u);
    eax = flags.logic(0u, 4u);
    ecx = edi + 0xcu;
    do {
        flags.minus(s.read(0x1ef680u, ecx), identity::none, 4u);
        if (!flags.zf) {
            edx = eax;
            break;
        }
        eax = flags.increment(eax, 4u, false);
        ecx = flags.plus(ecx, 4u, 4u);
        flags.minus(eax, local_slots, 4u);
    } while (identity::smaller(s));
    flags.minus(edx, identity::none, 4u);
    store_slot(s, 0x1ef695u, edx);
}

inline void find_next_slot(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    esi = flags.logic(identity::none, 4u);
    flags.minus(edx, identity::none, 4u);
    eax = flags.zf ? flags.logic(0u, 4u) : edx + 1u;
    flags.minus(eax, local_slots, 4u);
    if (identity::smaller(s)) {
        ecx = edi + eax * 4u + 0xcu;
        do {
            flags.minus(s.read(0x1ef855u, ecx), identity::none, 4u);
            if (!flags.zf) {
                esi = eax;
                break;
            }
            eax = flags.increment(eax, 4u, false);
            ecx = flags.plus(ecx, 4u, 4u);
            flags.minus(eax, local_slots, 4u);
        } while (identity::smaller(s));
    }
    flags.minus(esi, identity::none, 4u);
    store_slot(s, 0x1ef86au, esi);
}

inline void initialize_controls(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    s.push_word(entry, ebp);
    ebp = esp;
    esp = flags.logic(esp & ~7u, 4u);
    esp = flags.minus(esp, 0x1e8u, 4u);
    s.push_word(0x1ef66cu, ebx);
    s.push_word(0x1ef66du, ebp);
    s.push_word(0x1ef66eu, esi);
    s.push_word(0x1ef66fu, edi);
    edi = s.read(0x1ef670u, identity::players);
    find_first_slot(s);
    if (!flags.zf) {
        for (;;) {
            flags.minus(edx, identity::none, 4u);
            if (!flags.zf) {
                eax = s.read(0x1ef6aeu, edi + edx * 4u + 0xcu);
                flags.minus(eax, identity::none, 4u);
                if (!flags.zf) {
                    ecx = s.read(0x1ef6bbu, identity::player_pool);
                    esi = s.read(0x1ef6c1u, ecx + 0x44u);
                    eax = flags.logic(eax & 0xffffu, 4u);
                    eax = flags.product(eax, 0x21cu);
                    eax = flags.plus(eax, esi, 4u);
                    eax = s.read(0x1ef6d1u, eax + 0x24u);
                    flags.minus(eax, identity::none, 4u);
                    if (!flags.zf)
                        profile::publish_profile(s);
                }
            }
            find_next_slot(s);
            if (flags.zf)
                break;
            edx = s.read(0x1ef6a1u, esp + 0x14u);
        }
    }
    edi = s.pop_word(0x1ef874u);
    esi = s.pop_word(0x1ef875u);
    ebp = s.pop_word(0x1ef876u);
    ebx = s.pop_word(0x1ef877u);
    esp = ebp;
    ebp = s.pop_word(0x1ef87au);
    s.finish(0x1ef87bu, continuation);
}

inline bool try_run(SourcePhysicsContactMemory &memory, const SourcePhysicsContactRuntimeCall &call,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe = {}) {
    if (!call.tail || call.target != entry || call.instruction != call_site ||
        r(memory, abi.gp[4], 4u) != continuation || !can_read_local_controllers(memory, abi.eflags))
        return false;
    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    try {
        initialize_controls(frame);
    } catch (...) {
        abi = frame.save();
        throw;
    }
    abi = frame.save();
    return true;
}
} // namespace halo2::native_campaign_map_local_control_tu15
