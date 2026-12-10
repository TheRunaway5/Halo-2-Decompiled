#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_tu15_barrel_fire_admission {

// 1071D0 decides whether the selected barrel can prepare a shot. The source
// frame exposes the burst bounds separately from the return value. The
// subshot accumulator is only advanced after the other-hand gate succeeds.
class Admission {
    using State = physics_world_runtime_detail::WorldState;
    using Word = std::uint32_t;
    enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };
    static constexpr Word object_pool = 0x4ecbd0u, tags = 0x4f0414u;
    static constexpr Word game_clock = 0x51df54u;
    static constexpr Word barrel_state = 0x1a4u;
    static constexpr Word barrel_definition_size = 0xecu, barrel_state_size = 0x34u;
    static constexpr Word selected_barrel_definition = 0x2d4u;
    static constexpr Word admitted = 0x11u, other_barrel_holds = 0x12u, linked_primary = 0x13u;
    static constexpr Word weapon_argument = 0x18u, minimum_out = 0x1cu, maximum_out = 0x20u;

    State &s;
    std::array<Word, 8> &g = s.gp;
    __m128 (&x)[8] = s.xmm;
    physics_contact_runtime_detail::Flags &flags = s.flags;

    void at(Word pc) { s.instruction_literal(pc); }
    Word read(Word pc, Word address, unsigned width = 4) {
        at(pc);
        return physics_step_detail::r(s.memory, address, width);
    }
    __m128 scalar(Word pc, Word address) { return _mm_set_ss(physics_step_detail::f(read(pc, address))); }
    void write(Word pc, Word address, Word value, unsigned width = 1) {
        at(pc);
        physics_step_detail::w(s.memory, s.observe, pc, address, width, value);
    }
    static Word extend(Word word, unsigned width) {
        if (width == 1) return Word(std::bit_cast<std::int8_t>(std::uint8_t(word)));
        return Word(std::bit_cast<std::int16_t>(std::uint16_t(word)));
    }
    Word local(Word offset) const { return g[esp] + offset; }
    Word barrel(Word offset) const { return g[edi] + g[edx] + barrel_state + offset; }
    void save(Word pc, Register reg) { at(pc); native_two_bone_solve::push_word(s, pc, g[reg]); }
    void restore(Word pc, Register reg) { at(pc); g[reg] = s.pop(); }
    Word low(Register reg, unsigned width = 1) const { return s.reg(reg, width); }
    void low(Register reg, Word value, unsigned width) { s.set(reg, value, width); }
    bool below_or_equal() const { return flags.cf || flags.zf; }
    bool less() const { return flags.sf != flags.of; }

    void resolve_barrel() {
        save(0x1071d0u, ecx);
        save(0x1071d1u, ebx);
        at(0x1071d2u); low(ebx, low(eax, 2), 2);
        g[eax] = read(0x1071d5u, local(0xcu));
        at(0x1071d9u); g[eax] = flags.logic(g[eax] & 0xffffu, 4);
        save(0x1071deu, ebp);
        g[ebp] = read(0x1071dfu, tags);
        x[3] = scalar(0x1071e5u, 0x46a0ecu);
        save(0x1071edu, esi);
        at(0x1071eeu); g[esi] = 3u * g[eax];
        g[eax] = read(0x1071f1u, object_pool);
        g[ecx] = read(0x1071f6u, g[eax] + 0x44u);
        at(0x1071f9u); x[2] = _mm_setzero_ps();
        at(0x1071fcu); g[eax] = extend(g[ebx], 2);
        at(0x1071ffu); g[esi] = flags.shift(g[esi], 2u, 4);
        at(0x107202u); g[edx] = g[eax];
        at(0x107204u); g[eax] = flags.product(g[eax], barrel_definition_size);
        save(0x10720au, edi);
        at(0x10720bu); g[edx] = flags.product(g[edx], barrel_state_size);
        g[edi] = read(0x10720eu, g[ecx] + g[esi] + 8u);
        g[ecx] = read(0x107212u, g[edi]);
        at(0x107214u); g[ecx] = flags.logic(g[ecx] & 0xffffu, 4);
        at(0x10721au); g[ecx] = flags.shift(g[ecx], 4u, 4);
        g[ebp] = read(0x10721du, g[ebp] + g[ecx] + 8u);
        g[eax] = flags.plus(g[eax], read(0x107221u, g[ebp] + selected_barrel_definition), 4);
        at(0x107227u); g[ecx] = g[eax];
    }

    void firing_interval() {
        const auto definition = g[ecx];
        x[0] = scalar(0x107229u, definition + 8u);
        x[0] = _mm_sub_ss(x[0], scalar(0x10722eu, definition + 4u));
        x[0] = native_tu15_leaves::ordered_mul_ss(x[0], scalar(0x107233u, barrel(0x10u)));
        x[0] = native_world_leaves_detail::ordered_add_ss(x[0], scalar(0x10723cu, definition + 4u));
        at(0x107241u); flags.scalar_compare(x[0], x[3], false);
        write(0x107244u, local(admitted), 0);
        write(0x107249u, local(other_barrel_holds), 0);
        at(0x10724eu);
        if (below_or_equal()) {
            at(0x107263u); x[1] = x[2];
        } else {
            g[eax] = read(0x107250u, game_clock);
            g[eax] = extend(read(0x107255u, g[eax] + 2u, 2), 2);
            at(0x107259u); x[1] = _mm_cvtsi32_ss(x[1], physics_step_detail::si(g[eax]));
            at(0x10725du); x[1] = _mm_div_ss(x[1], x[0]);
            at(0x107261u);
        }
        x[0] = scalar(0x107266u, g[ebp] + 0x258u);
        at(0x10726eu); flags.scalar_compare(x[0], x[2], false);
        x[0] = scalar(0x107271u, 0x46a0d0u);
        at(0x107279u);
        if (!below_or_equal()) {
            x[2] = scalar(0x10727bu, g[edi] + 0x184u);
            x[2] = native_tu15_leaves::ordered_mul_ss(x[2], scalar(0x107283u, g[ebp] + 0x258u));
            at(0x10728bu); x[2] = native_world_leaves_detail::ordered_add_ss(x[2], x[0]);
            at(0x10728fu); x[2] = native_tu15_leaves::ordered_mul_ss(x[2], x[1]);
            at(0x107293u); x[1] = x[2];
        }
    }

    bool linked_barrel_blocks() {
        const auto definition = g[ecx];
        g[eax] = read(0x107296u, definition);
        at(0x107298u); g[eax] = flags.right(g[eax], 9, 4, false);
        at(0x10729bu); low(eax, flags.logic(low(eax) & 1u, 1), 1);
        write(0x10729du, local(linked_primary), low(eax));
        at(0x1072a1u);
        if (flags.zf) {
            g[eax] = read(0x1072a3u, definition);
            at(0x1072a5u); g[eax] = flags.right(g[eax], 10, 4, false);
            at(0x1072a8u); flags.logic(low(eax) & 1u, 1);
            at(0x1072aau);
            if (flags.zf) return false;
        }
        flags.minus(read(0x1072acu, g[ebp] + 0x2d0u), 1, 4);
        at(0x1072b3u);
        if (flags.zf || less()) return false;
        at(0x1072b5u); g[eax] = flags.logic(0, 4);
        at(0x1072b7u); flags.logic(low(ebx, 2), 2);
        at(0x1072bau); low(eax, flags.zf, 1);
        at(0x1072bdu); g[eax] = flags.product(g[eax], barrel_state_size);
        at(0x1072c0u); g[ebp] = g[edi] + barrel_state + g[eax];
        const auto mode = read(0x1072c7u, g[ebp] + 1u, 1);
        low(eax, mode, 1);
        at(0x1072cau); flags.minus(mode, 1, 1);
        at(0x1072ccu);
        if (flags.zf) {
            low(ebx, read(0x1072ceu, local(linked_primary), 1), 1);
            at(0x1072d2u); flags.logic(low(ebx), 1);
            at(0x1072d4u);
            if (!flags.zf) write(0x1072d6u, local(other_barrel_holds), mode);
        }
        at(0x1072dau); flags.minus(mode, 3, 1);
        at(0x1072dcu);
        bool recovering = flags.zf;
        if (!recovering) {
            at(0x1072deu); flags.minus(mode, 2, 1);
            at(0x1072e0u); recovering = flags.zf;
        }
        if (recovering) {
            g[eax] = read(0x1072e2u, definition);
            at(0x1072e4u); g[eax] = flags.right(g[eax], 10, 4, false);
            at(0x1072e7u); flags.logic(low(eax) & 1u, 1);
            at(0x1072e9u);
            if (!flags.zf) return true;
        }
        low(eax, read(0x1072ebu, local(other_barrel_holds), 1), 1);
        at(0x1072efu); flags.logic(low(eax), 1);
        at(0x1072f1u);
        return !flags.zf;
    }

    void primary_gate() {
        if (!linked_barrel_blocks()) {
            flags.minus(read(0x1072f3u, barrel(6), 2), 0, 2);
            at(0x1072fcu);
            bool ready = flags.zf;
            if (!ready) {
                g[eax] = extend(read(0x1072feu, barrel(0), 1), 1);
                at(0x107306u); x[2] = _mm_cvtsi32_ss(x[2], physics_step_detail::si(g[eax]));
                at(0x10730au); x[2] = native_world_leaves_detail::ordered_add_ss(x[2], x[0]);
                at(0x10730eu); flags.scalar_compare(x[2], x[1], false);
                at(0x107311u); ready = !flags.cf;
            }
            if (ready) {
                at(0x107313u); low(eax, 1, 1);
                write(0x107315u, local(admitted), 1);
                at(0x107319u);
                return;
            }
        }
        low(eax, read(0x10731bu, local(admitted), 1), 1);
    }

    void burst_limits() {
        low(ebx, read(0x10731fu, g[ecx] + 0x1cu, 2), 2);
        at(0x107323u); flags.logic(low(ebx, 2), 2);
        at(0x107326u);
        if (!flags.zf) {
            g[ebp] = read(0x107328u, barrel(6), 2);
            at(0x107330u); g[ebx] = extend(g[ebx], 2);
            at(0x107333u); flags.minus(g[ebp], g[ebx], 4);
            at(0x107335u);
            if (less()) {
                g[ecx] = read(0x107337u, local(minimum_out));
                write(0x10733bu, g[ecx], 0);
                at(0x10733eu);
                g[ecx] = read(0x107375u, local(maximum_out));
                write(0x107379u, g[ecx], 0);
                return;
            }
        }
        low(ecx, read(0x107340u, g[ecx] + 0x1eu, 2), 2);
        at(0x107344u); flags.logic(low(ecx, 2), 2);
        at(0x107347u);
        if (!flags.zf) {
            g[ebx] = read(0x107349u, barrel(6), 2);
            at(0x107351u); g[ecx] = extend(g[ecx], 2);
            at(0x107354u); flags.minus(g[ebx], g[ecx], 4);
            at(0x107356u);
            if (!less()) {
                g[eax] = read(0x107358u, local(minimum_out));
                g[ecx] = read(0x10735cu, local(maximum_out));
                write(0x107360u, g[eax], 0);
                at(0x107363u); low(eax, flags.logic(0, 1), 1);
                write(0x107365u, g[ecx], 1);
                write(0x107368u, local(admitted), 0);
                at(0x10736cu);
                return;
            }
        }
        g[ecx] = read(0x10736eu, local(minimum_out));
        write(0x107372u, g[ecx], 1);
        g[ecx] = read(0x107375u, local(maximum_out));
        write(0x107379u, g[ecx], 0);
    }

    bool other_hand_waits() {
        g[ebx] = read(0x10739fu, object_pool);
        g[ecx] = read(0x1073a5u, g[ebx] + 0x44u);
        g[esi] = read(0x1073a8u, g[ecx] + g[esi] + 8u);
        write(0x1073acu, local(maximum_out), g[ecx], 4);
        flags.logic(read(0x1073b0u, g[esi] + 0x12cu, 1) & 1u, 1);
        at(0x1073b7u);
        if (flags.zf) return false;
        g[ecx] = read(0x1073bdu, g[esi] + 0x154u);
        at(0x1073c3u); flags.minus(g[ecx], 0xffffffffu, 4);
        at(0x1073c6u);
        if (flags.zf) return false;

        g[eax] = read(0x1073ccu, g[ebx] + 0x44u);
        at(0x1073cfu); g[ecx] = flags.logic(g[ecx] & 0xffffu, 4);
        at(0x1073d5u); g[ecx] *= 3u;
        at(0x1073d8u); g[ecx] = flags.shift(g[ecx], 2, 4);
        g[esi] = read(0x1073dbu, g[ecx] + g[eax] + 8u);
        low(ebp, extend(read(0x1073dfu, g[esi] + 0x212u, 1), 1), 2);
        at(0x1073e7u); g[eax] = flags.logic(0xffffffffu, 4);
        at(0x1073eau); flags.minus(low(ebp, 2), 0xffffffffu, 2);
        at(0x1073eeu);
        if (!flags.zf) {
            at(0x1073f0u); g[eax] = extend(g[ebp], 2);
            g[eax] = read(0x1073f3u, g[esi] + 0x218u + g[eax] * 4u);
        }
        g[esi] = read(0x1073fau, g[ebx] + 0x44u);
        g[ecx] = read(0x1073fdu, g[ecx] + g[esi] + 8u);
        low(esi, extend(read(0x107401u, g[ecx] + 0x213u, 1), 1), 2);
        at(0x107409u); g[ebx] = flags.logic(0xffffffffu, 4);
        at(0x10740cu); flags.minus(low(esi, 2), 0xffffffffu, 2);
        at(0x107410u);
        if (!flags.zf) {
            at(0x107412u); g[esi] = extend(g[esi], 2);
            g[ebx] = read(0x107415u, g[ecx] + 0x218u + g[esi] * 4u);
        }
        g[esi] = read(0x10741cu, local(weapon_argument));
        at(0x107420u); g[ecx] = flags.logic(0xffffffffu, 4);
        at(0x107423u); flags.minus(g[esi], g[eax], 4);
        at(0x107425u); if (flags.zf) g[ecx] = g[ebx];
        at(0x107428u); flags.minus(g[esi], g[ebx], 4);
        at(0x10742au); if (flags.zf) g[ecx] = g[eax];
        at(0x10742du); flags.minus(g[ecx], 0xffffffffu, 4);
        at(0x107430u);
        if (!flags.zf) {
            g[eax] = read(0x107432u, local(maximum_out));
            g[esi] = read(0x107436u, g[edi]);
            at(0x107438u); g[ecx] = flags.logic(g[ecx] & 0xffffu, 4);
            at(0x10743eu); g[ecx] *= 3u;
            g[ecx] = read(0x107441u, g[ecx] * 4u + g[eax] + 8u);
            g[eax] = read(0x107445u, g[ecx]);
            at(0x107447u); flags.minus(g[eax], g[esi], 4);
            at(0x107449u);
            if (flags.zf) {
                flags.minus(read(0x10744bu, g[ecx] + g[edx] + barrel_state + 1u, 1), 1u, 1);
                at(0x107453u);
                if (flags.zf) {
                    low(eax, read(0x107455u, g[ecx] + g[edx] + barrel_state, 1), 1);
                    at(0x10745cu); flags.logic(low(eax), 1);
                    at(0x10745eu);
                    if (flags.zf) return true;
                }
            }
        }
        low(eax, read(0x10746au, local(admitted), 1), 1);
        return false;
    }

    void accumulate_subshots() {
        at(0x10746eu); flags.scalar_compare(x[0], x[1], false);
        at(0x107471u);
        if (below_or_equal()) return;
        at(0x107473u); flags.scalar_compare(x[1], x[3], false);
        at(0x107476u);
        if (below_or_equal()) return;
        at(0x107478u); g[edx] = barrel(0x24u);
        at(0x10747fu); x[0] = _mm_div_ss(x[0], x[1]);
        x[0] = native_world_leaves_detail::ordered_add_ss(x[0], scalar(0x107483u, g[edx]));
        write(0x107487u, g[edx], physics_step_detail::u(_mm_cvtss_f32(x[0])), 4);
    }

    void return_to_caller(Word pc) { at(pc); s.pop(); g[esp] += 12u; }

    void restore_barrel_registers(Word first_pop) {
        restore(first_pop, edi);
        restore(first_pop + 1, esi);
        restore(first_pop + 2, ebp);
    }

public:
    explicit Admission(State &state) : s(state) {}
    void run() {
        resolve_barrel();
        firing_interval();
        primary_gate();
        burst_limits();
        flags.logic(read(0x10737cu, barrel(4), 1) & 0x40u, 1);
        at(0x107384u);
        if (!flags.zf) {
            g[edx] = read(0x107386u, local(maximum_out));
            restore_barrel_registers(0x10738au);
            at(0x10738du); low(eax, flags.logic(0, 1), 1);
            write(0x10738fu, g[edx], 1);
            restore(0x107392u, ebx);
            restore(0x107393u, ecx);
            return_to_caller(0x107394u);
            return;
        }
        at(0x107397u); flags.logic(low(eax), 1);
        at(0x107399u);
        if (!flags.zf) {
            if (other_hand_waits()) {
                restore_barrel_registers(0x107460u);
                at(0x107463u); low(eax, flags.logic(0, 1), 1);
                restore(0x107465u, ebx);
                restore(0x107466u, ecx);
                return_to_caller(0x107467u);
                return;
            }
            accumulate_subshots();
        }
        restore_barrel_registers(0x10748bu);
        restore(0x10748eu, ebx);
        restore(0x10748fu, ecx);
        return_to_caller(0x107490u);
    }
};

} // namespace halo2::native_tu15_barrel_fire_admission
