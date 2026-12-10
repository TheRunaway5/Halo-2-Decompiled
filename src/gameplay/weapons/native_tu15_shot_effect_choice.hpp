#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_tu15_shot_effect_choice {

// Choose and retain an authored firing-effect row. The barrel cycles across
// unused rows, and each row keeps its chosen shot-count span until it expires.
class Choice {
    using State = physics_world_runtime_detail::WorldState;
    using Word = std::uint32_t;
    enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };
    static constexpr Word effects_count = 0xe4u, effects_rows = 0xe8u, effect_size = 0x34u;
    static constexpr Word used_rows = 0x1acu, current_row = 0x1aeu, remaining_shots = 0x1b0u;
    static constexpr Word random_stream = 0x4f3cd8u;

    State &s;
    std::array<Word, 8> &g = s.gp;
    physics_contact_runtime_detail::Flags &flags = s.flags;

    void at(Word pc) { s.instruction_literal(pc); }
    Word read(Word pc, Word address, unsigned width = 4) {
        at(pc);
        return physics_step_detail::r(s.memory, address, width);
    }
    void write(Word pc, Word address, Word value, unsigned width = 2) {
        at(pc);
        physics_step_detail::w(s.memory, s.observe, pc, address, width, value);
    }
    Word barrel(Word offset) const { return g[ebp] + g[edi] + offset; }
    Word definition(Word offset) const { return g[esi] + offset; }
    Word local(Word offset) const { return g[esp] + offset; }
    static Word signed_short(Word value) { return Word(std::bit_cast<std::int16_t>(std::uint16_t(value))); }
    bool positive() const { return !flags.zf && flags.sf == flags.of; }

    void choose_start_index() {
        g[eax] = read(0x10835au, definition(0));
        at(0x10835cu); g[edx] = flags.logic(0, 4);
        s.set(edx, read(0x10835eu, barrel(current_row), 2), 2);
        at(0x108366u); g[eax] = flags.right(g[eax], 1, 4, false);
        at(0x108368u); flags.logic(g[eax] & 1u, 1);
        write(0x10836au, local(0x2cu), g[edx], 4);
        at(0x10836eu);
        if (flags.zf) return;

        g[ecx] = read(0x108370u, random_stream);
        g[eax] = read(0x108376u, g[ecx]);
        at(0x108378u); g[eax] = flags.product(g[eax], 0x19660du);
        at(0x10837eu); g[eax] = flags.plus(g[eax], 0x3c6ef35fu, 4);
        write(0x108383u, g[ecx], g[eax], 4);
        at(0x108385u); g[eax] = flags.right(g[eax], 16, 4, false);
        at(0x108388u); g[edx] = physics_step_detail::si(g[eax]) < 0 ? 0xffffffffu : 0u;
        s.quotient(read(0x108389u, definition(effects_count)), true);
        at(0x10838fu);
    }

    void select_unused() {
        g[ecx] = read(0x108390u, definition(effects_count));
        at(0x108396u); g[eax] = 1;
        at(0x10839bu); g[eax] = flags.shift(g[eax], s.reg(ecx, 1), 4);
        g[ecx] = read(0x10839du, barrel(used_rows), 2);
        at(0x1083a5u); g[eax] = flags.increment(g[eax], 4, true);
        at(0x1083a6u); flags.minus(g[ecx], g[eax], 4);
        at(0x1083a8u);
        if (flags.zf) write(0x1083aau, barrel(used_rows), 0);
        g[eax] = read(0x1083b4u, barrel(used_rows), 2);
        at(0x1083bcu);

        do {
            g[ebx] = read(0x1083c0u, definition(effects_count));
            at(0x1083c6u); g[edx] = flags.increment(g[edx], 4, false);
            at(0x1083c7u); g[ecx] = signed_short(g[edx]);
            at(0x1083cau); flags.minus(g[ecx], g[ebx], 4);
            at(0x1083ccu);
            if (flags.sf == flags.of) {
                at(0x1083ceu); g[edx] = flags.logic(0, 4);
            }
            at(0x1083d0u); g[ebx] = 1;
            at(0x1083d5u); s.set(ecx, s.reg(edx, 1), 1);
            at(0x1083d7u); g[ebx] = flags.shift(g[ebx], s.reg(ecx, 1), 4);
            at(0x1083d9u); flags.logic(g[eax] & g[ebx], 4);
            at(0x1083dbu);
        } while (!flags.zf);
    }

    void retain_chosen_row() {
        g[ebx] = read(0x1083ddu, definition(effects_rows));
        at(0x1083e3u); g[ecx] = signed_short(g[edx]);
        at(0x1083e6u); g[eax] = g[ecx];
        at(0x1083e8u); g[eax] = flags.product(g[eax], effect_size);
        at(0x1083ebu); g[eax] = flags.plus(g[eax], g[ebx], 4);
        at(0x1083edu); g[ebx] = 1;
        at(0x1083f2u); g[ebx] = flags.shift(g[ebx], s.reg(ecx, 1), 4);
        at(0x1083f4u); g[ecx] = flags.logic(0, 4);
        s.set(ecx, read(0x1083f6u, barrel(used_rows), 2), 2);
        write(0x1083feu, barrel(current_row), s.reg(edx, 2));
        at(0x108406u); g[ebx] = flags.logic(g[ebx] | g[ecx], 4);
        write(0x108408u, barrel(used_rows), s.reg(ebx, 2));

        s.set(ecx, read(0x108410u, g[eax], 2), 2);
        s.set(eax, read(0x108413u, g[eax] + 2u, 2), 2);
        at(0x108417u); flags.minus(s.reg(ecx, 2), s.reg(eax, 2), 2);
        at(0x10841au);
        if (flags.zf) {
            write(0x10841cu, barrel(remaining_shots), s.reg(ecx, 2));
            at(0x108424u);
            return;
        }

        g[ebx] = read(0x108426u, random_stream);
        g[edi] = read(0x10842cu, g[ebx]);
        at(0x10842eu); g[edi] = flags.product(g[edi], 0x19660du);
        at(0x108434u); g[edi] = flags.plus(g[edi], 0x3c6ef35fu, 4);
        write(0x10843au, g[ebx], g[edi], 4);
        at(0x10843cu); g[eax] = signed_short(g[eax]);
        at(0x10843fu); g[ebx] = signed_short(g[ecx]);
        at(0x108442u); g[eax] = flags.minus(g[eax], g[ebx], 4);
        at(0x108444u); g[edi] = flags.right(g[edi], 16, 4, false);
        at(0x108447u); g[eax] = flags.product(g[eax], g[edi]);
        g[edi] = read(0x10844au, local(0x18u));
        at(0x10844eu); g[eax] = flags.right(g[eax], 16, 4, false);
        at(0x108451u); g[eax] = flags.plus(g[eax], g[ecx], 4);
        write(0x108453u, barrel(remaining_shots), s.reg(eax, 2));
    }

public:
    explicit Choice(State &state) : s(state) {}

    bool choose() {
        g[eax] = read(0x10833du, definition(effects_count));
        at(0x108343u); flags.logic(g[eax], 4);
        at(0x108345u);
        if (!positive()) return false;
        flags.minus(read(0x10834bu, barrel(remaining_shots), 2), 0, 2);
        at(0x108354u);
        if (positive()) return true;

        choose_start_index();
        for (;;) {
            select_unused();
            retain_chosen_row();
            flags.minus(read(0x10845bu, barrel(remaining_shots), 2), 0, 2);
            at(0x108464u);
            if (positive()) return true;
            flags.minus(s.reg(edx, 2), read(0x108466u, local(0x2cu), 2), 2);
            at(0x10846bu);
            if (flags.zf) return true;
        }
    }

    // Advance the row span and compute the authored age-based misfire chance.
    // The random draw shares the source stream with firing-effect selection.
    void prepare_misfire() {
        auto &x = s.xmm;
        auto &stack = s.fp;
        constexpr Word age_threshold = 0x25cu, age_misfire_chance = 0x260u;
        constexpr Word weapon_age = 0x184u;
        constexpr Word source_one = 0x46a0d0u;
        auto scalar = [&](Word pc, Word address) { return _mm_set_ss(physics_step_detail::f(read(pc, address))); };
        auto extended = [&](Word pc, Word address) { return native_two_bone_solve::x87::load(read(pc, address)); };
        auto below_or_equal = [&] { return flags.cf || flags.zf; };

        g[ecx] = signed_short(read(0x108471u, barrel(current_row), 2));
        const auto remaining = read(0x108479u, barrel(remaining_shots), 2);
        const auto next_remaining = flags.increment(remaining, 2, true);
        physics_step_detail::w(s.memory, s.observe, 0x108479u, barrel(remaining_shots), 2, next_remaining);
        at(0x108481u); g[ecx] = flags.product(g[ecx], effect_size);
        g[eax] = read(0x108484u, definition(effects_rows));
        g[edx] = read(0x10848au, local(0x14u));
        const auto tag = g[edx];
        x[0] = scalar(0x10848eu, tag + age_threshold);
        at(0x108496u); g[ecx] = flags.plus(g[ecx], g[eax], 4);
        at(0x108498u); flags.scalar_compare(x[0], x[2], false);
        at(0x10849bu);
        if (below_or_equal()) return;
        at(0x10849du); flags.scalar_compare(x[3], x[0], false);
        at(0x1084a0u);
        if (below_or_equal()) return;
        x[0] = scalar(0x1084a2u, g[ebp] + weapon_age);
        flags.scalar_compare(x[0], scalar(0x1084aau, tag + age_threshold), false);
        at(0x1084b1u);
        if (below_or_equal()) return;

        g[ebx] = read(0x1084b3u, random_stream);
        stack.push(extended(0x1084b9u, g[ebp] + weapon_age));
        stack.status &= ~0x200u;
        stack.st(0) = physics_step_detail::sub(stack.st(0), extended(0x1084bfu, tag + age_threshold));
        g[eax] = read(0x1084c5u, g[ebx]);
        at(0x1084c7u); g[eax] = flags.product(g[eax], 0x19660du);
        at(0x1084cdu); g[eax] = flags.plus(g[eax], 0x3c6ef35fu, 4);
        stack.st(0) = physics_step_detail::mul(stack.st(0), extended(0x1084d2u, tag + age_misfire_chance));
        stack.push(extended(0x1084d8u, source_one));
        stack.status &= ~0x200u;
        stack.st(0) = physics_step_detail::sub(stack.st(0), extended(0x1084deu, tag + age_threshold));
        write(0x1084e4u, g[ebx], g[eax], 4);
        at(0x1084e6u); g[eax] = flags.right(g[eax], 16u, 4, false);
        at(0x1084e9u); flags.logic(g[eax], 4);
        at(0x1084ebu);
        volatile long double chance = stack.st(1) / stack.st(0);
        stack.st(1) = chance;
        stack.pop();
        write(0x1084edu, local(0x2cu), g[eax], 4);
        stack.push(static_cast<long double>(physics_step_detail::si(read(0x1084f1u, local(0x2cu)))));
        stack.status &= ~0x200u;
        at(0x1084f5u);
        if (flags.sf != flags.of)
            stack.st(0) = physics_step_detail::add(stack.st(0), extended(0x1084f7u, 0x46a0c8u));
        stack.st(0) = physics_step_detail::mul(stack.st(0), extended(0x1084fdu, 0x46a160u));
        at(0x108503u); std::swap(stack.st(0), stack.st(1));
        stack.status &= ~0x200u;
        at(0x108505u); s.compare_and_pop(stack.st(1));
        at(0x108507u); stack.status &= ~0x200u;
        stack.pop();
        at(0x108509u);
        if (!below_or_equal()) write(0x10850bu, local(0x12u), 1, 1);
    }
};

} // namespace halo2::native_tu15_shot_effect_choice
