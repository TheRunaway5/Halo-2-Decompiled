#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <cstdlib>

namespace halo2::native_effect_observer_cleanup_detail {
using namespace native_object_tick_detail::boundary;
using Cursor = SourcePhysicsContactRuntimeServices::InstructionCursor;

constexpr std::uint32_t entry = 0x17e320u;
constexpr std::uint32_t last = 0x17e45du;
constexpr std::uint32_t done = 1u;
constexpr std::uint32_t none = 0xffffffffu;

struct Resume {
    std::uint32_t pc;
};

template<class State>
class Cleanup {
    State &state;
    const Cursor *cursor;
    decltype(State::gp) &gp = state.gp;
    decltype(State::flags) &flags = state.flags;

    void at(std::uint32_t pc) const {
        if (cursor)
            *cursor->position = pc;
    }

    void recheck(std::uint32_t next) const {
        if (cursor ? (cursor->first_trace && *cursor->first_trace) ||
                         (cursor->second_trace && *cursor->second_trace)
                   : bool(state.services.instruction))
            throw Resume{next};
    }

    std::uint32_t read(std::uint32_t pc, std::uint32_t address, unsigned size = 4) {
        at(pc);
        return physics_step_detail::r(state.memory, address, size);
    }

    void load(std::uint32_t pc, std::uint32_t next, unsigned reg, std::uint32_t address) {
        gp[reg] = read(pc, address);
        recheck(next);
    }

    void load_signed_word(std::uint32_t pc, std::uint32_t next, unsigned reg, std::uint32_t address) {
        gp[reg] = std::uint32_t(std::bit_cast<std::int16_t>(std::uint16_t(read(pc, address, 2))));
        recheck(next);
    }

    void load_ax(std::uint32_t pc, std::uint32_t next, std::uint32_t address) {
        state.set(eax, read(pc, address, 2), 2);
        recheck(next);
    }

    void store(std::uint32_t pc, std::uint32_t next, std::uint32_t address, std::uint32_t value,
               unsigned size = 4) {
        at(pc);
        physics_step_detail::w(state.memory, state.observe, pc, address, size, value);
        recheck(next);
    }

    void push(std::uint32_t pc, std::uint32_t next, std::uint32_t value) {
        at(pc);
        native_two_bone_solve::push_word(state, pc, value);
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

    template<class Alternate, class Transform, class Publish>
    void release_attachment_chain(Alternate alternate, Transform transform, Publish publish) {
        flags.minus(gp[eax], none, 4);
        while (!flags.zf) {
            load(0x17e3bcu, 0x17e3c2u, edx, 0x4f7208u);
            load(0x17e3c2u, 0x17e3c5u, edi, gp[edx] + 0x44u);
            gp[eax] = flags.logic(gp[eax] & 0xffffu, 4);
            gp[eax] = flags.product(gp[eax], 0x3cu);
            gp[eax] = flags.plus(gp[eax], gp[edi], 4);
            gp[edi] = gp[eax];
            load(0x17e3d1u, 0x17e3d4u, eax, gp[edi] + 4u);
            store(0x17e3d4u, 0x17e3d8u, gp[esp] + 0x10u, gp[eax]);
            load_ax(0x17e3d8u, 0x17e3dcu, gp[edi] + 2u);
            flags.minus(state.reg(eax, 2), 0xffffu, 2);
            if (!flags.zf) {
                flags.logic(state.reg(eax, 1, 8), 1);
                if (flags.sf) {
                    push(0x17e3e6u, 0x17e3e8u, 0);
                    gp[ecx] = gp[esp] + 0x14u;
                    push(0x17e3ecu, 0x17e3edu, gp[ecx]);
                    push(0x17e3edu, 0x17e3eeu, gp[esi]);
                    call(0x17e3eeu, 0x17e3f3u, alternate);
                    gp[edi] = gp[eax];
                }
            }
            flags.logic(gp[edi], 4);
            if (flags.zf)
                return;
            gp[eax] = flags.logic(0, 4);
            load_ax(0x17e3fbu, 0x17e3ffu, gp[edi] + 2u);
            flags.minus(state.reg(eax, 2), 0xffffu, 2);
            if (!flags.zf) {
                gp[ecx] = gp[esp] + 0x18u;
                gp[edx] = gp[esi];
                call(0x17e40bu, 0x17e410u, transform);
                gp[edx] = gp[edi] + 8u;
                push(0x17e413u, 0x17e414u, gp[edx]);
                gp[ecx] = gp[esp] + 0x1cu;
                call(0x17e418u, 0x17e41du, publish);
            }
            store(0x17e41du, 0x17e423u, gp[edi] + 2u, 0xffffu, 2);
            load(0x17e423u, 0x17e427u, eax, gp[esp] + 0x10u);
            flags.minus(gp[eax], none, 4);
        }
    }

    template<class Alternate, class Transform, class Publish>
    void release_authored_attachments(Alternate alternate, Transform transform, Publish publish) {
        gp[ecx] = gp[esi] + 0x7cu;
        store(0x17e373u, 0x17e377u, gp[esp] + 0x10u, gp[ecx]);
        push(0x17e377u, 0x17e378u, gp[edi]);
        do {
            flags.minus(gp[ebx], 16, 4);
            load(0x17e383u, 0x17e387u, edx, gp[esp] + 0x14u);
            load(0x17e387u, 0x17e389u, eax, gp[edx]);
            store(0x17e389u, 0x17e38du, gp[esp] + 0x10u, gp[eax]);
            if (flags.sf != flags.of) {
                load_signed_word(0x17e38fu, 0x17e393u, edx, gp[ebp] + 6u);
                gp[ecx] = gp[ebx];
                gp[edi] = flags.shift(1, state.reg(ecx, 1), 4);
                flags.logic(gp[edi] & gp[edx], 4);
            } else {
                gp[ecx] = gp[ebx] - 16u;
                gp[edx] = flags.shift(1, state.reg(ecx, 1), 4);
                load_signed_word(0x17e3aau, 0x17e3aeu, ecx, gp[ebp] + 0x26u);
                flags.logic(gp[ecx] & gp[edx], 4);
            }
            state.set(ecx, !flags.zf, 1);
            flags.logic(state.reg(ecx, 1), 1);
            if (!flags.zf)
                release_attachment_chain(alternate, transform, publish);
            load(0x17e429u, 0x17e42du, ecx, gp[esp] + 0x14u);
            load(0x17e42du, 0x17e430u, eax, gp[ebp] + 0xcu);
            gp[ebx] = flags.increment(gp[ebx], 4, false);
            gp[ecx] = flags.plus(gp[ecx], 4, 4);
            flags.minus(gp[ebx], gp[eax], 4);
            store(0x17e436u, 0x17e43au, gp[esp] + 0x14u, gp[ecx]);
        } while (flags.sf != flags.of);
        restore(0x17e440u, 0x17e441u, edi);
    }

public:
    Cleanup(State &state, const Cursor *cursor) : state(state), cursor(cursor) {}

    template<class Check, class Alternate, class Transform, class Publish, class Retire>
    void run(Check check, Alternate alternate, Transform transform, Publish publish, Retire retire) {
        load(entry, 0x17e326u, ecx, 0x4f720cu);
        load(0x17e326u, 0x17e329u, edx, gp[ecx] + 0x44u);
        gp[esp] = flags.minus(gp[esp], 0x3cu, 4);
        push(0x17e32cu, 0x17e32du, gp[ebx]);
        push(0x17e32du, 0x17e32eu, gp[esi]);
        gp[esi] = flags.logic(gp[eax] & 0xffffu, 4);
        gp[esi] = flags.product(gp[esi], 0x190u);
        gp[esi] = flags.plus(gp[esi], gp[edx], 4);
        state.set(ebx, 1, 1);
        call(0x17e340u, 0x17e345u, check);
        flags.logic(state.reg(eax, 1), 1);
        if (!flags.zf) {
            restore(0x17e456u, 0x17e457u, esi);
            state.set(eax, state.reg(ebx, 1), 1);
            restore(0x17e459u, 0x17e45au, ebx);
            gp[esp] = flags.plus(gp[esp], 0x3cu, 4);
            at(last);
        } else {
            load(0x17e34du, 0x17e350u, edx, gp[esi] + 4u);
            load(0x17e350u, 0x17e355u, eax, 0x4f0414u);
            gp[edx] = flags.logic(gp[edx] & 0xffffu, 4);
            gp[edx] = flags.shift(gp[edx], 4, 4);
            push(0x17e35eu, 0x17e35fu, gp[ebp]);
            load(0x17e35fu, 0x17e363u, ebp, gp[edx] + gp[eax] + 8u);
            load(0x17e363u, 0x17e366u, eax, gp[ebp] + 0xcu);
            gp[ebx] = flags.logic(0, 4);
            flags.logic(gp[eax], 4);
            if (!flags.zf && flags.sf == flags.of)
                release_authored_attachments(alternate, transform, publish);
            store(0x17e441u, 0x17e448u, gp[esi] + 0x48u, none);
            call(0x17e448u, 0x17e44du, retire);
            restore(0x17e44du, 0x17e44eu, ebp);
            restore(0x17e44eu, 0x17e44fu, esi);
            state.set(eax, flags.logic(0, 1), 1);
            restore(0x17e451u, 0x17e452u, ebx);
            gp[esp] = flags.plus(gp[esp], 0x3cu, 4);
            at(0x17e455u);
        }
        (void)state.pop();
    }
};

template<class State, class... Children>
std::uint32_t bridge(State &s, Children... children) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_EFFECT_OBSERVER_CLEANUP_17E320");
        return value && *value;
    }();
    if (reference || s.image != SourcePhysicsContactImage::TitleUpdate15)
        return 0;
    const auto *cursor = s.immutable_cursor.cursor;
    if (s.services.instruction) {
        if (!cursor || (cursor->first_trace && *cursor->first_trace) ||
            (cursor->second_trace && *cursor->second_trace) || (s.observe && !cursor->observation_only_stores))
            return 0;
        for (const auto pc : cursor->service_sites)
            if (pc >= entry && pc <= last)
                return 0;
    }
    try {
        Cleanup<State>(s, cursor).run(children...);
        return done;
    } catch (Resume next) {
        return next.pc;
    }
}
} // namespace halo2::native_effect_observer_cleanup_detail
