#pragma once

#include "physics/runtime/physics_contact_runtime_internal.hpp"
#include "physics/runtime/native_tu15_frame_player_boundary.hpp"

namespace halo2::native_frame_multiplayer_rules {
namespace player = native_frame_player;
using enum native_object_tick_detail::boundary::Register;
using player::Word;
using player::DataArray;
using player::ObjectHeader;
using player::mul_ss;
using player::scalar;
using player::bits;
using player::none;
using player::game;
using player::players;
using player::clock_data;
using player::objects;
using player::widen16;
namespace fp = physics_step_detail;

inline constexpr Word engine = 0x4f63b8, implementations = 0x56dfa0;
inline constexpr Word player_refs = 0x2c, stage = 0x6c, rounds = 0x6e;
inline constexpr Word countdown = 0xc00, requested = 0xc04, kind = 0xc14;
inline constexpr Word pending = 0x51dfa0, publishing = 0x51dfa1;

// The 36-byte rule result starts with ten ordinary bytes. The default
// implementation fills an unaligned list of nine shorts at byte 10.
struct RuleResult {
    std::byte prefix[10];
    std::int16_t entries[9];
    std::byte tail[8];
};
struct MatchTimer {
    std::uint8_t enabled, announced;
    std::uint16_t reserved;
    Word remaining;
};
struct Masks { Word low, high; };
struct Position { Word x, y, z; };
static_assert(sizeof(RuleResult) == 36 && offsetof(RuleResult, entries) == 10);
static_assert(sizeof(MatchTimer) == 8 && offsetof(MatchTimer, remaining) == 4);
static_assert(sizeof(Masks) == 8 && sizeof(Position) == 12);

inline constexpr Word last(Word entry) {
    switch (entry) {
    case 0x2c5fb0: return 0x2c5fe7;
    case 0x15f450: return 0x15f5d2;
    case 0x25c250: return 0x25c287;
    case 0x2c5f80: return 0x2c5fad;
    case 0x15ba10: return 0x15ba6b;
    case 0x15efa0: return 0x15f13a;
    case 0x31d520: return 0x31d525;
    case 0x13b990: return 0x13b9e7;
    case 0xce940: return 0xcea61;
    case 0x25bd70: return 0x25bd7a;
    case 0x1f1030: return 0x1f1155;
    case 0x25bc50: return 0x25bc56;
    case 0x25bc40: return 0x25bc44;
    default: return 0;
    }
}
inline bool reference() {
    static const bool use_original = [] {
        const auto *p = std::getenv("HALO2_REFERENCE_FRAME_MULTIPLAYER_RULES");
        return p && *p;
    }();
    return use_original;
}

template<Word entry, class State, class Services>
struct Rules : player::Frame<State, Services, entry, last(entry)> {
    using Base = player::Frame<State, Services, entry, last(entry)>;
    using Base::Base;
    using Base::s;
    using Base::gp;
    using Base::flags;
    using Base::cursor;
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
    using Base::result;
    using Base::return_to;

    void method(Word site, Word address) {
        const Word target = read(site, address);
        push(site, site + 6);
        this->services(s, target, site);
        if (!player::admissible(s, cursor, entry, last(entry))) throw player::Resume{site + 6};
    }
    Word records(Word pc, Word table) {
        const Word address = table + offsetof(DataArray, data);
        if (const auto first = this->template ordinary<Word>(address)) return *first;
        return read(pc, address);
    }
    void clear_rule(Word address, Word first) {
        write(first, address, 0);
        for (Word i = 1; i != sizeof(RuleResult) / 4; ++i)
            write(first + 2 + 3 * (i - 1), address + 4 * i, 0);
    }
    void default_rule() {
        gp[eax] = read(0x25c250, slot(4));
        gp[ecx] = flags.logic(0, 4);
        gp[edx] = gp[eax];
        clear_rule(gp[edx], 0x25c258);
        gp[ecx] = flags.logic(none, 4);
        gp[eax] = flags.plus(gp[eax], offsetof(RuleResult, entries), 4);
        write(0x25c278, gp[eax], gp[ecx]);
        write(0x25c27a, gp[eax] + 4, gp[ecx]);
        write(0x25c27d, gp[eax] + 8, gp[ecx]);
        write(0x25c280, gp[eax] + 12, gp[ecx]);
        write(0x25c283, gp[eax] + 16, gp[ecx], 2);
        return_to(0x25c287, 0, 4);
    }
    void read_rule() {
        gp[eax] = read(0x2c5f80, slot(8));
        push(0x2c5f84, gp[esi]);
        gp[edx] = flags.logic(0, 4);
        gp[esi] = gp[eax];
        clear_rule(gp[esi], 0x2c5f89);
        gp[edx] = read(0x2c5fa3, gp[ecx]);
        push(0x2c5fa5, gp[eax]);
        method(0x2c5fa6, gp[edx] + 0xa4);
        gp[esi] = pop(0x2c5fac);
        return_to(0x2c5fad, 0, 8);
    }
    void select_rule() {
        push(0x2c5fb0, gp[ecx]);
        push(0x2c5fb1, gp[esi]);
        gp[esi] = read(0x2c5fb2, slot(12));
        gp[eax] = read(0x2c5fb6, gp[esi]);
        gp[edx] = flags.logic(0, 4);
        gp[eax] = flags.logic(gp[eax] & 31, 4);
        write(0x2c5fbd, slot(4), gp[edx]);
        if (!flags.zf) {
            gp[edx] = read(0x2c5fc3, gp[ecx]);
            push(0x2c5fc5, gp[edi]);
            gp[edi] = read(0x2c5fc6, slot(24));
            push(0x2c5fca, gp[edi]);
            gp[edi] = slot(12);
            push(0x2c5fcf, gp[edi]);
            push(0x2c5fd0, gp[eax]);
            method(0x2c5fd1, gp[edx] + 0xa8);
            gp[eax] = read(0x2c5fd7, slot(8));
            gp[edi] = pop(0x2c5fdb);
            write(0x2c5fdc, gp[esi], gp[eax]);
            gp[esi] = pop(0x2c5fde);
            gp[ecx] = pop(0x2c5fdf);
            return return_to(0x2c5fe0, 0, 12);
        }
        write(0x2c5fe3, gp[esi], gp[edx]);
        gp[esi] = pop(0x2c5fe5);
        gp[ecx] = pop(0x2c5fe6);
        return_to(0x2c5fe7, 0, 12);
    }
    void announce() {
        gp[eax] = read(0x13b990, game);
        const Word address = gp[eax] + 0x1128;
        const auto timer = this->template ordinary<MatchTimer>(address);
        byte(ecx, timer ? timer->enabled : read(0x13b995, address, 1));
        if (flags.logic(gp[ecx], 1)) {
            gp[ecx] = timer ? timer->remaining : read(0x13b99f, address + 4);
            if (positive(gp[ecx])) {
                byte(edx, timer ? timer->announced : read(0x13b9a9, address + 1, 1));
                gp[ecx] = flags.increment(gp[ecx], 4, true);
                flags.logic(gp[edx], 1);
                write(0x13b9b2, address + 4, gp[ecx]);
                if (flags.zf) {
                    gp[eax] = read(0x13b9ba, clock_data);
                    s.xmm[1] = scalar(read(0x13b9bf, 0x46a11c));
                    s.xmm[0] = _mm_cvtsi32_ss(s.xmm[0], fp::si(gp[ecx]));
                    s.xmm[0] = mul_ss(s.xmm[0], scalar(read(0x13b9cb, gp[eax] + 4)));
                    flags.scalar_compare(s.xmm[1], s.xmm[0], false);
                    if (!flags.cf) {
                        call(0x13b9d5, 0x18bac0);
                        gp[ecx] = read(0x13b9da, game);
                        write(0x13b9e0, gp[ecx] + 0x1129, 1, 1);
                    }
                }
            }
        }
        return_to(0x13b9e7, 0, 0);
    }
    void has_active_slot() {
        gp[ecx] = read(0x15ba10, objects);
        gp[edx] = records(0x15ba16, gp[ecx]);
        gp[eax] = flags.logic(gp[ebx] & 0xffff, 4);
        gp[eax] *= sizeof(ObjectHeader) / 4;
        gp[eax] = read(0x15ba23, gp[edx] + offsetof(ObjectHeader, object) + gp[eax] * 4);
        gp[ecx] = read(0x15ba27, gp[eax]);
        gp[edx] = read(0x15ba29, 0x4f0414);
        gp[ecx] = flags.logic(gp[ecx] & 0xffff, 4);
        gp[ecx] = flags.shift(gp[ecx], 4, 4);
        gp[eax] = read(0x15ba38, gp[ecx] + gp[edx] + 8);
        push(0x15ba3c, gp[esi]);
        push(0x15ba3d, gp[edi]);
        gp[edi] = read(0x15ba3e, gp[eax] + 0x1c8);
        gp[esi] = flags.logic(0, 4);
        if (positive(gp[edi])) {
            do {
                push(0x15ba50, gp[esi]);
                gp[eax] = gp[ebx];
                call(0x15ba53, 0xcb440);
                if (!equal(gp[eax], none)) break;
                gp[esi] = flags.increment(gp[esi], 4, false);
                flags.minus(gp[esi], gp[edi], 4);
            } while (flags.sf != flags.of);
        }
        gp[eax] = flags.logic(0, 4);
        flags.minus(gp[esi], gp[edi], 4);
        gp[edi] = pop(0x15ba66);
        byte(eax, !flags.zf);
        gp[esi] = pop(0x15ba6a);
        return_to(0x15ba6b, 0, 0);
    }

    void start_players() {
        gp[eax] = read(0x15f067, players);
        write(0x15f06c, slot(12), gp[eax]);
        gp[eax] = flags.logic(none, 4);
        push(0x15f073, gp[esi]);
        gp[esi] = slot(12);
        write(0x15f078, slot(24), gp[eax]);
        write(0x15f07c, slot(20), gp[eax]);
        call(0x15f080, 0x1a8e50);
        while (result()) {
            gp[eax] = read(0x15f090, slot(20));
            gp[ecx] = read(0x15f094, gp[ebx] + 0x1b8);
            gp[eax] = flags.logic(gp[eax] & 0xffff, 4);
            if (!flags.logic(gp[ecx], 4)) gp[ecx] = flags.logic(none, 4);
            gp[esi] = read(0x15f0a6, slot(12));
            write(0x15f0aa, gp[esi] + 0x1ac, gp[ecx], 2);
            gp[ecx] = read(0x15f0b1, gp[edi] + kind);
            gp[edx] = read(0x15f0b7, implementations + gp[ecx] * 4);
            if (flags.logic(gp[edx], 4)) {
                gp[edx] = widen16(gp[eax]);
                gp[eax] = read(0x15f0c5, gp[edi] + player_refs + gp[edx] * 4);
                if (!equal(gp[eax], none)) {
                    push(0x15f0ce, 32);
                    push(0x15f0d0, gp[eax]);
                    call(0x15f0d1, 0xb7e50);
                }
            }
            const Word address = gp[esi] + offsetof(player::Player, flags);
            write(0x15f0d6, address, flags.logic(read(0x15f0d6, address, 1) | 8, 1), 1);
            gp[esi] = slot(12);
            call(0x15f0de, 0x1a8e50);
        }
        gp[esi] = pop(0x15f0e7);
    }
    void enter_round() {
        call(0x15f02e, 0x15a560);
        call(0x15f033, 0x164ab0);
        if (flags.logic(gp[eax], 4)) {
            call(0x15f03c, 0x164ab0);
            write(0x15f041, gp[eax], 1, 1);
        }
        gp[ecx] = read(0x15f044, clock_data);
        gp[edx] = read(0x15f04a, gp[ecx] + 8);
        gp[edi] = read(0x15f04d, engine);
        push(0x15f053, gp[ebx]);
        gp[ebx] = read(0x15f054, game);
        write(0x15f05a, gp[edi] + 0x70, gp[edx]);
        if (!equal(read(0x15f05d, gp[ebx] + 12, 1), 4, 1)) start_players();
        gp[ebx] = pop(0x15f0e8);
    }
    void leave_round() {
        call(0x15efe9, 0x164ab0);
        if (flags.logic(gp[eax], 4)) {
            call(0x15eff2, 0x164ab0);
            write(0x15eff7, gp[eax], 0, 1);
        }
        gp[ecx] = read(0x15effa, game);
        if (!equal(read(0x15f000, gp[ecx] + 12, 1), 4, 1)) {
            byte(eax, read(0x15f006, pending, 1));
            if (result()) write(0x15f00f, publishing, 1, 1);
        }
        gp[edx] = read(0x15f016, clock_data);
        gp[eax] = widen16(read(0x15f01c, gp[edx] + 2, 2));
        gp[eax] *= 5;
        write(0x15f023, gp[edi] + countdown, gp[eax]);
    }
    void next_round() {
        write(0x15efc9, gp[edi] + rounds,
              flags.increment(read(0x15efc9, gp[edi] + rounds, 2), 2, false), 2);
        push(0x15efcd, 8);
        call(0x15efcf, 0xb1a10);
        gp[edx] = read(0x15efd4, clock_data);
        gp[eax] = widen16(read(0x15efda, gp[edx] + 2, 2));
        write(0x15efde, gp[edi] + countdown, gp[eax]);
    }
    void change_round() {
        gp[esp] = flags.minus(gp[esp], 16, 4);
        push(0x15efa3, gp[edi]);
        gp[edi] = read(0x15efa4, engine);
        gp[ecx] = widen16(read(0x15efaa, gp[edi] + stage, 2));
        gp[eax] = read(0x15efae, gp[edi] + requested);
        if (!equal(gp[eax], gp[ecx])) {
            // The countdown's final DEC leaves carry from the stage test.
            gp[eax] = flags.increment(gp[eax], 4, true);
            if (flags.zf) enter_round();
            else {
                gp[eax] = flags.increment(gp[eax], 4, true);
                if (flags.zf) leave_round();
                else {
                    gp[eax] = flags.increment(gp[eax], 4, true);
                    if (flags.zf) next_round();
                }
            }
            gp[eax] = read(0x15f0e9, gp[edi] + kind);
            gp[ecx] = read(0x15f0ef, implementations + gp[eax] * 4);
            gp[eax] = read(0x15f0f6, gp[edi] + requested);
            gp[edx] = read(0x15f0fc, gp[ecx]);
            push(0x15f0fe, gp[eax]);
            method(0x15f0ff, gp[edx] + 0x90);
            gp[eax] = read(0x15f105, engine);
            word(ecx, read(0x15f10a, gp[eax] + requested, 2));
            gp[edx] = read(0x15f111, gp[eax] + kind);
            write(0x15f117, gp[eax] + stage, gp[ecx], 2);
            gp[ecx] = read(0x15f11b, implementations + gp[edx] * 4);
            if (flags.logic(gp[ecx], 4)) {
                gp[eax] = read(0x15f126, gp[eax] + 0x24);
                if (!equal(gp[eax], none)) {
                    push(0x15f12e, 2);
                    push(0x15f130, gp[eax]);
                    call(0x15f131, 0xb7e50);
                }
            }
        }
        gp[edi] = pop(0x15f136);
        return_to(0x15f13a, 16, 0);
    }

    bool countdown_live(Word load, Word store) {
        gp[ecx] = read(load, gp[esi] + countdown);
        gp[ecx] = flags.increment(gp[ecx], 4, true);
        gp[eax] = gp[ecx];
        flags.logic(gp[eax], 4);
        write(store, gp[esi] + countdown, gp[ecx]);
        return greater();
    }
    void transition() {
        gp[eax] = widen16(read(0x15f488, gp[esi] + stage, 2));
        gp[eax] = flags.minus(gp[eax], 2, 4);
        if (flags.zf) {
            if (!countdown_live(0x15f4be, 0x15f4c9)) {
                flags.minus(read(0x15f4d1, gp[esi] + rounds, 2), 31, 2);
                if (flags.sf != flags.of) {
                    gp[edx] = 3;
                    call(0x15f4dd, 0x1628d0);
                    call(0x15f4e2, 0x15efa0);
                    gp[esi] = pop(0x15f4e7);
                    return return_to(0x15f4eb, 36, 0);
                }
                call(0x15f4ec, 0x15e420);
            }
        } else {
            gp[eax] = flags.increment(gp[eax], 4, true);
            if (flags.zf && !countdown_live(0x15f494, 0x15f49f)) {
                gp[edx] = 1;
                call(0x15f4ac, 0x1628d0);
                write(0x15f4b1, gp[esi], flags.logic(read(0x15f4b1, gp[esi]) | 0x20, 4));
                call(0x15f4b4, 0x15efa0);
                gp[esi] = pop(0x15f4b9);
                return return_to(0x15f4bd, 36, 0);
            }
        }
        call(0x15f4f1, 0x15efa0);
        gp[esi] = pop(0x15f4f6);
        return_to(0x15f4fa, 36, 0);
    }
    void end_match() {
        push(0x15f509, gp[ebx]);
        gp[ebx] = 1;
        push(0x15f50f, 4);
        write(0x15f511, gp[esi] + 0xc08, gp[ebx], 1);
        call(0x15f517, 0xb1a10);
        if (equal(read(0x15f51c, gp[esi] + stage, 2), gp[ebx], 2)) {
            if (equal(read(0x15f522, gp[esi] + requested), gp[ebx])) {
                // 15dd50 leaves this argument in place for the required
                // service. The latter consumes it on its own return.
                push(0x15f52a, 0);
                call(0x15f52c, 0x15dd50);
                gp[ebx] = gp[eax];
                call(0x15f533, 0x15ddc0);
                gp[esi] = read(0x15f538, engine);
                gp[eax] = read(0x15f53e, gp[esi] + requested);
                gp[ebx] = 1;
                equal(gp[eax], gp[ebx]);
            }
            if (!flags.zf) call(0x15f54d, 0x15efa0);
        }
        call(0x15f552, 0x160750);
        gp[eax] = flags.logic(none, 4);
        gp[ecx] = flags.logic(0, 4);
        for (Word i = 0; i < 5; ++i)
            write(0x15f55c + i * 4, slot(16 + i * 4), gp[eax]);
        write(0x15f570, slot(40), gp[eax], 2);
        gp[eax] = slot(8);
        write(0x15f579, slot(8), gp[ecx]);
        write(0x15f57d, slot(12), 0x13);
        write(0x15f585, slot(36), gp[ecx]);
        call(0x15f589, 0x1a87a0);
        byte(eax, read(0x15f58e, pending, 1));
        if (result()) {
            byte(eax, read(0x15f597, 0x51dfb1, 1));
            if (!result()) {
                call(0x15f5a0, 0x164ab0);
                if (flags.logic(gp[eax], 4)) {
                    call(0x15f5a9, 0x164ab0);
                    write(0x15f5ae, gp[eax], 0, 1);
                }
                write(0x15f5b1, publishing, 0, 1);
                call(0x15f5b8, 0x15f140);
                call(0x15f5bd, 0x19ae30);
                write(0x15f5c2, publishing, gp[ebx], 1);
                call(0x15f5c8, 0x19acb0);
            }
        }
        gp[ebx] = pop(0x15f5cd);
    }
    void round_tick() {
        gp[esp] = flags.minus(gp[esp], 36, 4);
        push(0x15f453, gp[esi]);
        gp[esi] = read(0x15f454, engine);
        gp[eax] = read(0x15f45a, gp[esi] + kind);
        gp[ecx] = read(0x15f460, implementations + gp[eax] * 4);
        if (flags.logic(gp[ecx], 4)) {
            gp[eax] = read(0x15f46f, game);
            if (!equal(read(0x15f474, gp[eax] + 12, 1), 4, 1)) {
                byte(ecx, read(0x15f47e, gp[eax] + 0x1128, 1));
                if (!flags.logic(gp[ecx], 1)) return transition();
                byte(eax, read(0x15f4fb, gp[esi] + 0xc08, 1));
                if (!result()) end_match();
            }
        }
        gp[esi] = pop(0x15f5ce);
        return_to(0x15f5d2, 36, 0);
    }

    Word root_object() {
        gp[ebp] = flags.logic(none, 4);
        if (!equal(gp[eax], none)) {
            gp[ecx] = records(0xce957, gp[edx]);
            do {
                gp[ebp] = gp[eax];
                gp[eax] = flags.logic(gp[eax] & 0xffff, 4);
                gp[eax] *= sizeof(ObjectHeader) / 4;
                gp[eax] = read(0xce96a, gp[ecx] + offsetof(ObjectHeader, object) + gp[eax] * 4);
                gp[eax] = read(0xce96e, gp[eax] + 0x14);
            } while (!equal(gp[eax], none));
        }
        gp[edx] = records(0xce976, gp[edx]);
        gp[eax] = flags.logic(gp[ebp] & 0xffff, 4);
        gp[ecx] = gp[eax] * (sizeof(ObjectHeader) / 4);
        return gp[edx] + gp[ecx] * 4;
    }
    bool queryable() {
        gp[eax] = root_object();
        const auto header = this->template ordinary<ObjectHeader>(gp[eax]);
        gp[ecx] = header ? header->object : read(0xce986, gp[eax] + offsetof(ObjectHeader, object));
        byte(ebx, flags.logic(0, 1));
        if (equal(read(0xce98b, gp[eax] + 4, 2), none, 2)) return false;
        // Reacquire after the ordered +4 adapter read.
        byte(eax, read(0xce996, gp[eax] + offsetof(ObjectHeader, flags), 1));
        if (!flags.logic(gp[eax] & 1, 1) || !flags.logic(gp[eax] & 0x40, 1)) return false;
        byte(eax, read(0xce9a9, gp[ecx] + 0xc0, 1));
        byte(eax, flags.right(gp[eax] & 255, 6, 1, false));
        if (!flags.logic(gp[eax] & 1, 1)) return false;
        gp[eax] = read(0xce9ba, gp[ecx] + 0xb4);
        return !equal(gp[eax], none);
    }
    void query_position() {
        gp[edx] = read(0xcea0f, gp[esi] + 0x70);
        gp[eax] = read(0xcea12, gp[edx] + gp[edi] + 0x40);
        gp[ecx] = read(0xcea16, slot(32));
        gp[eax] = read(0xcea1a, gp[eax] + 0x3c);
        auto &x = s.xmm;
        if (const auto p = this->template ordinary<Position>(gp[eax] + 0x70)) {
            x[0] = scalar(p->z);
            x[1] = scalar(p->y);
            x[2] = scalar(p->x);
        } else {
            x[0] = scalar(read(0xcea1d, gp[eax] + 0x78));
            x[1] = scalar(read(0xcea22, gp[eax] + 0x74));
            x[2] = scalar(read(0xcea27, gp[eax] + 0x70));
        }
        push(0xcea2c, gp[ecx]);
        push(0xcea2d, gp[ebp]);
        gp[eax] = flags.plus(gp[eax], 0x70, 4);
        gp[edx] = slot(24);
        push(0xcea35, gp[edx]);
        push(0xcea36, 0x14800005);
        write(0xcea3b, slot(32), bits(x[2]));
        write(0xcea41, slot(36), bits(x[1]));
        write(0xcea47, slot(40), bits(x[0]));
        call(0xcea4d, 0x16bda0);
        if (result()) byte(ebx, 1);
    }
    void object_query() {
        gp[eax] = read(0xce940, slot(4));
        gp[edx] = read(0xce944, objects);
        gp[esp] = flags.minus(gp[esp], 12, 4);
        push(0xce94d, gp[ebx]);
        push(0xce94e, gp[ebp]);
        if (queryable()) {
            gp[ecx] = read(0xce9c9, 0x52be5c);
            gp[edx] = records(0xce9cf, gp[ecx]);
            push(0xce9d2, gp[esi]);
            gp[eax] = flags.logic(gp[eax] & 0xffff, 4);
            gp[esi] = flags.shift(gp[eax] * 5, 5, 4);
            gp[esi] = flags.plus(gp[esi], gp[edx], 4);
            gp[ecx] = gp[esi];
            call(0xce9e2, 0xb87d0);
            gp[eax] = widen16(gp[eax]);
            if (!equal(gp[eax], none)) {
                gp[edx] = read(0xce9ef, gp[esi] + 0x70);
                push(0xce9f2, gp[edi]);
                gp[edi] = flags.shift(gp[eax] * 3, 5, 4);
                gp[ecx] = read(0xce9f9, gp[edx] + 0x40 + gp[edi]);
                byte(edx, read(0xce9fd, gp[ecx] + 0x40, 1));
                if (!flags.logic(gp[edx], 1)) {
                    gp[ecx] = gp[esi];
                    call(0xcea06, 0x1d8eb0);
                    if (!result()) query_position();
                }
                gp[edi] = pop(0xcea58);
            }
            gp[esi] = pop(0xcea59);
        }
        gp[ebp] = pop(0xcea5a);
        byte(eax, gp[ebx]);
        gp[ebx] = pop(0xcea5d);
        return_to(0xcea61, 12, 4);
    }

    void paired_award() {
        // The 21st index updates its paired entry before reading its own
        // definition. The nested call is through the real recursive route.
        gp[ecx] = read(0x1f1071, 0x51df94);
        gp[eax] = flags.logic(0, 4);
        if (flags.logic(gp[ecx], 4)) {
            flags.minus(read(0x1f107d, gp[ecx] + 0x420), 22, 4);
            if (greater()) {
                gp[eax] = read(0x1f1086, gp[ecx] + 0x424);
                gp[eax] = flags.plus(gp[eax], 0x1b8, 4);
            }
        }
        gp[ecx] = gp[edx] + 0x58;
        push(0x1f1094, gp[ecx]);
        push(0x1f1095, gp[eax]);
        push(0x1f1096, gp[edx]);
        push(0x1f1097, 22);
        call(0x1f1099, 0x1f1030);
    }
    void finish_award() {
        write(0x1f10e7, gp[ecx], 5, 2);
        write(0x1f10ec, gp[ecx] + 2, 0, 2);
        if (const auto mask = this->template ordinary<Masks>(gp[edi])) {
            gp[edx] = mask->low;
            gp[ecx] = mask->high;
        } else {
            gp[edx] = read(0x1f10f2, gp[edi]);
            gp[ecx] = read(0x1f10f4, gp[edi] + 4);
        }
        gp[edx] = flags.logic(gp[edx] | gp[ebp], 4);
        gp[ecx] = flags.logic(gp[ecx] | gp[ebp], 4);
        write(0x1f10fb, gp[edi], gp[edx]);
        write(0x1f10fd, gp[edi] + 4, gp[ecx]);
        gp[edi] = pop(0x1f1100);
        gp[esi] = pop(0x1f1101);
        gp[ebp] = pop(0x1f1102);
        byte(eax, 1);
        gp[ebx] = pop(0x1f1105);
        return_to(0x1f1106, 0, 16);
    }
    void advance_award() {
        gp[esi] = read(0x1f1109, clock_data);
        write(0x1f110f, gp[ecx], 4, 2);
        word(esi, read(0x1f1114, gp[esi] + 2, 2));
        word(esi, flags.product(gp[esi] & 0xffff, read(0x1f1118, gp[edx] + 10, 2)));
        write(0x1f111d, gp[ecx] + 2, gp[esi], 2);
        gp[ecx] = gp[ebx];
        gp[edx] = gp[edi];
        call(0x1f1125, 0x1eecb0);
        gp[edi] = pop(0x1f112a);
        gp[esi] = pop(0x1f112b);
        gp[ebp] = pop(0x1f112c);
        byte(eax, flags.logic(0, 1));
        gp[ebx] = pop(0x1f112f);
        return_to(0x1f1130, 0, 16);
    }
    void update_award() {
        gp[edx] = read(0x1f1030, slot(8));
        push(0x1f1034, gp[ebx]);
        gp[ebx] = read(0x1f1035, slot(8));
        push(0x1f1039, gp[ebp]);
        push(0x1f103a, gp[esi]);
        gp[esi] = read(0x1f103b, gp[edx] + 0x174);
        gp[ecx] = gp[ebx];
        gp[ebp] = flags.shift(1, gp[ecx] & 255, 4);
        gp[ecx] = read(0x1f104a, gp[edx] + 0x170);
        push(0x1f1050, gp[edi]);
        gp[edi] = gp[edx] + 0x170;
        gp[esi] = gp[esi] & gp[ebp] ? 2 : 0;
        gp[eax] = gp[ecx] & gp[ebp] ? 1 : 0;
        gp[esi] = flags.plus(gp[esi], gp[eax], 4);
        if (equal(gp[ebx], 21)) paired_award();
        gp[edx] = read(0x1f109e, slot(28));
        if (!flags.logic(gp[edx], 4)) {
            gp[eax] = read(0x1f10a6, slot(32));
            gp[edx] = read(0x1f10aa, clock_data);
            write(0x1f10b0, gp[eax], 4, 2);
            word(ecx, read(0x1f10b5, gp[edx] + 2, 2));
            word(ecx, flags.product(gp[ecx] & 0xffff, 5));
            gp[edi] = pop(0x1f10bd);
            gp[esi] = pop(0x1f10be);
            gp[ebp] = pop(0x1f10bf);
            write(0x1f10c0, gp[eax] + 2, gp[ecx], 2);
            byte(eax, flags.logic(0, 1));
            gp[ebx] = pop(0x1f10c6);
            return return_to(0x1f10c7, 0, 16);
        }
        word(ecx, read(0x1f10ca, gp[edx] + 6, 2));
        if (flags.logic(gp[ecx], 2)) {
            flags.minus(gp[ecx], 3, 2);
            if (flags.cf || flags.zf) {
                gp[ecx] &= 0xffff;
                gp[eax] = gp[esi] + 1;
                flags.minus(gp[eax], gp[ecx], 4);
                gp[ecx] = read(0x1f10e1, slot(32));
                if (flags.sf != flags.of) return advance_award();
                return finish_award();
            }
        }
        gp[eax] = read(0x1f1133, slot(32));
        gp[ecx] = read(0x1f1137, clock_data);
        write(0x1f113d, gp[eax], 4, 2);
        word(ecx, read(0x1f1142, gp[ecx] + 2, 2));
        word(ecx, flags.product(gp[ecx] & 0xffff, read(0x1f1146, gp[edx] + 10, 2)));
        gp[edi] = pop(0x1f114b);
        gp[esi] = pop(0x1f114c);
        gp[ebp] = pop(0x1f114d);
        write(0x1f114e, gp[eax] + 2, gp[ecx], 2);
        byte(eax, flags.logic(0, 1));
        gp[ebx] = pop(0x1f1154);
        return_to(0x1f1155, 0, 16);
    }
    void execute() {
        static_assert(last(entry) != 0);
        if constexpr (entry == 0x25bc40) {
            gp[eax] = read(0x25bc40, slot(4));
            return_to(0x25bc44, 0, 12);
        }
        if constexpr (entry == 0x25bc50) {
            s.fp.push(fp::ext(fp::f(read(0x25bc50, 0x46a0d0))));
            return_to(0x25bc56, 0, 4);
        }
        if constexpr (entry == 0x25bd70) {
            gp[eax] = read(0x25bd70, slot(8));
            write(0x25bd74, gp[eax], 1, 1);
            gp[eax] = flags.logic(none, 4);
            return_to(0x25bd7a, 0, 8);
        }
        if constexpr (entry == 0x31d520) {
            gp[eax] = 2;
            return_to(0x31d525, 0, 0);
        }
        if constexpr (entry == 0x25c250) default_rule();
        if constexpr (entry == 0x2c5f80) read_rule();
        if constexpr (entry == 0x2c5fb0) select_rule();
        if constexpr (entry == 0x13b990) announce();
        if constexpr (entry == 0x15ba10) has_active_slot();
        if constexpr (entry == 0x15efa0) change_round();
        if constexpr (entry == 0x15f450) round_tick();
        if constexpr (entry == 0xce940) object_query();
        if constexpr (entry == 0x1f1030) update_award();
    }
};

template<Word entry, class State, class Services>
Word run(State &s, Services routes) {
    Word *cursor;
    if (reference() || !player::admissible(s, cursor, entry, last(entry))) return none;
    try {
        Rules<entry, State, Services>{s, cursor, nullptr, routes}.execute();
        return 0;
    } catch (player::Resume resume) {
        return resume.pc;
    }
}
} // namespace halo2::native_frame_multiplayer_rules
