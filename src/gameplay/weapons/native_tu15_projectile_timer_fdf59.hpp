#pragma once

#include "halo2/source_physics_store_observers_tu15.hpp"

#include "physics/runtime/native_tu15_world_leaves.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_projectile_timer_fdf59 {
using physics_world_runtime_detail::WorldState;
using physics_contact_runtime_detail::Flags;
using physics_step_detail::f;
using physics_step_detail::r;
using physics_step_detail::u;
using physics_step_detail::w;
using native_world_leaves_detail::ordered_add_ss;

enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };
inline constexpr std::uint32_t done = 0xfe018u;

struct Resume { std::uint32_t pc; };

template<class Update>
void update_timer_field(WorldState &state, std::uint32_t pc, std::uint32_t address, unsigned width, Update update) {
    const auto value = r(state.memory, address, width);
    auto next_flags = state.flags;
    const auto next_value = update(value, next_flags);
    if (state.observe) {
        const SourcePhysicsContactRecordObserver after_write = [&](const auto &event) {
            state.flags = next_flags;
            state.observe(event);
        };
        w(state.memory, after_write, pc, address, width, next_value);
    } else {
        w(state.memory, {}, pc, address, width, next_value);
        state.flags = next_flags;
    }
}

inline void advance_age(WorldState &state) {
    update_timer_field(state, 0xfdf69u, state.gp[ebp] + 0x1aau, 2,
        [](auto old, auto &next) { return next.increment(old, 2, false); });
}

inline void mark_timer_running(WorldState &state) {
    update_timer_field(state, 0xfdfcfu, state.gp[ebp] + 0x12cu, 4,
        [](auto old, auto &next) { return next.logic(old | 0x20u, 4); });
}

class Timer {
    WorldState &state;
    std::array<std::uint32_t, 8> &g = state.gp;
    Flags &flags = state.flags;
    const WorldState::InstructionCursor *cursor;
    std::uint32_t *position = cursor ? cursor->position : nullptr;
    bool after_provider = false;

    void at(std::uint32_t pc) {
        if (after_provider && !quiet()) throw Resume{pc};
        after_provider = false;
        if (position) *position = pc;
    }

    std::uint32_t read(std::uint32_t pc, std::uint32_t address, unsigned width = 4) {
        at(pc);
        const auto value = r(state.memory, address, width);
        after_provider = true;
        return value;
    }

    void store(std::uint32_t pc, std::uint32_t address, unsigned width, std::uint32_t value) {
        at(pc);
        w(state.memory, state.observe, pc, address, width, value);
        after_provider = true;
    }

    std::uint32_t projectile(unsigned offset) const { return g[ebp] + offset; }
    __m128 scalar(std::uint32_t pc, std::uint32_t address) { return _mm_set_ss(f(read(pc, address))); }
    std::uint32_t timer_bits() const { return u(_mm_cvtss_f32(state.xmm[0])); }
    void low(unsigned reg, std::uint32_t value) { g[reg] = (g[reg] & 0xffffff00u) | (value & 0xffu); }

    void advance_age_and_arming() {
        state.xmm[0] = scalar(0xfdf59u, projectile(0x160u));
        state.xmm[0] = ordered_add_ss(state.xmm[0], scalar(0xfdf61u, projectile(0x164u)));
        at(0xfdf69u);
        advance_age(state);
        after_provider = true;
        store(0xfdf70u, projectile(0x160u), 4, timer_bits());
    }

    void decide_timer_start() {
        const auto mode = std::uint16_t(read(0xfdf78u, g[ebx] + 0xc0u, 2));
        g[eax] = std::uint32_t(std::bit_cast<std::int16_t>(mode));
        at(0xfdf7fu);
        g[eax] = flags.increment(g[eax], 4, true);
        at(0xfdf80u);
        if (flags.zf) {
            g[eax] = read(0xfdfa2u, projectile(0x12cu));
            at(0xfdfa8u);
            g[eax] = flags.right(g[eax], 2u, 4, false);
        } else {
            at(0xfdf82u);
            g[eax] = flags.increment(g[eax], 4, true);
            at(0xfdf83u);
            if (flags.zf) {
                g[eax] = read(0xfdf97u, projectile(0x12cu));
                at(0xfdf9du);
                g[eax] = flags.right(g[eax], 4u, 4, false);
                at(0xfdfa0u);
            } else {
                at(0xfdf85u);
                g[eax] = flags.increment(g[eax], 4, true);
                at(0xfdf86u);
                if (!flags.zf) {
                    at(0xfdf88u);
                    low(eax, 1u);
                    at(0xfdf8au);
                    return;
                }
                g[eax] = read(0xfdf8cu, projectile(0x12cu));
                at(0xfdf92u);
                g[eax] = flags.right(g[eax], 11u, 4, false);
                at(0xfdf95u);
            }
        }
        at(0xfdfabu);
        low(eax, flags.logic(g[eax] & 1u, 1));
    }

    bool timer_active() {
        g[edi] = read(0xfdfadu, projectile(0x12cu));
        at(0xfdfb3u);
        g[ecx] = g[edi];
        at(0xfdfb5u);
        g[ecx] = flags.right(g[ecx], 5u, 4, false);
        at(0xfdfb8u);
        low(ecx, flags.logic(g[ecx] & 1u, 1));
        at(0xfdfbbu);
        if (!flags.zf) return true;

        at(0xfdfbdu);
        g[edx] = g[edi];
        at(0xfdfbfu);
        g[edx] = flags.right(g[edx], 3u, 4, false);
        at(0xfdfc2u);
        flags.logic(g[edx] & 1u, 1);
        at(0xfdfc5u);
        if (!flags.zf) return true;
        at(0xfdfc7u);
        flags.logic(g[eax] & 0xffu, 1);
        at(0xfdfc9u);
        return !flags.zf;
    }

    void start_or_advance_timer() {
        at(0xfdfcbu);
        flags.logic(g[ecx] & 0xffu, 1);
        at(0xfdfcdu);
        if (flags.zf) {
            at(0xfdfcfu);
            mark_timer_running(state);
            after_provider = true;
        }
        state.xmm[0] = scalar(0xfdfd6u, projectile(0x15cu));
        state.xmm[0] = ordered_add_ss(state.xmm[0], scalar(0xfdfdeu, projectile(0x158u)));
        const auto threshold = scalar(0xfdfe6u, 0x46a0d0u);
        flags.scalar_compare(state.xmm[0], threshold, false);
        store(0xfdfedu, projectile(0x158u), 4, timer_bits());
        at(0xfdff5u);
        if (flags.cf) return;

        g[eax] = read(0xfdff7u, 0x4ecbd0u);
        g[ecx] = read(0xfdffcu, g[eax] + 0x44u);
        g[esi] = read(0xfdfffu, g[esi] + g[ecx] + 8u);
        at(0xfe003u);
        g[eax] = 1u;
        const auto phase = read(0xfe008u, g[esi] + 0x130u, 2);
        flags.minus(phase, 1u, 2);
        at(0xfe00fu);
        if (flags.sf != flags.of) store(0xfe011u, g[esi] + 0x130u, 2, g[eax]);
    }

public:
    explicit Timer(WorldState &initial) : state(initial), cursor(initial.live_instruction_cursor()) {}

    bool quiet() const {
        if ((_mm_getcsr() & 0x1f80u) != 0x1f80u) return false;
        if (!state.services.instruction) return !cursor && !state.observe;
        return cursor && state.live_instruction_cursor() == cursor && position == cursor->position &&
            WorldState::has_literal_service_sites(*cursor) &&
            (cursor->observation_only_stores || source_physics_store_observer_is_read_only_tu15(state.observe)) &&
            !(cursor->first_trace && *cursor->first_trace) && !(cursor->second_trace && *cursor->second_trace);
    }

    std::uint32_t execute() {
        advance_age_and_arming();
        decide_timer_start();
        if (timer_active()) start_or_advance_timer();
        return done;
    }
};

inline std::uint32_t run(WorldState &state) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_PROJECTILE_TIMER_FDF59");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15 || state.active_mmx) return 0;
    Timer timer{state};
    if (!timer.quiet()) return 0;
    try { return timer.execute(); }
    catch (const Resume &resume) { return resume.pc; }
}
} // namespace halo2::native_projectile_timer_fdf59
