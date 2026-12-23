#pragma once

#include "physics/runtime/native_tu15_frame_player_boundary.hpp"

namespace halo2::native_frame_player {
// 1522E0 consumes the command the current tick published, including the
// action context from 153BA0. The requested selector pair is unaligned.
// Two input flags can independently select the same action in one tick.
struct Command {
    Word buttons, unused04[2];
    float forward, lateral;
    Word unused14[2];
    std::uint16_t requests;
    std::byte selectors[4];
    std::uint16_t unused22, selection, unused26;
    native_player_action::ActionContext action;
    Word target;
    std::int16_t index;
    std::byte unused3a[0x12];
    std::uint8_t options;
};
static_assert(offsetof(Command, requests) == 0x1c && offsetof(Command, selectors) == 0x1e &&
    offsetof(Command, selection) == 0x24 && offsetof(Command, action) == 0x28 &&
    offsetof(Command, target) == 0x34 && offsetof(Command, index) == 0x38 &&
    offsetof(Command, options) == 0x4c);

struct Inventory {
    std::int8_t left, right;
    std::uint8_t requested[2], current[2];
};
static_assert(sizeof(Inventory) == 6 && offsetof(Inventory, current) == 4);

template<class State, class Services, class Angle>
struct Commands : Frame<State, Services, 0x1522e0, 0x152d5c> {
    using Base = Frame<State, Services, 0x1522e0, 0x152d5c>;
    using Base::s;
    using Base::gp;
    using Base::flags;
    using Base::slot;
    using Base::push;
    using Base::pop;
    using Base::read;
    using Base::write;
    using Base::byte;
    using Base::word;
    using Base::call;
    using Base::equal;
    using Base::positive;
    using Base::greater;
    using Base::above;
    using Base::result;
    using Base::cursor;

    Angle angle;
    Commands(State &state, Word *pc, tick::Trace<State> *trace, Services routes, Angle fpatan)
        : Base(state, pc, trace, routes), angle(fpatan) {}

    static constexpr Word tags = 0x4f0414, controls = 0x4f9b54;
    static constexpr Word left = 0x212 + offsetof(Inventory, left), right = 0x212 + offsetof(Inventory, right);
    static constexpr Word requested = 0x212 + offsetof(Inventory, requested);
    static constexpr Word current = 0x212 + offsetof(Inventory, current);
    static constexpr Word items = 0x218;
    static constexpr Word active = offsetof(Player, active_frames), inactive = offsetof(Player, inactive_frames);
    static constexpr Word row = offsetof(DataArray, data), object = offsetof(ObjectHeader, object);
    Word command(Word offset) const { return gp[ebp] + offset; }
    Word requests() const { return command(offsetof(Command, requests)); }
    Word action() const { return command(offsetof(Command, action)); }
    Word item(Word unit, Word index) const { return unit + items + index * 4; }
    void clear(Word pc, Word mask, unsigned width = 1) {
        write(pc, requests(), flags.logic(read(pc, requests(), width) & mask, width), width);
    }
    void begin() {
        gp[esp] = flags.minus(gp[esp], 0x74, 4);
        gp[edx] = read(0x1522e3, slot(0x78));
        gp[eax] = read(0x1522e7, players);
        gp[eax] = read(0x1522ec, gp[eax] + row);
        push(0x1522ef, gp[ebx]);
        gp[ecx] = read(0x1522f0, objects);
        push(0x1522f6, gp[ebp]);
        gp[ebp] = read(0x1522f7, slot(0x88));
        push(0x1522fe, gp[esi]);
        push(0x1522ff, gp[edi]);
        gp[edi] = flags.product(flags.logic(handle_index(gp[edx]), 4), sizeof(Player));
        gp[eax] = flags.plus(gp[eax], gp[edi], 4);
        write(0x152310, slot(0x18), gp[eax]);
        gp[eax] = read(0x152314, slot(0x8c));
        gp[eax] = flags.logic(handle_index(gp[eax]), 4);
        gp[ebx] = 3 * gp[eax];
        gp[eax] = read(0x152323, gp[ecx] + row);
        gp[ebx] = flags.shift(gp[ebx], 2, 4);
        gp[ecx] = read(0x152329, gp[eax] + gp[ebx] + object);
        const auto input = this->template ordinary<std::uint8_t>(requests());
        flags.logic((input ? *input : read(0x15232d, requests(), 1)) & 4, 1);
        write(0x152331, slot(0x1c), gp[ebx]);
        write(0x152335, slot(0x14), gp[ecx]);
    }

    // Resolve the datum again after the helper. The player array and the
    // request bits at the original command address are both still live.
    void mark(unsigned source, Word address_pc, Word data_pc, Word mark_pc, Word mask) {
        gp[source] = read(address_pc, players);
        gp[eax] = read(data_pc, gp[source] + row);
        const auto bits = gp[eax] + gp[edi] + offsetof(Player, flags);
        write(mark_pc, bits, flags.logic(read(mark_pc, bits, 1) | mask, 1), 1);
        gp[eax] = flags.plus(gp[eax], gp[edi], 4);
    }
    void action_requests() {
        if (!flags.zf) {
            gp[ecx] = action();
            gp[eax] = gp[edx];
            call(0x152340, 0x154740);
            if (result()) {
                mark(edx, 0x152349, 0x15234f, 0x152352, 16);
                clear(0x152359, 0xfb);
            }
        }
        flags.logic(read(0x15235d, requests(), 1) & 2, 1);
        gp[esi] = 0xfffd;
        if (!flags.zf) {
            gp[eax] = action();
            push(0x15236b, gp[eax]);
            gp[eax] = read(0x15236c, slot(0x8c));
            call(0x152373, 0x1547c0);
            if (result()) {
                mark(ecx, 0x15237c, 0x152382, 0x152385, 16);
                clear(0x15238c, gp[esi], 2);
            }
            if (flags.logic(read(0x152390, requests(), 1) & 2, 1)) {
                gp[eax] = read(0x152396, slot(0x88));
                gp[ecx] = action();
                push(0x1523a0, 1);
                call(0x1523a2, 0x154470);
                if (result()) {
                    mark(edx, 0x1523ab, 0x1523b1, 0x1523b4, 16);
                    clear(0x1523bb, gp[esi], 2);
                }
            }
        }
    }
    template<bool alternate> void clear_local() {
        mark(eax, alternate ? 0x152449 : 0x1523da, alternate ? 0x15244e : 0x1523df,
             alternate ? 0x152451 : 0x1523e2, 32);
        word(eax, read(alternate ? 0x152458 : 0x1523e9, gp[eax] + offsetof(Player, local), 2));
        if (!equal(gp[eax], none, 2)) {
            gp[edx] = read(alternate ? 0x152462 : 0x1523f3, controls);
            gp[ecx] = flags.product(widen16(gp[eax]), 0x94);
            gp[eax] = gp[ecx] + gp[edx] + 0x14;
            byte(ecx, read(alternate ? 0x152475 : 0x152406, gp[eax] + 0x8e, 1));
            if (flags.logic(gp[ecx], 1))
                write(alternate ? 0x15247f : 0x152410, gp[eax] + 0x8f, 1, 1);
            write(alternate ? 0x152486 : 0x152417, gp[eax] + 0x28, 0xffff, 2);
        }
        if constexpr (alternate) clear(0x15248c, 0x7f);
        else clear(0x15241d, gp[esi], 2);
    }
    void local_actions() {
        if (flags.logic(read(0x1523bf, requests(), 1) & 32, 1)) {
            gp[eax] = read(0x1523c5, slot(0x88));
            gp[ecx] = action();
            push(0x1523cf, 0);
            call(0x1523d1, 0x154470);
            if (result()) clear_local<false>();
        }
        byte(eax, read(0x152421, requests(), 1));
        flags.logic(gp[eax], 1);
        if (!flags.sf) return;
        gp[esi] = read(0x152428, slot(0x88));
        push(0x15242f, 0);
        gp[eax] = gp[esi];
        call(0x152433, 0x1545d0);
        if (!result()) {
            byte(ecx, flags.logic(0, 1));
            gp[eax] = gp[esi];
            call(0x152440, 0x1546b0);
            if (!result()) return;
        }
        clear_local<true>();
    }

    bool has_item() {
        gp[edx] = read(0x152496, objects);
        gp[eax] = read(0x15249c, gp[edx] + row);
        gp[eax] = read(0x15249f, gp[ebx] + gp[eax] + object);
        word(ecx, widen8(read(0x1524a3, gp[eax] + left, 1)));
        gp[esi] = flags.logic(none, 4);
        if (!equal(gp[ecx], gp[esi], 2)) {
            gp[ecx] = widen16(gp[ecx]);
            if (!equal(read(0x1524b6, item(gp[eax], gp[ecx])), gp[esi])) return true;
        }
        gp[edx] = read(0x1524bf, gp[edx] + row);
        gp[eax] = read(0x1524c2, gp[ebx] + gp[edx] + object);
        word(ecx, widen8(read(0x1524c6, gp[eax] + right, 1)));
        if (equal(gp[ecx], gp[esi], 2)) return false;
        gp[ecx] = widen16(gp[ecx]);
        return !equal(read(0x1524d6, item(gp[eax], gp[ecx])), gp[esi]);
    }
    void update_inventory() {
        if (flags.logic(read(0x152490, requests(), 1) & 4, 1) && has_item()) {
            gp[edx] = read(0x1524df, gp[ebp]);
            gp[esi] = read(0x1524e2, slot(0x8c));
            gp[edx] = flags.logic(gp[edx] | 0x10000000, 4);
            push(0x1524ef, gp[esi]);
            write(0x1524f0, gp[ebp], gp[edx]);
            call(0x1524f3, 0xb3000);
            clear(0x1524f8, 0xfb);
        } else gp[esi] = read(0x1524fe, slot(0x8c));
    }

    void seat_button() {
        gp[ecx] = gp[esi];
        call(0x152569, 0xc9550);
        if (result()) return;
        gp[ecx] = read(0x152572, game);
        if (!equal(read(0x152578, gp[ecx] + 12, 1), 4, 1)) {
            push(0x15257e, gp[esi]);
            gp[ecx] = 31;
            call(0x152584, 0xe8e10);
            if (result()) return;
        }
        if (flags.logic(read(0x15258d, gp[ebp]) & 0x04000000, 4)) {
            push(0x152596, gp[esi]);
            gp[ecx] = 22;
            call(0x15259c, 0xe8e10);
        }
    }
    bool wait_for_pose() {
        gp[edx] = read(0x1525b6, objects);
        gp[eax] = read(0x1525bc, gp[edx] + row);
        gp[ecx] = read(0x1525bf, gp[eax] + gp[ebx] + object);
        gp[eax] = widen16(read(0x1525c3, gp[ecx] + 0x12a, 2));
        auto &x = s.xmm;
        x[0] = _mm_setzero_ps();
        gp[eax] = flags.plus(gp[eax], gp[ecx], 4);
        if (!equal(read(0x1525cf, gp[eax]), none) && !equal(read(0x1525d4, gp[eax] + 6, 2), none, 2)) {
            x[0] = scalar(read(0x1525db, gp[eax] + 0x1c));
            x[0] = mul_ss(x[0], scalar(read(0x1525e0, 0x46a17c)));
        }
        x[1] = scalar(read(0x1525e8, 0x46a0d0));
        return above(x[1], x[0]);
    }
    void seat_actions() {
        gp[ecx] = read(0x152505, slot(0x14));
        gp[eax] = read(0x152509, gp[ecx] + 0x14);
        if (equal(gp[eax], none)) return;
        word(ecx, read(0x152515, gp[ecx] + 0x1fc, 2));
        if (equal(gp[ecx], none, 2)) return;
        gp[eax] = flags.logic(handle_index(gp[eax]), 4);
        gp[edx] = 3 * gp[eax];
        gp[eax] = read(0x15252e, objects);
        gp[eax] = read(0x152533, gp[eax] + row);
        gp[edx] = read(0x152536, gp[eax] + gp[edx] * 4 + object);
        gp[eax] = read(0x15253a, gp[edx]);
        gp[edx] = read(0x15253c, tags);
        gp[ecx] = widen16(gp[ecx]);
        gp[eax] = flags.logic(handle_index(gp[eax]), 4);
        gp[ecx] = flags.product(gp[ecx], 0xb0);
        gp[eax] = flags.shift(gp[eax], 4, 4);
        gp[eax] = read(0x152553, gp[eax] + gp[edx] + 8);
        gp[edx] = read(0x152557, gp[eax] + 0x1cc);
        gp[eax] = read(0x15255d, gp[ecx] + gp[edx]);
        gp[eax] = flags.right(gp[eax], 11, 4, false);
        if (flags.logic(gp[eax] & 1, 1)) seat_button();
        if (!flags.logic(read(0x1525a1, requests(), 1) & 6, 1)) return;
        gp[ecx] = gp[esi];
        call(0x1525ad, 0xc9550);
        if (result() && wait_for_pose()) return;
        gp[ecx] = read(0x1525f5, game);
        if (equal(read(0x1525fb, gp[ecx] + 12, 1), 4, 1)) {
            gp[esi] = read(0x152601, slot(0x8c));
            call(0x152608, 0xb35c0);
        } else {
            push(0x15260f, gp[esi]);
            gp[ecx] = 29;
            call(0x152615, 0xe8e10);
            if (!result()) return;
        }
        mark(edx, 0x15261e, 0x152624, 0x152627, 16);
        clear(0x15262e, 0xf9);
    }
    void release_item() {
        if (!flags.logic(read(0x152632, gp[ebp], 1) & 16, 1)) return;
        gp[eax] = read(0x152638, slot(20));
        gp[eax] = read(0x15263c, gp[eax] + 0x238);
        if (equal(gp[eax], none)) return;
        gp[ecx] = read(0x152647, slot(0x88));
        push(0x15264e, gp[eax]);
        push(0x15264f, gp[ecx]);
        call(0x152650, 0x1549d0);
        gp[eax] = gp[esi];
        call(0x152657, 0xcf200);
    }

    void check_distance() {
        auto &x = s.xmm;
        gp[edx] = read(0x1526c1, slot(20));
        x[0] = scalar(read(0x1526c5, gp[edx] + 0x1e4));
        flags.scalar_compare(x[0], scalar(read(0x1526cd, 0x46a0d0)), false);
        if (flags.cf) return;
        gp[eax] = gp[edx];
        gp[edi] = read(0x1526dc, gp[eax] + 0x1c8);
        push(0x1526e2, 3);
        gp[eax] = gp[edi];
        call(0x1526e6, 0xbce50);
        if (!flags.logic(gp[eax], 4)) return;
        gp[esi] = slot(0x38);
        gp[eax] = gp[edi];
        call(0x1526f5, 0xbbe00);
        gp[eax] = read(0x1526fa, slot(0x8c));
        gp[esi] = slot(0x2c);
        call(0x152705, 0xbbe00);

        struct Points { Word x, y, z, other_x, other_y, other_z; };
        if (const auto points = this->template ordinary<Points>(slot(0x2c))) {
            x[0] = sub_ss(scalar(points->x), scalar(points->other_x));
            x[2] = sub_ss(scalar(points->z), scalar(points->other_z));
            x[1] = sub_ss(scalar(points->y), scalar(points->other_y));
        } else {
            x[0] = scalar(read(0x15270a, slot(0x2c)));
            x[0] = sub_ss(x[0], scalar(read(0x152710, slot(0x38))));
            x[2] = scalar(read(0x152716, slot(0x34)));
            x[2] = sub_ss(x[2], scalar(read(0x15271c, slot(0x40))));
            x[1] = scalar(read(0x152722, slot(0x30)));
            x[1] = sub_ss(x[1], scalar(read(0x152728, slot(0x3c))));
        }
        x[3] = mul_ss(x[0], x[0]);
        x[0] = mul_ss(x[2], x[2]);
        x[3] = add_ss(x[3], x[0]);
        x[0] = mul_ss(x[1], x[1]);
        x[3] = add_ss(x[3], x[0]);
        if (above(x[3], scalar(read(0x15274b, 0x46ab7c)))) {
            byte(ebx, 1);
            write(0x152756, slot(0x12), gp[ebx], 1);
        }
    }
    bool action_ready() {
        gp[edx] = read(0x15265c, gp[ebp]);
        gp[edi] = flags.logic(gp[edx] & 32, 4);
        if (!gp[edi]) {
            if (!flags.logic(gp[edx] & 64, 1)) return false;
            gp[ebx] = read(0x15266f, slot(28));
        }
        gp[eax] = read(0x152673, objects);
        gp[ecx] = read(0x152678, gp[eax] + row);
        gp[eax] = read(0x15267b, gp[ecx] + gp[ebx] + object);
        word(ecx, widen8(read(0x15267f, gp[eax] + left, 1)));
        gp[esi] = flags.logic(none, 4);
        if (!equal(gp[ecx], none, 2)) {
            gp[ecx] = widen16(gp[ecx]);
            gp[esi] = read(0x152693, item(gp[eax], gp[ecx]));
        }
        byte(ebx, flags.logic(0, 1));
        flags.logic(gp[edx] & 64, 1);
        write(0x15269f, slot(0x12), gp[ebx], 1);
        if (!flags.zf && !equal(gp[esi], none)) {
            gp[ecx] = gp[esi];
            call(0x1526b4, 0x106390);
            if (!result()) {
                gp[eax] = gp[esi];
                call(0x152782, 0x1063d0);
                return result();
            }
            check_distance();
            gp[ecx] = read(0x15275a, slot(24));
            byte(eax, read(0x15275e, gp[ecx] + offsetof(Player, timer_a), 1));
            if (positive(gp[eax], 1)) return false;
            gp[eax] = read(0x152769, slot(20));
            if (const auto inventory = this->template ordinary<Inventory>(gp[eax] + left)) {
                byte(edx, Word(inventory->left));
                return equal(gp[edx], inventory->current[0], 1);
            }
            byte(edx, read(0x15276d, gp[eax] + left, 1));
            return equal(gp[edx], read(0x152773, gp[eax] + current, 1), 1);
        }
        if (!flags.logic(gp[edi], 4)) return false;
        gp[eax] = read(0x152799, slot(24));
        byte(ecx, read(0x15279d, gp[eax] + offsetof(Player, timer_b), 1));
        if (positive(gp[ecx], 1)) return false;
        gp[ecx] = gp[esi];
        call(0x1527aa, 0x106390);
        if (!result()) return true;
        gp[ecx] = read(0x1527b3, slot(24));
        byte(eax, read(0x1527b7, gp[ecx] + offsetof(Player, timer_a), 1));
        return !positive(gp[eax], 1);
    }

    void publish_action() {
        gp[esi] = read(0x1527c2, command(offsetof(Command, action) + offsetof(native_player_action::ActionContext, melee_target)));
        push(0x1527c5, 3);
        gp[eax] = gp[esi];
        gp[edi] = flags.logic(none, 4);
        call(0x1527cc, 0xbce50);
        if (flags.logic(gp[eax], 4)) gp[edi] = gp[esi];
        gp[edx] = flags.logic(0, 4);
        write(0x1527d8, slot(0x44), gp[edx]);
        gp[eax] = flags.logic(0, 4);
        write(0x1527de, slot(0x48), gp[edx]);
        write(0x1527e2, slot(0x4c), gp[edx]);
        byte(eax, flags.logic(gp[ebx], 1) != 0);
        for (Word i = 0; i < 4; ++i) write(0x1527eb + i * 4, slot(0x50 + i * 4), gp[edx]);
        write(0x1527fb, slot(0x4c), gp[edi]);
        gp[edi] = slot(0x44);
        gp[eax] = flags.increment(gp[eax], 4, false);
        write(0x152804, slot(0x48), gp[eax], 2);
        gp[eax] = read(0x152809, slot(0x8c));
        write(0x152810, slot(0x60), gp[edx]);
        write(0x152814, slot(0x44), 0x1b);
        call(0x15281c, 0xe8e50);
        if (!result()) return;
        byte(eax, read(0x152825, slot(0x12), 1));
        if (!result()) return;
        gp[ecx] = read(0x15282d, clock_data);
        gp[edx] = widen16(read(0x152833, gp[ecx] + 2, 2));
        auto &value = s.xmm[0];
        value = _mm_cvtsi32_ss(value, fp::si(gp[edx]));
        value = mul_ss(value, scalar(read(0x15283b, 0x46a190)));
        write(0x152843, slot(32), bits(value));
        s.fp.push(fp::ext(fp::f(read(0x152849, slot(32)))));
        this->integer(0x15284d, 36);
        byte(eax, read(0x152851, slot(36), 1));
        gp[ecx] = read(0x152855, slot(24));
        write(0x152859, gp[ecx] + offsetof(Player, timer_a), gp[eax], 1);
    }
    void item_flags() {
        gp[esi] = read(0x15285c, objects);
        gp[edx] = read(0x152862, gp[esi] + row);
        gp[ebx] = read(0x152865, slot(28));
        gp[eax] = read(0x152869, gp[ebx] + gp[edx] + object);
        word(ecx, widen8(read(0x15286d, gp[eax] + left, 1)));
        if (equal(gp[ecx], none, 2)) return;
        gp[ecx] = widen16(gp[ecx]);
        if (equal(read(0x15287e, item(gp[eax], gp[ecx])), none)) return;
        gp[edx] = read(0x152888, gp[esi] + row);
        gp[ecx] = read(0x15288b, gp[ebx] + gp[edx] + object);
        word(edx, widen8(read(0x15288f, gp[ecx] + left, 1)));
        gp[eax] = flags.logic(none, 4);
        if (!equal(gp[edx], none, 2)) {
            gp[eax] = widen16(gp[edx]);
            gp[eax] = read(0x1528a3, item(gp[ecx], gp[eax]));
        }
        gp[edx] = read(0x1528aa, gp[esi] + row);
        gp[eax] = flags.logic(handle_index(gp[eax]), 4);
        gp[ecx] = 3 * gp[eax];
        gp[eax] = read(0x1528b5, gp[edx] + 4 * gp[ecx] + object);
        gp[ecx] = read(0x1528b9, gp[eax]);
        gp[edx] = read(0x1528bb, tags);
        gp[ecx] = flags.shift(flags.logic(handle_index(gp[ecx]), 4), 4, 4);
        gp[eax] = read(0x1528ca, gp[ecx] + gp[edx] + 8);
        gp[ecx] = read(0x1528ce, gp[eax] + 0x12c);
        gp[ecx] = flags.right(gp[ecx], 12, 4, false);
        if (flags.logic(gp[ecx] & 1, 1))
            write(0x1528dc, gp[ebp], flags.logic(read(0x1528dc, gp[ebp]) & 0xfbffffff, 4));
    }
    void action_22() {
        if (!flags.logic(read(0x1528e3, gp[ebp]) & 0x04000000, 4)) return;
        gp[eax] = read(0x1528ec, slot(0x8c));
        gp[edx] = flags.logic(0, 4);
        for (Word i = 0; i < 7; ++i) write(0x1528f5 + i * 4, slot(0x64 + i * 4), gp[edx]);
        gp[edi] = slot(0x64);
        write(0x152915, slot(0x80), gp[edx]);
        write(0x15291c, slot(0x64), 22);
        call(0x152924, 0xe8e50);
        gp[esi] = read(0x152929, objects);
    }
    void selectors() {
        gp[edx] = read(0x15292f, gp[esi] + row);
        gp[eax] = read(0x152932, gp[ebx] + gp[edx] + object);
        const auto inventory = this->template ordinary<Inventory>(gp[eax] + left);
        if (!equal(inventory ? Word(inventory->left) : read(0x152936, gp[eax] + left, 1), 0xff, 1) &&
            !equal(inventory ? Word(inventory->right) : read(0x15293f, gp[eax] + right, 1), 0xff, 1)) {
            gp[eax] = read(0x152948, slot(20));
            gp[ecx] = read(0x15294c, gp[eax] + requested);
            write(0x152952, command(offsetof(Command, selectors)), gp[ecx]);
            return;
        }
        gp[eax] = read(0x152957, gp[esi] + row);
        gp[eax] = read(0x15295a, gp[ebx] + gp[eax] + object);
        word(ecx, widen8(read(0x15295e, gp[eax] + left, 1)));
        if (equal(gp[ecx], none, 2)) return;
        gp[ecx] = widen16(gp[ecx]);
        gp[eax] = read(0x15296f, item(gp[eax], gp[ecx]));
        if (equal(gp[eax], none)) return;
        gp[eax] = 3 * flags.logic(handle_index(gp[eax]), 4);
        gp[ecx] = read(0x152983, gp[edx] + gp[eax] * 4 + object);
        gp[edx] = read(0x152987, gp[ecx]);
        gp[eax] = read(0x152989, tags);
        gp[edx] = flags.shift(flags.logic(handle_index(gp[edx]), 4), 4, 4);
        gp[ecx] = read(0x152997, gp[edx] + gp[eax] + 8);
        gp[edx] = read(0x15299b, gp[ecx] + 0x12c);
        gp[edx] = flags.right(gp[edx], 3, 4, false);
        if (!flags.logic(gp[edx] & 1, 1)) return;
        gp[eax] = read(0x1529a9, slot(20));
        gp[ecx] = read(0x1529ad, gp[eax] + requested);
        flags.logic(read(0x1529b3, gp[ebp]) & 0x04010000, 4);
        write(0x1529ba, command(offsetof(Command, selectors)), gp[ecx]);
        if (!flags.zf) {
            gp[eax] = read(0x1529bf, slot(0x88));
            byte(ecx, 1);
            call(0x1529c8, 0x1546b0);
        }
    }

    // The two movement limits are integer x87 spills of the tick rate
    // multiplied by two distinct parameter words.
    void limits() {
        auto &x = s.xmm;
        gp[eax] = read(0x1529ea, clock_data);
        gp[edx] = widen16(read(0x1529ef, gp[eax] + 2, 2));
        gp[ecx] = read(0x1529f3, globals);
        gp[esi] = read(0x1529f9, gp[ecx] + 0xf4);
        x[0] = _mm_cvtsi32_ss(x[0], fp::si(gp[edx]));
        x[0] = mul_ss(x[0], scalar(read(0x152a03, gp[esi] + 32)));
        write(0x152a08, slot(19), 0, 1);
        write(0x152a0d, slot(36), bits(x[0]));
        s.fp.push(fp::ext(fp::f(read(0x152a13, slot(36)))));
        this->integer(0x152a17, 32);
        gp[eax] = widen16(read(0x152a1b, gp[eax] + 2, 2));
        x[0] = _mm_cvtsi32_ss(x[0], fp::si(gp[eax]));
        x[0] = mul_ss(x[0], scalar(read(0x152a23, gp[esi] + 36)));
        write(0x152a28, slot(36), bits(x[0]));
        s.fp.push(fp::ext(fp::f(read(0x152a2e, slot(36)))));
        this->integer(0x152a32, 40);
        gp[ecx] = read(0x152a36, objects);
        gp[edx] = read(0x152a3c, gp[ecx] + row);
        gp[eax] = read(0x152a3f, slot(28));
        gp[eax] = read(0x152a43, gp[edx] + gp[eax] + object);
        word(edx, widen8(read(0x152a47, gp[eax] + left, 1)));
        x[2] = scalar(read(0x152a4f, gp[esi] + 40));
        gp[ecx] = flags.logic(none, 4);
        if (!equal(gp[edx], none, 2)) {
            gp[ecx] = widen16(gp[edx]);
            gp[ecx] = read(0x152a60, item(gp[eax], gp[ecx]));
        }
        flags.minus(gp[ecx], none, 4);
        write(0x152a6a, slot(18), 0, 1);
        if (!flags.zf) {
            call(0x152a71, 0x106410);
            write(0x152a76, slot(18), gp[eax], 1);
        }
    }

    // Keep the angle spill ahead of the second pair of input reads.
    // Magnitude stays in extended precision through the first comparison.
    void direction() {
        auto &stack = s.fp;
        stack.push(fp::ext(fp::f(read(0x152a7a, command(offsetof(Command, lateral))))));
        stack.push(fp::ext(fp::f(read(0x152a7d, command(offsetof(Command, forward))))));
        stack.st(1) = angle(stack.st(1), stack.st(0));
        stack.pop();
        write(0x152a82, slot(36), fp::u(fp::spill(stack.st(0))));
        stack.pop();
        stack.push(fp::ext(fp::f(read(0x152a86, command(offsetof(Command, lateral))))));
        stack.push(fp::ext(fp::f(read(0x152a89, command(offsetof(Command, forward))))));
        if (cursor) *cursor = 0x152a8c;
        stack.push(stack.st(0));
        stack.st(0) = fp::mul(stack.st(0), stack.st(1));
        if (cursor) *cursor = 0x152a90;
        stack.push(stack.st(2));
        stack.st(0) = fp::mul(stack.st(0), stack.st(3));
        stack.st(1) = fp::add(stack.st(1), stack.st(0));
        stack.pop();
        stack.st(0) = x87::root(stack.st(0));
        stack.st(2) = stack.st(0);
        stack.pop();
        stack.pop();
        stack.push(fp::ext(fp::f(read(0x152a9c, gp[esi] + 48))));
        std::swap(stack.st(0), stack.st(1));
        s.compare_and_pop(stack.st(1));
        stack.pop();
        if (flags.cf || flags.zf) return;

        auto &x = s.xmm;
        x[1] = scalar(read(0x152aa7, gp[esi] + 52));
        x[1] = mul_ss(x[1], scalar(read(0x152aac, 0x46ab78)));
        x[0] = scalar(read(0x152ab4, slot(36)));
        if (!above(x[0], x[1])) return;
        x[1] = scalar(read(0x152abf, gp[esi] + 52));
        x[1] = mul_ss(x[1], scalar(read(0x152ac4, 0x46a164)));
        if (above(x[1], x[0])) write(0x152ad1, slot(19), 1, 1);
    }
    void clamp_frames() {
        auto &x = s.xmm;
        gp[edx] = read(0x152ad6, slot(24));
        struct Frames { std::int16_t active, inactive; };
        if (const auto frames = this->template ordinary<Frames>(gp[edx] + active)) {
            gp[eax] = Word(frames->inactive);
            gp[ecx] = Word(frames->active);
        } else {
            gp[eax] = widen16(read(0x152ada, gp[edx] + inactive, 2));
            gp[ecx] = widen16(read(0x152ae1, gp[edx] + active, 2));
        }
        x[1] = _mm_cvtsi32_ss(x[1], fp::si(gp[eax]));
        x[1] = mul_ss(x[1], x[2]);
        x[0] = _mm_cvtsi32_ss(x[0], fp::si(gp[ecx]));
        gp[ecx] = read(0x152af4, slot(32));
        x[0] = sub_ss(x[0], x[1]);
        x[1] = _mm_setzero_ps();
        if (above(x[1], x[0])) {
            gp[eax] = flags.logic(0, 4);
            write(0x152b06, gp[edx] + inactive, gp[eax], 2);
        } else {
            gp[eax] = read(0x152b0f, slot(40));
            gp[esi] = gp[eax] + gp[ecx];
            x[1] = _mm_cvtsi32_ss(x[1], fp::si(gp[esi]));
            flags.scalar_compare(x[0], x[1], false);
            if (flags.cf) return;
            write(0x152b1f, gp[edx] + inactive, 0, 2);
            gp[eax] = flags.plus(gp[eax], gp[ecx], 4);
        }
        write(0x152b2a, gp[edx] + active, gp[eax], 2);
    }

    // The first set of conditions clamps the accumulated frames to the
    // first limit. The second set can clear the result independently.
    bool interruption() {
        gp[edi] = read(0x152b31, slot(0x8c));
        gp[esi] = read(0x152b38, gp[ebp]);
        gp[eax] = gp[edi];
        call(0x152b3d, 0x111f70);
        gp[edx] = read(0x152b42, slot(20));
        byte(ebx, gp[eax]);
        word(eax, widen8(read(0x152b48, gp[edx] + 0x240, 1)));
        flags.minus(read(0x152b50, command(offsetof(Command, selection)), 2), gp[eax], 2);
        byte(eax, read(0x152b54, gp[ebp], 1));
        byte(ecx, !flags.zf);
        gp[edx] = flags.right(gp[esi], 28, 4, false);
        byte(edx, flags.logic(gp[edx] | gp[eax], 1));
        byte(ebx, flags.logic(gp[ebx] | gp[ecx], 1));
        byte(edx, flags.logic(gp[edx] & 1, 1));
        gp[ecx] = gp[edi];
        byte(ebx, flags.logic(gp[ebx] | gp[edx], 1));
        call(0x152b6a, 0xce8a0);
        gp[ecx] = flags.right(gp[esi], 26, 4, false);
        for (auto shift : {17, 16, 5, 4}) {
            gp[edx] = flags.right(gp[esi], shift, 4, false);
            byte(ecx, flags.logic(gp[ecx] | gp[edx], 1));
        }
        byte(ecx, flags.logic(gp[ecx] | read(0x152b90, gp[ebp], 1), 1));
        byte(edx, read(0x152b93, slot(18), 1));
        byte(ecx, flags.logic(gp[ecx] & 1, 1));
        byte(eax, flags.logic(gp[eax] | gp[ecx], 1));
        byte(eax, flags.logic(gp[eax] | gp[edx], 1));
        return flags.logic(gp[ebx], 1) || result();
    }
    void adjust_frames() {
        auto &value = s.xmm[0];
        gp[esi] = read(0x152ba6, slot(24));
        gp[ecx] = widen16(read(0x152baa, gp[esi] + inactive, 2));
        value = _mm_cvtsi32_ss(value, fp::si(gp[ecx]));
        value = mul_ss(value, s.xmm[2]);
        write(0x152bb9, slot(40), bits(value));
        s.fp.push(fp::ext(fp::f(read(0x152bbf, slot(40)))));
        this->integer(0x152bc3, 36);
        gp[edi] = widen16(read(0x152bc7, gp[esi] + active, 2));
        gp[edi] = flags.minus(gp[edi], read(0x152bce, slot(36)), 4);
        gp[ecx] = flags.increment(Word(flags.sf), 4, true);
        gp[ecx] = flags.logic(gp[ecx] & gp[edi], 4);
        gp[edi] = flags.logic(0, 4);
        flags.logic(gp[ebx], 1);
        write(0x152be1, gp[esi] + active, gp[ecx], 2);
        write(0x152be8, gp[esi] + inactive, gp[edi], 2);
        if (!flags.zf) {
            gp[edx] = read(0x152bf1, slot(32));
            gp[ecx] = widen16(gp[ecx]);
            flags.minus(gp[ecx], gp[edx], 4);
            if (greater()) gp[ecx] = gp[edx];
            write(0x152bfd, gp[esi] + active, gp[ecx], 2);
        }
        if (result()) write(0x152c08, gp[esi] + active, gp[edi], 2);
    }
    void movement() {
        gp[edx] = read(0x1529cd, slot(20));
        if (equal(read(0x1529d1, gp[edx] + 20), none)) {
            gp[eax] = read(0x1529db, game);
            flags.minus(read(0x1529e0, gp[eax] + 8), 2, 4);
        } else {
            clear_frames();
            return;
        }
        if (flags.zf) {
            clear_frames();
            return;
        }
        limits();
        direction();
        clamp_frames();
        if (interruption()) adjust_frames();
        else gp[esi] = read(0x152c11, slot(24));
        gp[edx] = read(0x152c15, slot(20));
        byte(eax, read(0x152c19, gp[edx] + 0xaa, 1));
        if (!result()) {
            gp[eax] = read(0x152c23, slot(0x8c));
            call(0x152c2a, 0xe65a0);
            if (result()) return;
        }
        byte(eax, read(0x152c33, slot(19), 1));
        const bool moving = result();
        const Word pc = moving ? 0x152c3b : 0x152c44;
        const auto address = gp[esi] + (moving ? active : inactive);
        write(pc, address, flags.increment(read(pc, address, 2), 2, false), 2);
    }
    void clear_frames() {
        gp[eax] = read(0x152c4d, slot(24));
        gp[ecx] = flags.logic(0, 4);
        write(0x152c53, gp[eax] + active, gp[ecx], 2);
        write(0x152c5a, gp[eax] + inactive, gp[ecx], 2);
        gp[esi] = gp[eax];
    }

    bool tracks_target() {
        gp[ebx] = read(0x152c63, objects);
        gp[ecx] = read(0x152c69, gp[ebx] + row);
        gp[eax] = read(0x152c6c, slot(28));
        gp[ecx] = read(0x152c70, gp[eax] + gp[ecx] + object);
        word(edx, widen8(read(0x152c74, gp[ecx] + left, 1)));
        gp[edi] = flags.logic(none, 4);
        if (!equal(gp[edx], none, 2)) {
            gp[edx] = widen16(gp[edx]);
            gp[edi] = read(0x152c88, item(gp[ecx], gp[edx]));
        }
        gp[ecx] = read(0x152c8f, gp[ebx] + row);
        gp[ecx] = read(0x152c92, gp[eax] + gp[ecx] + object);
        word(edx, widen8(read(0x152c96, gp[ecx] + right, 1)));
        gp[ebx] = flags.logic(none, 4);
        if (!equal(gp[edx], none, 2)) {
            gp[edx] = widen16(gp[edx]);
            gp[ebx] = read(0x152caa, item(gp[ecx], gp[edx]));
        }
        if (!equal(gp[edi], none)) {
            gp[eax] = gp[edi];
            call(0x152cb8, 0x106230);
            if (result()) return true;
        }
        if (equal(gp[ebx], none)) return false;
        gp[eax] = gp[ebx];
        call(0x152cc8, 0x106230);
        return result();
    }
    bool age_target() {
        if (equal(read(0x152ced, gp[esi] + offsetof(Player, target)), gp[ecx])) return false;
        gp[eax] = read(0x152cf5, gp[esi] + offsetof(Player, target_age));
        gp[edx] = read(0x152cfb, clock_data);
        gp[eax] = flags.increment(gp[eax], 4, false);
        write(0x152d02, gp[esi] + offsetof(Player, target_age), gp[eax]);
        auto &x = s.xmm[0];
        x = _mm_cvtsi32_ss(x, fp::si(gp[eax]));
        x = mul_ss(x, scalar(read(0x152d0c, gp[edx] + 4)));
        return above(x, scalar(read(0x152d11, 0x46a100)));
    }
    void finish() {
        if (!tracks_target()) {
            gp[eax] = flags.logic(none, 4);
            write(0x152d3e, gp[esi] + offsetof(Player, target), gp[eax]);
        } else {
            gp[eax] = read(0x152cd1, command(offsetof(Command, target)));
            gp[ecx] = flags.logic(none, 4);
            if (!equal(gp[eax], gp[ecx]) &&
                !flags.logic(read(0x152cdb, command(offsetof(Command, options)), 1) & 1, 1)) {
                write(0x152ce1, gp[esi] + offsetof(Player, target), gp[eax]);
                word(eax, read(0x152ce7, command(offsetof(Command, index)), 2));
            } else {
                if (age_target()) {
                    gp[edi] = pop(0x152d1a);
                    write(0x152d1b, gp[esi] + offsetof(Player, target), gp[ecx]);
                    write(0x152d21, gp[esi] + offsetof(Player, target_index), gp[ecx], 2);
                    write(0x152d28, gp[esi] + offsetof(Player, target_age), 0);
                    gp[esi] = pop(0x152d32);
                    gp[ebp] = pop(0x152d33);
                    gp[ebx] = pop(0x152d34);
                    this->return_to(0x152d38, 0x74, 12);
                    return;
                }
                restore();
                return;
            }
        }
        write(0x152d44, gp[esi] + offsetof(Player, target_index), gp[eax], 2);
        write(0x152d4b, gp[esi] + offsetof(Player, target_age), 0);
        restore();
    }
    void restore() {
        gp[edi] = pop(0x152d55);
        gp[esi] = pop(0x152d56);
        gp[ebp] = pop(0x152d57);
        gp[ebx] = pop(0x152d58);
        this->return_to(0x152d5c, 0x74, 12);
    }
    void run() {
        begin();
        action_requests();
        local_actions();
        update_inventory();
        seat_actions();
        release_item();
        if (action_ready()) publish_action();
        item_flags();
        action_22();
        selectors();
        movement();
        finish();
    }
};

template<class State, class Replay, class Services, class Angle>
Word commands(State &s, Replay replay, Services services, Angle angle) {
    return run<Commands<State, Services, Angle>>(s, replay, services, angle);
}
} // namespace halo2::native_frame_player
