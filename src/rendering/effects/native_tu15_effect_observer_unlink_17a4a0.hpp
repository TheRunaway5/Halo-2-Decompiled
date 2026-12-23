#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "rendering/effects/native_tu15_particle_birth_observer.hpp"
#include <cstdlib>

namespace halo2::native_effect_observer_unlink_detail {
using namespace native_object_tick_detail::boundary;
using Cursor = SourcePhysicsContactRuntimeServices::InstructionCursor;

constexpr std::uint32_t entry = 0x17a4a0u;
constexpr std::uint32_t last = 0x17a565u;
constexpr std::uint32_t done = 1u;
constexpr std::uint32_t none = 0xffffffffu;

struct Resume {
    std::uint32_t pc;
};

template<class State, class Update>
void update_bits(State &state, std::uint32_t pc, std::uint32_t address, unsigned width, Update update) {
    const auto prior = physics_step_detail::r(state.memory, address, width);
    auto flags = state.flags;
    const auto value = flags.logic(update(prior), width);
    if (state.observe) {
        const SourcePhysicsContactRecordObserver observed = [&](const SourcePhysicsContactRecordStore &event) {
            state.flags = flags;
            state.observe(event);
        };
        physics_step_detail::w(state.memory, observed, pc, address, width, value);
    } else {
        physics_step_detail::w(state.memory, {}, pc, address, width, value);
        state.flags = flags;
    }
}

template<class State>
class Unlink {
    State &state;
    const Cursor *cursor;
    const bool watched;
    decltype(State::gp) &gp = state.gp;
    decltype(State::flags) &flags = state.flags;

    void at(std::uint32_t pc) const {
        if (cursor)
            *cursor->position = pc;
    }

    void recheck(std::uint32_t next) const {
        if (watched && (!native_particle_birth_observer_detail::active(state) || !cursor->position))
            throw Resume{next};
        if (cursor ? (cursor->first_trace && *cursor->first_trace) ||
                         (cursor->second_trace && *cursor->second_trace)
                   : bool(state.services.instruction))
            throw Resume{next};
    }

    std::uint32_t read(std::uint32_t pc, std::uint32_t address, unsigned width = 4) {
        at(pc);
        return physics_step_detail::r(state.memory, address, width);
    }

    void load(std::uint32_t pc, std::uint32_t next, unsigned reg, std::uint32_t address,
              unsigned width = 4) {
        state.set(reg, read(pc, address, width), width);
        recheck(next);
    }

    void save(std::uint32_t pc, std::uint32_t next, unsigned reg) {
        at(pc);
        native_two_bone_solve::push_word(state, pc, gp[reg]);
        recheck(next);
    }

    void restore(std::uint32_t pc, std::uint32_t next, unsigned reg) {
        at(pc);
        gp[reg] = state.pop();
        recheck(next);
    }

    template<class Child>
    void call(std::uint32_t pc, std::uint32_t next, Child child) {
        at(pc);
        native_two_bone_solve::push_word(state, pc, next);
        child(state);
        recheck(next);
    }

    void find_live_effect() {
        flags.minus(gp[esi], none, 4);
        if (flags.zf)
            return;
        load(0x17a4acu, 0x17a4b2u, edx, 0x4f720cu);
        load(0x17a4b2u, 0x17a4b5u, eax, gp[edx] + 0x38u);
        gp[ecx] = flags.logic(gp[esi] & 0xffffu, 4);
        flags.minus(gp[ecx], gp[eax], 4);
        if (flags.sf == flags.of)
            return;
        load(0x17a4c1u, 0x17a4c4u, eax, gp[edx] + 0x24u);
        load(0x17a4c4u, 0x17a4c7u, ebx, gp[edx] + 0x44u);
        gp[eax] = flags.product(gp[eax], gp[ecx]);
        load(0x17a4cau, 0x17a4ceu, ecx, gp[eax] + gp[ebx], 2);
        gp[eax] = flags.plus(gp[eax], gp[ebx], 4);
        flags.logic(state.reg(ecx, 2), 2);
        if (flags.zf)
            return;
        gp[ecx] = std::uint32_t(std::bit_cast<std::int16_t>(std::uint16_t(gp[ecx])));
        gp[edx] = flags.right(gp[esi], 16, 4, true);
        flags.minus(gp[ecx], gp[edx], 4);
        if (flags.zf)
            gp[edi] = gp[eax];
    }

    void release_light() {
        load(0x17a4eeu, 0x17a4f1u, eax, gp[edi] + 8u);
        flags.minus(gp[eax], none, 4);
        if (flags.zf)
            return;
        gp[eax] = flags.logic(gp[eax] & 0xffffu, 4);
        gp[edx] = gp[eax] * 3u;
        load(0x17a4feu, 0x17a503u, eax, 0x4f9b5cu);
        load(0x17a503u, 0x17a506u, ecx, gp[eax] + 0x44u);
        at(0x17a506u);
        update_bits(state, 0x17a506u, gp[ecx] + gp[edx] * 8u + 4u, 1,
                    [](auto bits) { return bits | 2u; });
        recheck(0x17a50bu);
        gp[eax] = gp[ecx] + gp[edx] * 8u + 4u;
        at(0x17a50fu);
        physics_step_detail::w(state.memory, state.observe, 0x17a50fu, gp[edi] + 8u, 4, none);
        recheck(0x17a516u);
    }

    void clear_linked_flags() {
        load(0x17a52cu, 0x17a532u, eax, gp[edi] + 0x100u);
        flags.minus(gp[eax], none, 4);
        if (flags.zf)
            return;
        load(0x17a537u, 0x17a53du, ecx, 0x51df74u);
        gp[edx] = 0xfffeu;
        do {
            load(0x17a542u, 0x17a545u, esi, gp[ecx] + 0x44u);
            gp[eax] = flags.logic(gp[eax] & 0xffffu, 4);
            gp[eax] = flags.product(gp[eax], 0x54u);
            at(0x17a54du);
            update_bits(state, 0x17a54du, gp[eax] + gp[esi] + 0xcu, 2,
                        [&](auto bits) { return bits & state.reg(edx, 2); });
            recheck(0x17a552u);
            gp[eax] = flags.plus(gp[eax], gp[esi], 4);
            load(0x17a554u, 0x17a557u, eax, gp[eax] + 0x3cu);
            flags.minus(gp[eax], none, 4);
        } while (!flags.zf);
    }

    void end(bool active) {
        if (active) {
            restore(0x17a560u, 0x17a561u, edi);
            restore(0x17a561u, 0x17a562u, esi);
            state.set(eax, flags.logic(0, 1), 1);
            restore(0x17a564u, last, ebx);
            at(last);
        } else {
            restore(0x17a526u, 0x17a527u, edi);
            restore(0x17a527u, 0x17a528u, esi);
            state.set(eax, state.reg(ebx, 1), 1);
            restore(0x17a52au, 0x17a52bu, ebx);
            at(0x17a52bu);
        }
        (void)state.pop();
    }

public:
    Unlink(State &state, const Cursor *cursor, bool watched = false)
        : state(state), cursor(cursor), watched(watched) {}

    template<class Detach, class Release>
    void run(Detach detach, Release release) {
        save(entry, 0x17a4a1u, ebx);
        save(0x17a4a1u, 0x17a4a2u, esi);
        save(0x17a4a2u, 0x17a4a3u, edi);
        gp[esi] = gp[eax];
        gp[edi] = flags.logic(0, 4);
        find_live_effect();
        flags.logic(gp[edi], 4);
        state.set(ebx, 1, 1);
        if (flags.zf) {
            end(false);
            return;
        }

        call(0x17a4e9u, 0x17a4eeu, detach);
        release_light();
        flags.minus(read(0x17a516u, gp[edi] + 0xfcu), none, 4);
        recheck(0x17a51du);
        if (flags.zf) {
            gp[eax] = gp[esi];
            call(0x17a521u, 0x17a526u, release);
            end(false);
            return;
        }

        clear_linked_flags();
        at(0x17a55cu);
        update_bits(state, 0x17a55cu, gp[edi] + 2u, 1, [](auto bits) { return bits | 0x44u; });
        recheck(0x17a560u);
        end(true);
    }
};

template<class State, class Detach, class Release>
std::uint32_t bridge(State &s, Detach detach, Release release) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_EFFECT_OBSERVER_UNLINK_17A4A0");
        return value && *value;
    }();
    if (reference || s.image != SourcePhysicsContactImage::TitleUpdate15)
        return 0;
    const bool watched = native_particle_birth_observer_detail::active(s);
    const auto *cursor = watched ? s.live_instruction_cursor() : s.immutable_cursor.cursor;
    if (s.services.instruction) {
        if (!cursor || (cursor->first_trace && *cursor->first_trace) ||
            (cursor->second_trace && *cursor->second_trace) ||
            (s.observe && !cursor->observation_only_stores && !watched))
            return 0;
        for (const auto pc : cursor->service_sites)
            if (pc >= entry && pc <= last)
                return 0;
    }
    try {
        Unlink<State>(s, cursor, watched).run(detach, release);
        return done;
    } catch (Resume next) {
        return next.pc;
    }
}
} // namespace halo2::native_effect_observer_unlink_detail
