#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_tu15_shot_frame {

// 10808A establishes the weapon, barrel, and source frame consumed by the
// firing, ammunition, and projectile stages. A weapon with an owner retains
// the owner's datum for subsequent shot preparation and notifications.
inline void initialize(physics_world_runtime_detail::WorldState &state) {
    using physics_step_detail::r;
    using physics_step_detail::w;
    enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };
    auto &g = state.gp;
    auto &flags = state.flags;
    auto at = [&](std::uint32_t pc) { state.instruction_literal(pc); };
    auto read = [&](std::uint32_t pc, std::uint32_t address, unsigned width = 4) {
        at(pc);
        return r(state.memory, address, width);
    };
    auto put = [&](std::uint32_t pc, std::uint32_t offset, std::uint32_t value, unsigned width = 4) {
        at(pc);
        w(state.memory, state.observe, pc, g[esp] + offset, width, value);
    };
    auto save = [&](std::uint32_t pc, Register reg) {
        at(pc);
        native_two_bone_solve::push_word(state, pc, g[reg]);
    };

    constexpr std::uint32_t object_pool = 0x4ecbd0u, tag_table = 0x4f0414u;
    constexpr std::uint32_t no_datum = 0xffffffffu;
    g[ecx] = read(0x10808au, object_pool);
    g[edx] = read(0x108090u, g[ecx] + 0x44u);
    save(0x108093u, ebx);
    const auto weapon = read(0x108094u, g[esp] + 0x1c68u);
    g[ebx] = weapon;
    at(0x10809bu); g[eax] = weapon;
    at(0x10809du); g[eax] = flags.logic(weapon & 0xffffu, 4);
    at(0x1080a2u); g[eax] *= 3u;
    at(0x1080a5u); g[eax] = flags.shift(g[eax], 2, 4);
    save(0x1080a8u, ebp);
    const auto weapon_body = read(0x1080a9u, g[edx] + g[eax] + 8u);
    g[ebp] = weapon_body;
    g[ecx] = read(0x1080adu, weapon_body);
    g[edx] = read(0x1080b0u, tag_table);
    put(0x1080b6u, 0x44u, g[eax]);
    const auto barrel_index = std::bit_cast<std::int16_t>(std::uint16_t(read(0x1080bau, g[esp] + 0x1c70u, 2)));
    g[eax] = std::uint32_t(barrel_index);
    save(0x1080c2u, esi);
    save(0x1080c3u, edi);
    at(0x1080c4u); g[edi] = g[eax];
    put(0x1080c6u, 0x48u, g[eax]);
    at(0x1080cau); g[eax] = flags.product(g[eax], 0xecu);
    at(0x1080d0u); g[edi] = flags.product(g[edi], 0x34u);
    at(0x1080d3u); g[ecx] = flags.logic(g[ecx] & 0xffffu, 4);
    at(0x1080d9u); g[ecx] = flags.shift(g[ecx], 4, 4);
    const auto definition = read(0x1080dcu, g[edx] + g[ecx] + 8u);
    g[ecx] = definition;
    g[esi] = read(0x1080e0u, definition + 0x2d4u);
    at(0x1080e6u); g[esi] = flags.plus(g[esi], g[eax], 4);
    put(0x1080e8u, 0x40u, g[eax]);

    const auto ownership = read(0x1080ecu, weapon_body + 0x12cu, 1);
    flags.logic(ownership & 1u, 1);
    put(0x1080f3u, 0x18u, g[edi]);
    put(0x1080f7u, 0x14u, definition);
    put(0x1080fbu, 0x50u, g[esi]);
    put(0x1080ffu, 0x24u, no_datum);
    at(0x108107u);
    if ((ownership & 1u) != 0) {
        g[eax] = read(0x108109u, weapon_body + 0x154u);
        put(0x10810fu, 0x24u, g[eax]);
    }

    const auto rounds_per_shot = std::bit_cast<std::int16_t>(std::uint16_t(read(0x108113u, g[esi] + 0x2au, 2)));
    g[ecx] = std::uint32_t(rounds_per_shot);
    at(0x108117u); state.xmm[2] = _mm_setzero_ps();
    at(0x10811au); g[eax] = flags.logic(no_datum, 4);
    put(0x10811du, 0x3cu, no_datum);
    put(0x108121u, 0x38u, no_datum);
    at(0x108125u); g[eax] = weapon;
    put(0x108127u, 0x20u, 0);
    put(0x10812du, 0x28u, 0);
    put(0x108133u, 0x13u, 0, 1);
    put(0x108138u, 0x12u, 0, 1);
    put(0x10813du, 0x1cu, g[ecx]);
    put(0x108141u, 0x30u, 0);
}

// Rates that accumulate a whole subshot prepare that many extra shots. The
// original rounding and integer-conversion owners keep their distinct ABIs.
template<class State, class Floor, class Convert, class Spill>
void prepare_extra_shots(State &state, Floor floor, Convert convert, Spill spill) {
    using physics_step_detail::f;
    using physics_step_detail::r;
    using physics_step_detail::w;
    auto &g = state.gp;
    auto &flags = state.flags;
    auto &x = state.xmm;
    auto at = [&](std::uint32_t pc) { state.instruction_literal(pc); };
    auto scalar = [&](std::uint32_t pc, std::uint32_t address) {
        at(pc);
        return r(state.memory, address, 4);
    };
    const auto accumulated = g[7] + g[5] + 0x1c8u;
    constexpr std::uint32_t source_one = 0x46a0d0u;
    x[0] = _mm_set_ss(f(scalar(0x10814eu, accumulated)));
    x[3] = _mm_set_ss(f(scalar(0x108157u, source_one)));
    at(0x10815fu); flags.scalar_compare(x[0], x[3], false);
    at(0x108162u);
    if (flags.cf) return;

    const auto subshots = scalar(0x108164u, accumulated);
    state.fp.push(native_two_bone_solve::x87::load(subshots));
    state.fp.status &= ~0x200u;
    at(0x10816bu); g[4] = flags.minus(g[4], 8, 4);
    at(0x10816eu);
    const auto rounded = spill(state.fp.st(0), state.fp.status);
    w(state.memory, state.observe, 0x10816eu, g[4], 8, rounded);
    state.fp.pop();
    at(0x108171u);
    native_two_bone_solve::push_word(state, 0x108171u, 0x108176u);
    floor(state);
    at(0x108176u); g[4] = flags.plus(g[4], 8, 4);
    at(0x108179u);
    native_two_bone_solve::push_word(state, 0x108179u, 0x10817eu);
    convert(state);
    at(0x10817eu); x[2] = _mm_setzero_ps();
    x[3] = _mm_set_ss(f(scalar(0x108181u, source_one)));
    at(0x108189u); w(state.memory, state.observe, 0x108189u, g[4] + 0x30u, 4, g[0]);
    at(0x10818du); g[0] = flags.increment(g[0], 4, false);
    const auto rounds_per_shot = scalar(0x10818eu, g[4] + 0x1cu);
    g[0] = flags.product(g[0], rounds_per_shot);
    at(0x108193u); w(state.memory, state.observe, 0x108193u, g[4] + 0x1cu, 4, g[0]);
}

enum class MagazineRoute { magazine, energy, denied };

// Cap a batch when a single shot can still be paid for. Energy weapons take
// their own preparation path before reading any magazine runtime state.
inline MagazineRoute prepare_magazine(physics_world_runtime_detail::WorldState &state) {
    using physics_step_detail::r;
    using physics_step_detail::w;
    enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi };
    auto &g = state.gp;
    auto &flags = state.flags;
    const auto frame = g[esp];
    const auto weapon = g[ebp];
    const auto definition = g[esi];
    auto at = [&](std::uint32_t pc) { state.instruction_literal(pc); };
    auto read = [&](std::uint32_t pc, std::uint32_t address, unsigned width = 4) {
        at(pc);
        return r(state.memory, address, width);
    };
    auto put = [&](std::uint32_t pc, std::uint32_t offset, std::uint32_t value) {
        at(pc);
        w(state.memory, state.observe, pc, frame + offset, 4, value);
    };
    auto signed_word = [](std::uint32_t bits) { return std::bit_cast<std::int16_t>(std::uint16_t(bits)); };
    auto less = [&] { return flags.sf != flags.of; };

    const auto magazine = read(0x108197u, definition + 0x28u, 2);
    flags.minus(magazine, 0xffffffffu, 2);
    at(0x10819cu);
    if (flags.zf) return MagazineRoute::energy;

    g[eax] = std::uint32_t(signed_word(read(0x1081a2u, definition + 0x28u, 2)));
    g[edx] = read(0x1081a6u, frame + 0x14u);
    g[ecx] = read(0x1081aau, g[edx] + 0x2c4u);
    g[edx] = read(0x1081b0u, frame + 0x1cu);
    at(0x1081b4u); g[ebx] = g[eax];
    at(0x1081b6u); g[ebx] = flags.product(g[ebx], 0x5cu);
    at(0x1081b9u); g[eax] = flags.shift(g[eax], 4u, 4);
    at(0x1081bcu); g[eax] += weapon + 0x224u;
    const auto magazine_state = g[eax];
    put(0x1081c3u, 0x34u, magazine_state);
    const auto loaded = read(0x1081c7u, magazine_state + 8u, 2);
    state.set(eax, loaded, 2);
    at(0x1081cbu); g[ebx] = flags.plus(g[ebx], g[ecx], 4);
    at(0x1081cdu); g[ecx] = std::uint32_t(signed_word(loaded));
    at(0x1081d0u); flags.minus(g[ecx], g[edx], 4);
    at(0x1081d2u);
    if (less()) {
        const auto single_shot_cost = read(0x1081d4u, definition + 0x2au, 2);
        state.set(edx, single_shot_cost, 2);
        at(0x1081d8u); flags.minus(loaded, single_shot_cost, 2);
        at(0x1081dbu);
        if (!less()) {
            at(0x1081ddu); g[eax] = std::uint32_t(signed_word(single_shot_cost));
            put(0x1081e0u, 0x30u, 0);
            put(0x1081e8u, 0x1cu, g[eax]);
        }
    }

    flags.minus(g[ecx], read(0x1081ecu, frame + 0x1cu), 4);
    at(0x1081f0u);
    if (less()) {
        g[ecx] = read(0x1081f2u, definition);
        at(0x1081f4u); g[ecx] = flags.right(g[ecx], 2u, 4, false);
        at(0x1081f7u); flags.logic(g[ecx] & 1u, 1);
        at(0x1081fau);
        if (flags.zf) return MagazineRoute::denied;
    }
    return MagazineRoute::magazine;
}

template<class State, class Dispatch>
class ShotCost {
    using Word = std::uint32_t;
    enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };
    State &s;
    Dispatch dispatch;
    std::array<Word, 8> &g = s.gp;
    __m128 (&x)[8] = s.xmm;
    physics_contact_runtime_detail::Flags &flags = s.flags;

    void at(Word pc) { s.instruction_literal(pc); }
    Word read(Word pc, Word address, unsigned width = 4) {
        at(pc);
        return physics_step_detail::r(s.memory, address, width);
    }
    void write(Word pc, Word address, Word value, unsigned width = 4) {
        at(pc);
        physics_step_detail::w(s.memory, s.observe, pc, address, width, value);
    }
    void push(Word pc, Word value) { at(pc); native_two_bone_solve::push_word(s, pc, value); }
    void call(Word pc, Word target, Word continuation) {
        push(pc, continuation);
        dispatch(s, target, pc);
    }
    __m128 scalar(Word pc, Word address) { return _mm_set_ss(physics_step_detail::f(read(pc, address))); }
    Word local(Word offset) const { return g[esp] + offset; }

    bool charge_state_blocks_shot() {
        g[edx] = read(0x108200u, local(0x14u));
        g[eax] = read(0x108204u, g[edx] + 0x12cu);
        at(0x10820au); g[eax] = flags.right(g[eax], 11u, 4, false);
        at(0x10820du); flags.logic(g[eax] & 1u, 1);
        at(0x10820fu);
        if (flags.zf) return false;
        x[0] = scalar(0x108211u, g[ebp] + 0x184u);
        at(0x108219u); flags.scalar_compare(x[0], x[3], false);
        at(0x10821cu);
        if (flags.cf) return false;
        g[eax] = read(0x10821eu, local(0x1c74u));
        call(0x108225u, 0x10b0f0u, 0x10822au);
        at(0x10822au); flags.logic(s.reg(eax, 1), 1);
        at(0x10822cu);
        return flags.zf;
    }

    bool owner_blocks_shot() {
        g[edx] = read(0x10824au, local(0x14u));
        g[eax] = read(0x10824eu, g[edx] + 0x12cu);
        at(0x108254u); g[eax] = flags.right(g[eax], 19u, 4, false);
        at(0x108257u); flags.logic(g[eax] & 1u, 1);
        at(0x108259u);
        if (flags.zf) return false;
        g[eax] = read(0x10825bu, local(0x24u));
        at(0x10825fu); flags.minus(g[eax], 0xffffffffu, 4);
        at(0x108262u);
        if (flags.zf) return false;
        g[edx] = read(0x108264u, 0x4ecbd0u);
        at(0x10826au); g[eax] = flags.logic(g[eax] & 0xffffu, 4);
        at(0x10826fu); g[ecx] = g[eax] * 3u;
        g[eax] = read(0x108272u, g[edx] + 0x44u);
        s.set(ecx, read(0x108275u, g[eax] + g[ecx] * 4u + 3u, 1), 1);
        at(0x108279u); g[edx] = 1;
        at(0x10827eu); g[edx] = flags.shift(g[edx], s.reg(ecx, 1), 4);
        at(0x108280u); flags.logic(g[edx] & 2u, 1);
        at(0x108283u);
        if (flags.zf) return false;
        g[eax] = read(0x108285u, local(0x24u));
        call(0x108289u, 0xd3750u, 0x10828eu);
        at(0x10828eu); flags.scalar_compare(x[0], x[2], false);
        at(0x108291u);
        return !flags.cf && !flags.zf;
    }

    void debit_magazine() {
        s.set(eax, read(0x1082a5u, g[ebp] + 0x12cu, 1), 1);
        at(0x1082abu); s.set(eax, flags.right(s.reg(eax, 1), 3u, 1, false), 1);
        at(0x1082aeu); flags.logic(g[eax] & 1u, 1);
        at(0x1082b0u);
        if (!flags.zf) {
            const auto rounds_spent = read(0x1082b2u, local(0x1cu));
            g[ecx] = rounds_spent;
            g[eax] = read(0x1082b6u, local(0x2cu));
            at(0x1082bau); g[eax] = flags.minus(g[eax], rounds_spent, 4);
            g[ecx] = read(0x1082bcu, local(0x34u));
            write(0x1082c0u, g[ecx] + 8u, s.reg(eax, 2), 2);
            at(0x1082c4u);
        } else {
            g[ecx] = read(0x1082c6u, local(0x34u));
        }

        flags.minus(read(0x1082cau, g[ecx] + 8u, 2), 0, 2);
        at(0x1082cfu);
        if (flags.zf || flags.sf != flags.of) {
            g[ebx] = read(0x1082d1u, local(0x1c74u));
            write(0x1082d8u, g[ecx] + 8u, 0, 2);
            at(0x1082deu);
            return;
        }
        flags.logic(read(0x1082e0u, g[ebx], 1) & 2u, 1);
        at(0x1082e3u);
        if (!flags.zf) {
            g[edx] = read(0x1082e5u, local(0x1c74u));
            at(0x1082ecu); g[ecx] = flags.logic(0, 4);
            s.set(ecx, read(0x1082eeu, g[esi] + 0x28u, 2), 2);
            at(0x1082f2u); g[eax] = 5;
            push(0x1082f7u, g[ecx]);
            push(0x1082f8u, g[edx]);
            call(0x1082f9u, 0x10ab50u, 0x1082feu);
            at(0x1082feu); x[2] = _mm_setzero_ps();
            x[3] = scalar(0x108301u, 0x46a0d0u);
        }
        g[ebx] = read(0x108309u, local(0x1c74u));
        at(0x108310u);
    }

public:
    ShotCost(State &state, Dispatch owner_dispatch) : s(state), dispatch(owner_dispatch) {}

    bool pay_magazine() {
        if (charge_state_blocks_shot()) return false;
        g[ecx] = read(0x108232u, local(0x34u));
        at(0x108236u); g[eax] = flags.logic(0, 4);
        const auto loaded = read(0x108238u, g[ecx] + 8u, 2);
        s.set(eax, loaded, 2);
        flags.minus(loaded, read(0x10823cu, g[esi] + 0x2cu, 2), 2);
        write(0x108240u, local(0x2cu), g[eax]);
        at(0x108244u);
        if (flags.sf != flags.of || owner_blocks_shot()) return false;
        flags.logic(read(0x108297u, g[ebp] + g[edi] + 0x1a8u, 1) & 4u, 1);
        at(0x10829fu);
        if (!flags.zf) return false;
        debit_magazine();
        return true;
    }

    bool energy_allows_shot() {
        g[eax] = read(0x108312u, local(0x14u));
        g[ecx] = read(0x108316u, g[eax] + 0x12cu);
        at(0x10831cu); g[ecx] = flags.right(g[ecx], 11u, 4, false);
        at(0x10831fu); flags.logic(g[ecx] & 1u, 1);
        at(0x108322u);
        if (flags.zf) return true;
        x[0] = scalar(0x108324u, g[ebp] + 0x184u);
        at(0x10832cu); flags.scalar_compare(x[0], x[3], false);
        at(0x10832fu);
        return flags.cf;
    }
};

} // namespace halo2::native_tu15_shot_frame
