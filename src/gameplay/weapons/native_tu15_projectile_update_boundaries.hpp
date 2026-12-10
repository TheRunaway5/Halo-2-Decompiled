#pragma once

#include "halo2/source_physics_store_observers_tu15.hpp"

#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_projectile_update_boundaries {
using physics_world_runtime_detail::WorldState;
using physics_step_detail::f;
using physics_step_detail::r;
using physics_step_detail::u;
using physics_step_detail::w;
using native_two_bone_solve::push_word;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ebx;
using native_world_leaves_detail::ecx;
using native_world_leaves_detail::edx;
using native_world_leaves_detail::esi;
using native_world_leaves_detail::edi;
using native_world_leaves_detail::ebp;
using native_world_leaves_detail::esp;

inline constexpr std::uint32_t clear_initial_effects = 0xfdf22u;
inline constexpr std::uint32_t advance_timer = 0xfdf59u;
inline constexpr std::uint32_t check_tick_interval = 0xfe018u;
inline constexpr std::uint32_t check_timer_state = 0xfe024u;
inline constexpr std::uint32_t prepare_collision_path = 0xfe09au;
inline constexpr std::uint32_t skip_collision_path = 0xfefd2u;

struct Resume { std::uint32_t pc; };

class Frame {
    WorldState &state;
    decltype(WorldState::gp) &g = state.gp;
    decltype(WorldState::flags) &flags = state.flags;
    const WorldState::InstructionCursor *cursor;
    std::uint32_t *position = cursor ? cursor->position : nullptr;
    bool provider_returned = false;

    void at(std::uint32_t pc) {
        if (provider_returned && !quiet()) throw Resume{pc};
        provider_returned = false;
        if (position) *position = pc;
    }

    std::uint32_t read(std::uint32_t pc, std::uint32_t address, unsigned width = 4) {
        at(pc);
        const auto value = r(state.memory, address, width);
        provider_returned = true;
        return value;
    }

    __m128 scalar(std::uint32_t pc, std::uint32_t address) {
        return _mm_set_ss(f(read(pc, address)));
    }

    void save(std::uint32_t pc, unsigned displacement, std::uint32_t value, unsigned width = 4) {
        at(pc);
        w(state.memory, state.observe, pc, g[esp] + displacement, width, value);
        provider_returned = true;
    }

    void push(std::uint32_t pc, std::uint32_t value) {
        at(pc);
        push_word(state, pc, value);
        provider_returned = true;
    }

    template<class Invoke>
    void call(std::uint32_t pc, std::uint32_t next, std::uint32_t target, Invoke &invoke) {
        push(pc, next);
        invoke(target, pc);
        provider_returned = true;
    }

    void find_projectile_and_tag() {
        constexpr std::uint32_t object_datums = 0x4ecbd0u;
        constexpr std::uint32_t tag_datums = 0x4f0414u;
        constexpr std::uint32_t game_time = 0x51df54u;
        g[edi] = read(0xfdebau, g[esp] + 0x12cu);
        at(0xfdec1u);
        g[eax] = g[edi];
        at(0xfdec3u);
        g[eax] = flags.logic(g[eax] & 0xffffu, 4);
        at(0xfdec8u);
        g[esi] = g[eax] * 3u;
        g[eax] = read(0xfdecbu, object_datums);
        g[ecx] = read(0xfded0u, g[eax] + 0x44u);
        g[eax] = read(0xfded3u, tag_datums);
        at(0xfded8u);
        g[esi] = flags.shift(g[esi], 2u, 4);
        g[ebp] = read(0xfdedbu, g[ecx] + g[esi] + 8u);
        g[edx] = read(0xfdedfu, g[ebp]);
        g[ecx] = read(0xfdee2u, game_time);
        state.xmm[1] = scalar(0xfdee8u, g[ecx] + 4u);
        at(0xfdeedu);
        g[edx] = flags.logic(g[edx] & 0xffffu, 4);
        at(0xfdef3u);
        g[edx] = flags.shift(g[edx], 4u, 4);
        g[ebx] = read(0xfdef6u, g[eax] + g[edx] + 8u);
    }

    bool allows_timer_state() {
        const auto phase = read(0xfe024u, g[ebp] + 0x130u, 2);
        state.set(eax, phase, 2);
        at(0xfe02bu);
        flags.logic(phase, 2);
        at(0xfe02eu);
        if (flags.zf) return true;
        at(0xfe030u);
        flags.minus(phase, 1u, 2);
        at(0xfe034u);
        if (!flags.zf) return false;

        state.xmm[0] = scalar(0xfe03au, g[ebp] + 0x164u);
        at(0xfe042u);
        flags.scalar_compare(state.xmm[0], state.xmm[3], true);
        at(0xfe045u);
        state.set(eax, flags.bits() | 2u, 1, 8);
        at(0xfe046u);
        flags.logic(state.reg(eax, 1, 8) & 0x44u, 1);
        at(0xfe049u);
        if (!flags.pf) return false;
        state.xmm[0] = scalar(0xfe04fu, 0x46a0d0u);
        const auto arming = scalar(0xfe057u, g[ebp] + 0x160u);
        flags.scalar_compare(state.xmm[0], arming, false);
        at(0xfe05eu);
        return !flags.cf && !flags.zf;
    }

    bool allows_collision_path() {
        g[eax] = read(0xfe064u, g[ebp] + 0x12cu);
        at(0xfe06au);
        g[edx] = g[eax];
        at(0xfe06cu);
        g[edx] = flags.right(g[edx], 3u, 4, false);
        at(0xfe06fu);
        flags.logic(g[edx] & 1u, 1);
        at(0xfe072u);
        if (!flags.zf) return false;
        const auto body_flags = read(0xfe078u, g[ebp] + 0xc1u, 1);
        flags.logic(body_flags & 1u, 1);
        at(0xfe07fu);
        if (!flags.zf) return false;
        at(0xfe085u);
        g[eax] = flags.right(g[eax], 14u, 4, false);
        at(0xfe088u);
        flags.logic(g[eax] & 1u, 1);
        at(0xfe08au);
        if (!flags.zf) return false;
        const auto attachment = read(0xfe090u, g[ebp] + 0x14u);
        flags.minus(attachment, 0xffffffffu, 4);
        at(0xfe094u);
        return flags.zf;
    }

public:
    explicit Frame(WorldState &initial) : state(initial), cursor(initial.live_instruction_cursor()) {}

    bool quiet() const {
        if ((_mm_getcsr() & 0x1f80u) != 0x1f80u) return false;
        if (!state.services.instruction) return !cursor && !state.observe;
        return cursor && state.live_instruction_cursor() == cursor && position == cursor->position &&
            WorldState::has_literal_service_sites(*cursor) &&
            (cursor->observation_only_stores || source_physics_store_observer_is_read_only_tu15(state.observe)) &&
            !(cursor->first_trace && *cursor->first_trace) && !(cursor->second_trace && *cursor->second_trace);
    }

    std::uint32_t open() {
        at(0xfdeb0u);
        g[esp] = flags.minus(g[esp], 0x118u, 4);
        push(0xfdeb6u, g[ebx]);
        push(0xfdeb7u, g[ebp]);
        push(0xfdeb8u, g[esi]);
        push(0xfdeb9u, g[edi]);
        find_projectile_and_tag();
        g[edx] = read(0xfdefau, g[ebp] + 0x12cu);
        at(0xfdf00u);
        g[edx] = flags.right(g[edx], 1u, 4, false);
        at(0xfdf02u);
        flags.logic(g[edx] & 1u, 1);
        save(0xfdf05u, 0x7cu, g[esi]);
        save(0xfdf09u, 0x3cu, g[ebx]);
        save(0xfdf0du, 0x20u, u(_mm_cvtss_f32(state.xmm[1])));
        save(0xfdf13u, 0x1fu, 0u, 1);
        save(0xfdf18u, 0x44u, 0u);
        at(0xfdf20u);
        return flags.zf ? clear_initial_effects : advance_timer;
    }

    template<class Invoke>
    std::uint32_t initial_effects(Invoke &invoke) {
        constexpr std::uint32_t absent = 0xffffffffu;
        constexpr std::uint32_t effect_datums = 0x4f7214u;
        at(0xfdf22u);
        g[eax] = g[edi];
        call(0xfdf24u, 0xfdf29u, 0x102410u, invoke);
        at(0xfdf29u);
        flags.minus(g[eax], absent, 4);
        save(0xfdf2cu, 0x40u, g[eax]);
        at(0xfdf30u);
        if (!flags.zf) {
            call(0xfdf32u, 0xfdf37u, 0x17f710u, invoke);
            g[eax] = read(0xfdf37u, g[esp] + 0x40u);
            g[edx] = read(0xfdf3bu, effect_datums);
            call(0xfdf41u, 0xfdf46u, 0x16e8a0u, invoke);
        }
        push(0xfdf46u, absent);
        at(0xfdf48u);
        g[eax] = g[edi];
        call(0xfdf4au, 0xfdf4fu, 0x102460u, invoke);
        at(0xfdf4fu);
        w(state.memory, state.observe, 0xfdf4fu, g[ebp] + 0x14cu, 4, absent);
        return advance_timer;
    }

    std::uint32_t collision_admission(std::uint32_t entry) {
        if (entry == check_tick_interval) {
            at(0xfe018u);
            state.xmm[3] = _mm_setzero_ps();
            at(0xfe01bu);
            flags.scalar_compare(state.xmm[1], state.xmm[3], false);
            at(0xfe01eu);
            if (flags.cf || flags.zf) return skip_collision_path;
        }
        return allows_timer_state() && allows_collision_path() ? prepare_collision_path : skip_collision_path;
    }
};

template<class Phase>
std::uint32_t run(WorldState &state, Phase phase) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_PROJECTILE_UPDATE_BOUNDARIES");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15 || state.active_mmx) return 0;
    Frame frame{state};
    if (!frame.quiet()) return 0;
    try { return phase(frame); }
    catch (const Resume &resume) { return resume.pc; }
}

inline std::uint32_t open(WorldState &state) {
    return run(state, [](Frame &frame) { return frame.open(); });
}

template<class State, class Invoke>
std::uint32_t initial_effects(State &state, Invoke invoke) {
    auto child = [&](std::uint32_t target, std::uint32_t site) { invoke(state, target, site); };
    return run(state, [&child](Frame &frame) { return frame.initial_effects(child); });
}

inline std::uint32_t collision_admission(WorldState &state, std::uint32_t entry) {
    return run(state, [entry](Frame &frame) { return frame.collision_admission(entry); });
}
} // namespace halo2::native_projectile_update_boundaries
