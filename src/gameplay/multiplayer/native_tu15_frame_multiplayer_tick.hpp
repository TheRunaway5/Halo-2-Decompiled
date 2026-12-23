#pragma once

#include "physics/runtime/native_tu15_frame_player_walk.hpp"
#include "physics/runtime/physics_contact_runtime_internal.hpp"
#include "physics/runtime/native_tu15_frame_player_boundary.hpp"

namespace halo2::native_frame_multiplayer_tick {
namespace player = native_frame_player;
using enum native_object_tick_detail::boundary::Register;
using player::Word;
using player::Player;
using player::DataArray;
using player::add_ss;
using player::mul_ss;
using player::sub_ss;
using player::bits;
using player::scalar;
using player::clock_data;
using player::game;
using player::players;
using player::none;
using player::widen16;
using player::widen8;
namespace fp = physics_step_detail;

inline constexpr Word engine = 0x4f63b8, engine_types = 0x56dfa0, local_players = 0x4f54f0;
inline constexpr Word active_engine = 0xc14, player_handles = 0x2c;
inline constexpr Word scoreboard = 0x4f63c0, scoreboard_age = 0x4f63c4, scoreboard_axis = 0x4f63c8;
inline constexpr Word unit = offsetof(Player, unit), local = offsetof(Player, local);

// These records are copied only for uninterrupted, ordinary reads. In
// particular each player's screen fade may call a service and replace the
// local table, and each queue shift must publish its first word separately.
struct LocalTable { Word handle[4]; };
struct QueueItem { Word source, playback; std::uint8_t started, pad; std::int16_t delay; };
struct Clock { std::uint16_t pad, rate; Word unused, time; };
struct Status {
    std::uint8_t flags;
    std::byte unused[15];
    std::int16_t pending, timeout;
    std::int8_t current;
    std::uint8_t duration, next, reserved;
};
static_assert(sizeof(LocalTable) == 16 && sizeof(QueueItem) == 12 && offsetof(QueueItem, delay) == 10);
static_assert(offsetof(Clock, rate) == 2 && offsetof(Clock, time) == 8);
static_assert(sizeof(Status) == 24 && offsetof(Status, pending) == 16 && offsetof(Status, current) == 20);

inline bool enabled(const char *key) {
    const char *value = std::getenv(key);
    return value && *value;
}
template<Word entry> bool reference() {
    static const bool use_original = enabled("HALO2_REFERENCE_FRAME_MULTIPLAYER_TICK") ||
        ((entry == 0x15ed59 || entry == 0x15ef91) && enabled("HALO2_REFERENCE_STOCK_MULTIPLAYER_TICK")) ||
        (entry == 0x15e6bc && enabled("HALO2_REFERENCE_PLAYER_LIFETIME"));
    return use_original;
}
inline constexpr Word last(Word entry) {
    switch (entry) {
    case 0x15ed59: case 0x15ef91: return 0x15ef94;
    case 0x15e6bc: return 0x15e860;
    case 0x15ea50: return 0x15eb95;
    case 0x1649b0: return 0x164aaa;
    case 0x15e440: return 0x15e4ab;
    case 0x1654b0: return 0x165584;
    case 0x161720: return 0x161797;
    case 0x15dc90: return 0x15dd0a;
    case 0x2489f0: return 0x248a69;
    case 0x2482f0: return 0x24838c;
    default: return 0;
    }
}
inline __m128 divide(__m128 a, __m128 b) {
    return _mm_move_ss(a, scalar(player::sse::divide(bits(a), bits(b))));
}

template<Word entry, class State, class Services, class Spill>
struct Tick : player::Frame<State, Services, entry, last(entry)> {
    using Base = player::Frame<State, Services, entry, last(entry)>;
    using Base::s;
    using Base::cursor;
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
    using Base::return_to;
    Spill spill;
    Tick(State &state, Word *position, Services routes, Spill single)
        : Base(state, position, nullptr, routes), spill(single) {}

    void method(Word site, Word target, Word next) {
        // Both virtual calls have non-five-byte instruction lengths.
        push(site, next);
        this->services(s, target, site);
        if (!player::admissible(s, cursor, entry, last(entry))) throw player::Resume{next};
    }
    Word rate(Word pc, Word address) { return widen16(read(pc, address + offsetof(Clock, rate), 2)); }
    Word time(Word pc, Word address) { return read(pc, address + offsetof(Clock, time)); }
    Word player_base(Word pc, Word table) {
        const Word address = table + offsetof(DataArray, data);
        if (const auto base = this->template ordinary<Word>(address)) return *base;
        return read(pc, address);
    }
    void rounded(Word store_pc, Word load_pc, Word integer_pc, Word from, Word to, __m128 value) {
        write(store_pc, slot(from), bits(value));
        s.fp.push(fp::ext(fp::f(read(load_pc, slot(from)))));
        this->integer(integer_pc, to);
    }
    void convert(unsigned lane, Word value) {
        s.xmm[lane] = _mm_cvtsi32_ss(s.xmm[lane], fp::si(value));
    }
    // SETLE, DEC and AND leave a clamped value and a visible scratch mask.
    void clamp(unsigned value, unsigned mask, Word floor = 0) {
        gp[mask] = flags.logic(0, 4);
        if (floor == 0) flags.logic(gp[value], 4);
        else flags.minus(gp[value], floor, 4);
        byte(mask, !greater());
        gp[mask] = flags.increment(gp[mask], 4, true);
        gp[value] = flags.logic(gp[value] & gp[mask], 4);
    }

    Word fade_value() const { return gp[ebx] + 0xe4 + gp[ebp] * 4; }
    void fade_in(Word frequency, Word pc) {
        auto &x = s.xmm;
        convert(1, frequency);
        x[0] = divide(x[2], x[1]);
        x[0] = add_ss(x[0], scalar(read(pc, fade_value())));
        if (!above(x[2], x[0])) x[0] = x[2];
    }
    bool fade_out() {
        auto &x = s.xmm;
        gp[ecx] = read(0x15eef3, clock_data);
        if (const auto clock = this->template ordinary<Clock>(gp[ecx])) {
            gp[eax] = clock->time;
            gp[ecx] = widen16(clock->rate);
        } else {
            gp[eax] = time(0x15eef9, gp[ecx]);
            gp[ecx] = rate(0x15eefc, gp[ecx]);
        }
        convert(0, gp[ecx]);
        x[0] = mul_ss(x[0], x[4]);
        rounded(0x15ef08, 0x15ef0e, 0x15ef12, 20, 24, x[0]);
        flags.minus(gp[eax], read(0x15ef16, slot(24)), 4);
        if (!greater()) return false;
        gp[edx] = read(0x15ef1c, clock_data);
        gp[eax] = rate(0x15ef22, gp[edx]);
        convert(0, gp[eax]);
        x[1] = divide(x[3], x[0]);
        x[0] = scalar(read(0x15ef31, fade_value()));
        x[0] = sub_ss(x[0], x[1]);
        x[1] = _mm_setzero_ps();
        if (above(x[1], x[0])) x[0] = x[1];
        return true;
    }
    bool update_fade() {
        if (equal(gp[ebp], none)) return false;
        gp[ecx] = read(0x15edec, local_players);
        gp[esi] = read(0x15edf2, gp[ecx] + 12 + gp[ebp] * 4);
        if (equal(gp[esi], none)) return false;
        gp[edx] = read(0x15edff, players);
        gp[eax] = player_base(0x15ee05, gp[edx]);
        gp[edx] = widen16(read(0x15ee08, gp[ebx] + 0xfa, 2));
        gp[edi] = flags.logic(gp[esi] & 0xffff, 4);
        gp[edi] = flags.product(gp[edi], sizeof(Player));
        gp[edi] = flags.plus(gp[edi], gp[eax], 4);
        gp[eax] = read(0x15ee1f, clock_data);
        gp[eax] = rate(0x15ee24, gp[eax]);
        gp[ecx] = gp[eax] * 4;
        flags.minus(gp[edx], gp[ecx], 4);
        if (greater()) {
            fade_in(gp[eax], 0x15ee3e);
            return true;
        }
        gp[ecx] = read(0x15ee58, gp[edi] + unit);
        gp[eax] = flags.logic(none, 4);
        if (equal(gp[ecx], gp[eax])) {
            gp[ecx] = read(0x15ee62, gp[edi] + 0x170);
            if (!positive(gp[ecx])) {
                call(0x15ee6c, 0x15b470);
                if (result()) {
                    gp[eax] = read(0x15ee75, clock_data);
                    gp[ecx] = rate(0x15ee7a, gp[eax]);
                    fade_in(gp[ecx], 0x15ee89);
                    return true;
                }
                gp[eax] = flags.logic(none, 4);
            }
        }
        gp[ecx] = gp[ebp];
        gp[edx] = flags.shift(1, gp[ecx] & 255, 4);
        if (!flags.logic(read(0x15eeaf, gp[ebx] + 0xf4, 1) & gp[edx], 1) &&
            !equal(read(0x15eeb7, gp[edi] + unit), gp[eax])) return fade_out();
        if (!equal(read(0x15eebc, gp[edi] + unit), gp[eax])) return false;
        call(0x15eec5, 0x15b470);
        if (result()) return false;
        gp[esi] = read(0x15eed2, clock_data);
        gp[ecx] = read(0x15eed8, gp[ebx] + 0x70);
        gp[eax] = time(0x15eedb, gp[esi]);
        gp[edx] = rate(0x15eede, gp[esi]);
        gp[eax] = flags.minus(gp[eax], gp[ecx], 4);
        gp[ecx] = flags.increment(flags.sf, 4, true);
        gp[eax] = flags.logic(gp[eax] & gp[ecx], 4);
        flags.minus(gp[eax], gp[edx], 4);
        return greater() && fade_out();
    }
    void find_local(unsigned dest, Word pc) {
        const auto table = gp[eax] < 4 ? this->template ordinary<LocalTable>(gp[ecx]) : std::nullopt;
        unsigned i = 0;
        do {
            const Word handle = table ? table->handle[i++] : read(pc, gp[ecx]);
            if (!equal(handle, none)) {
                gp[dest] = gp[eax];
                return;
            }
            gp[eax] = flags.increment(gp[eax], 4, false);
            gp[ecx] = flags.plus(gp[ecx], 4, 4);
            flags.minus(gp[eax], 4, 4);
        } while (flags.sf != flags.of);
    }
    void fade() {
        // Enter only after the stock tick has published its fade observer.
        gp[ebx] = read(0x15ed59, engine);
        gp[edx] = read(0x15ed5f, gp[ebx] + active_engine);
        gp[eax] = read(0x15ed65, engine_types + gp[edx] * 4);
        bool reset = false;
        if (flags.logic(gp[eax], 4) && equal(read(0x15ed70, gp[ebx] + 0x6c, 2), gp[ebp], 2)) {
            gp[eax] = read(0x15ed76, game);
            reset = equal(read(0x15ed7b, gp[eax] + 12, 1), 4, 1) ||
                    equal(read(0x15ed81, gp[ebx] + 0xc04), gp[ebp]);
        }
        if (reset) write(0x15ed89, gp[ebx] + 0xfa, 0, 2);
        else write(0x15ed94, gp[ebx] + 0xfa,
                   flags.increment(read(0x15ed94, gp[ebx] + 0xfa, 2), 2, false), 2);
        gp[ecx] = read(0x15ed9b, local_players);
        gp[ebp] = flags.logic(none, 4);
        gp[eax] = flags.logic(0, 4);
        gp[ecx] = flags.plus(gp[ecx], 12, 4);
        find_local(ebp, 0x15edb0);
        if (!equal(gp[ebp], none)) {
            s.xmm[2] = scalar(read(0x15edcb, 0x46a0d0));
            s.xmm[4] = scalar(read(0x15edd3, 0x449fd4));
            s.xmm[3] = scalar(read(0x15eddb, 0x46a0e4));
            do {
                if (update_fade()) write(0x15ef49, fade_value(), bits(s.xmm[0]));
                gp[edx] = flags.logic(none, 4);
                gp[eax] = equal(gp[ebp], none) ? flags.logic(0, 4) : gp[ebp] + 1;
                flags.minus(gp[eax], 4, 4);
                if (flags.sf != flags.of) {
                    gp[ecx] = read(0x15ef66, local_players);
                    gp[ecx] += 12 + gp[eax] * 4;
                    find_local(edx, 0x15ef70);
                }
                flags.minus(gp[edx], none, 4);
                gp[ebp] = gp[edx];
            } while (!flags.zf);
        }
        gp[edi] = pop(0x15ef8d);
        gp[esi] = pop(0x15ef8e);
        gp[ebp] = pop(0x15ef8f);
        gp[ebx] = pop(0x15ef90);
        return_to(0x15ef94, 28, 0);
    }

    bool scoreboard_request() {
        gp[eax] = widen16(gp[eax]);
        gp[ecx] = read(0x15e6d4, 0x4f2a9c + gp[eax] * 4);
        gp[edi] = flags.logic(0, 4);
        if (flags.logic(gp[ecx], 4)) {
            byte(ecx, read(0x15e6e1, 0x4f2a89, 1));
            gp[edi] = flags.logic(gp[ecx], 1) ? 0x4f2bdc : 0x4f2aac + gp[eax] * 72;
        }
        flags.logic(gp[edi], 4);
        gp[edx] = read(0x15e6fe, clock_data);
        gp[ebx] = rate(0x15e704, gp[edx]);
        gp[ebp] = gp[ebx] * 3;
        if (!flags.zf) {
            byte(eax, read(0x15e70d, gp[edi] + 0x1d, 1));
            flags.logic(gp[eax], 1);
            write(0x15e712, slot(19), 1, 1);
        }
        if (flags.zf) write(0x15e719, slot(19), 0, 1);
        call(0x15e71e, 0x15dd10);
        if (result()) byte(eax, flags.logic(0, 1));
        else {
            gp[eax] = read(0x15e727, scoreboard_age, 1);
            gp[eax] = flags.increment(gp[eax], 4, false);
            flags.minus(gp[eax], gp[ebx], 4);
            if (greater()) byte(eax, gp[ebx]);
        }
        byte(ecx, read(0x15e739, slot(19), 1));
        flags.logic(gp[ecx], 1);
        write(0x15e73f, scoreboard_age, gp[eax], 1);
        if (!flags.zf) return true;
        gp[eax] &= 255;
        if (equal(gp[eax], gp[ebx])) return true;
        if (!equal(read(0x15e74d, gp[esi] + unit), none)) return false;
        flags.minus(read(0x15e757, gp[esi] + 0x170), 1, 4);
        if (greater()) return false;
        word(ebx, read(0x15e764, gp[esi] + offsetof(Player, flags), 2));
        if (flags.logic((gp[ebx] >> 8) & 0x40, 1)) return false;
        gp[ecx] = read(0x15e771, slot(28));
        call(0x15e775, 0x160570);
        if (result()) return false;
        gp[ecx] = read(0x15e782, clock_data);
        flags.minus(time(0x15e788, gp[ecx]), gp[ebp], 4);
        return greater() && flags.logic(gp[ebx] & 1, 1);
    }
    bool scoreboard_visible() {
        if (!scoreboard_request()) return false;
        gp[eax] = read(0x15e79a, slot(28));
        gp[edx] = slot(28);
        push(0x15e7a2, gp[edx]);
        call(0x15e7a3, 0x1656d0);
        return !result();
    }
    void update_scoreboard() {
        // The first fade-in store overwrites the caller's player argument
        // with the single-precision duration before its x87 conversion.
        auto &x = s.xmm;
        if (!equal(read(0x15e6bc, gp[esi] + local, 2), gp[ebx], 2)) {
            gp[eax] = read(0x15e6c6, gp[esi] + 0x24);
            if (!equal(gp[eax], gp[ebx])) {
                if (scoreboard_visible()) {
                    gp[ebx] = read(0x15e7b0, clock_data);
                    gp[eax] = rate(0x15e7b6, gp[ebx]);
                    convert(0, gp[eax]);
                    x[0] = mul_ss(x[0], scalar(read(0x15e7be, 0x46a130)));
                    rounded(0x15e7c6, 0x15e7cc, 0x15e7d0, 28, 20, x[0]);
                    gp[eax] = widen16(read(0x15e7d4, gp[esi] + local, 2));
                    gp[ecx] = read(0x15e7d8, scoreboard + gp[eax], 1);
                    gp[edx] = read(0x15e7df, slot(20));
                    gp[ecx] = flags.increment(gp[ecx], 4, false);
                    flags.minus(gp[ecx], gp[edx], 4);
                    if (greater()) gp[ecx] = gp[edx];
                    flags.logic(gp[edi], 4);
                    write(0x15e7eb, scoreboard + gp[eax], gp[ecx], 1);
                    if (!flags.zf) return scroll();
                } else {
                    gp[ecx] = widen16(read(0x15e83d, gp[esi] + local, 2));
                    gp[edx] = read(0x15e841, scoreboard + gp[ecx], 1);
                    gp[edx] = flags.increment(gp[edx], 4, true);
                    gp[eax] = flags.logic(0, 4);
                    byte(eax, !positive(gp[edx]));
                    gp[eax] = flags.increment(gp[eax], 4, true);
                    gp[eax] = flags.logic(gp[eax] & gp[edx], 4);
                    write(0x15e853, scoreboard + gp[ecx], gp[eax], 1);
                }
            }
        }
        gp[edi] = pop(0x15e859);
        gp[esi] = pop(0x15e85a);
        gp[ebp] = pop(0x15e85b);
        gp[ebx] = pop(0x15e85c);
        return_to(0x15e860, 8, 4);
    }
    void scroll() {
        auto &x = s.xmm;
        gp[ecx] = widen16(read(0x15e7f3, gp[edi] + 0x46, 2));
        gp[edx] = rate(0x15e7f7, gp[ebx]);
        gp[eax] = widen16(read(0x15e7fb, gp[esi] + local, 2));
        x[2] = scalar(read(0x15e7ff, 0x46a81c));
        gp[edi] = pop(0x15e807);
        gp[ecx] = flags.minus(0, gp[ecx], 4);
        gp[esi] = pop(0x15e80a);
        convert(0, gp[ecx]);
        x[0] = mul_ss(x[0], scalar(read(0x15e80f, 0x445b20)));
        convert(1, gp[edx]);
        x[2] = divide(x[2], x[1]);
        x[0] = mul_ss(x[0], x[2]);
        x[0] = add_ss(x[0], scalar(read(0x15e823, scoreboard_axis + gp[eax] * 4)));
        gp[ebp] = pop(0x15e82c);
        write(0x15e82d, scoreboard_axis + gp[eax] * 4, bits(x[0]));
        gp[ebx] = pop(0x15e836);
        return_to(0x15e83a, 8, 4);
    }

    void mark_changed() {
        gp[edx] = read(0x15eb1e, gp[ebp] + active_engine);
        gp[eax] = read(0x15eb24, engine_types + gp[edx] * 4);
        if (!flags.logic(gp[eax], 4)) return;
        gp[eax] = widen16(gp[esi]);
        gp[ecx] = read(0x15eb32, gp[ebp] + player_handles + gp[eax] * 4);
        if (equal(gp[ecx], none)) return;
        gp[edx] = read(0x15eb3b, 0x4dc04c);
        gp[eax] = read(0x15eb41, gp[edx] + 8);
        if (!equal(gp[eax], 4) && !equal(gp[eax], 5)) return;
        if (equal(gp[eax], 3) || equal(gp[eax], 5)) return;
        gp[eax] = read(0x15eb58, gp[edx] + 4);
        gp[edx] = read(0x15eb5b, gp[eax] + 0x20a4);
        gp[eax] = flags.plus(gp[eax], 0x2098, 4);
        gp[ecx] = flags.logic(gp[ecx] & 0x3ff, 4);
        if (flags.logic(read(0x15eb6c, gp[edx] + 0x44 + gp[ecx] * 8, 1) & 4, 1)) {
            gp[ecx] *= 9;
            gp[eax] += 20 + gp[ecx] * 4;
            write(0x15eb7a, gp[eax] + 12, flags.logic(read(0x15eb7a, gp[eax] + 12) | 2, 4));
        }
    }
    void update_scale() {
        auto &x = s.xmm;
        gp[ecx] = read(0x15ea81, gp[ebp] + active_engine);
        gp[edi] = read(0x15ea87, slot(20));
        gp[ecx] = read(0x15ea8b, engine_types + gp[ecx] * 4);
        flags.logic(gp[ecx], 4);
        x[2] = scalar(read(0x15ea94, gp[edi] + 0x19c));
        x[1] = scalar(read(0x15ea9c, 0x46a0d0));
        gp[esi] = read(0x15eaa4, slot(28));
        write(0x15eaa8, slot(16), bits(x[2]));
        if (!flags.zf) {
            gp[edx] = read(0x15eab0, gp[ecx]);
            push(0x15eab2, gp[esi]);
            method(0x15eab3, read(0x15eab3, gp[edx] + 0x4c), 0x15eab6);
            if (cursor) *cursor = 0x15eab6;
            write(0x15eab6, slot(12), spill(s.fp.st(0), s.fp.status));
            s.fp.pop();
            x[1] = scalar(read(0x15eaba, slot(12)));
            gp[ebp] = read(0x15eac0, engine);
            x[2] = scalar(read(0x15eac6, slot(16)));
        }
        // UCOMISS / LAHF / TEST AH,44h distinguishes equal and unordered.
        flags.scalar_compare(x[2], x[1], true);
        s.set(eax, flags.bits() | 2, 1, 8);
        flags.logic((gp[eax] >> 8) & 0x44, 1);
        if (!flags.pf) return;
        gp[esi] = flags.logic(gp[esi] & 0xffff, 4);
        if (above(x[2], x[1])) x[0] = x[1];
        else {
            gp[eax] = read(0x15eae4, clock_data);
            gp[ecx] = rate(0x15eae9, gp[eax]);
            x[0] = scalar(read(0x15eaed, 0x44a8a0));
            convert(3, gp[ecx]);
            x[0] = divide(x[0], x[3]);
            x[0] = add_ss(x[0], x[2]);
            x[2] = _mm_setzero_ps();
            if (above(x[2], x[0])) x[0] = x[2];
            else if (above(x[0], x[1])) x[0] = x[1];
        }
        write(0x15eb16, gp[edi] + 0x19c, bits(x[0]));
        mark_changed();
    }
    void scale_players() {
        gp[esp] = flags.minus(gp[esp], 24, 4);
        gp[eax] = read(0x15ea53, players);
        write(0x15ea58, slot(12), gp[eax]);
        gp[eax] = flags.logic(none, 4);
        push(0x15ea5f, gp[esi]);
        gp[esi] = slot(12);
        write(0x15ea64, slot(24), gp[eax]);
        write(0x15ea68, slot(20), gp[eax]);
        if (!native_frame_player_walk::advance(*this, 0x15ea6c, 0x1a8f10))
            call(0x15ea6c, 0x1a8f10);
        if (result()) {
            push(0x15ea79, gp[ebp]);
            gp[ebp] = read(0x15ea7a, engine);
            push(0x15ea80, gp[edi]);
            do {
                update_scale();
                gp[esi] = slot(20);
                if (!native_frame_player_walk::advance(*this, 0x15eb82, 0x1a8f10))
                    call(0x15eb82, 0x1a8f10);
            } while (result());
            gp[edi] = pop(0x15eb8f);
            gp[ebp] = pop(0x15eb90);
        }
        gp[esi] = pop(0x15eb91);
        return_to(0x15eb95, 24, 0);
    }

    void update_local_target() {
        auto &x = s.xmm;
        gp[esp] = flags.minus(gp[esp], 12, 4);
        gp[ecx] = read(0x1649b3, players);
        x[0] = scalar(read(0x1649b9, 0x46a26c));
        gp[eax] = flags.logic(gp[eax] & 0xffff, 4);
        gp[eax] = flags.product(gp[eax], sizeof(Player));
        push(0x1649cc, gp[esi]);
        gp[esi] = player_base(0x1649cd, gp[ecx]);
        gp[ecx] = read(0x1649d0, clock_data);
        gp[edx] = rate(0x1649d6, gp[ecx]);
        gp[eax] = flags.plus(gp[eax], gp[esi], 4);
        convert(1, gp[edx]);
        x[1] = mul_ss(x[1], scalar(read(0x1649e0, 0x46a130)));
        gp[esi] = gp[eax];
        x[2] = divide(x[0], x[1]);
        gp[eax] = flags.logic(none, 4);
        rounded(0x1649f4, 0x1649fa, 0x1649fe, 8, 4, x[2]);
        gp[ecx] = rate(0x164a02, gp[ecx]);
        convert(1, gp[ecx]);
        x[0] = divide(x[0], x[1]);
        rounded(0x164a0e, 0x164a14, 0x164a18, 8, 12, x[0]);
        word(ecx, read(0x164a1c, gp[esi] + local, 2));
        if (!equal(gp[ecx], none, 2)) {
            gp[eax] = widen16(gp[ecx]);
            call(0x164a29, 0x18a240);
        }
        if (equal(read(0x164a2e, gp[esi] + 0x1a0), gp[eax])) {
            gp[eax] = widen16(read(0x164a86, gp[esi] + 0x1aa, 2));
            gp[ecx] = read(0x164a8d, slot(4));
            gp[eax] = flags.plus(gp[eax], gp[ecx], 4);
            flags.minus(gp[eax], 256, 4);
            if (greater()) gp[eax] = 256;
            write(0x164a9f, gp[esi] + 0x1aa, gp[eax], 2);
        } else {
            word(ecx, read(0x164a36, gp[esi] + 0x1aa, 2));
            if (positive(gp[ecx], 2)) {
                const bool absent = equal(gp[eax], none);
                gp[edx] = absent ? read(0x164a47, slot(12)) : read(0x164a57, slot(4));
                gp[ecx] = flags.minus(widen16(gp[ecx]), gp[edx], 4);
                clamp(ecx, edx);
                write(0x164a6a, gp[esi] + 0x1aa, gp[ecx], 2);
            }
            if (equal(read(0x164a71, gp[esi] + 0x1aa, 2), 0, 2)) {
                write(0x164a7b, gp[esi] + 0x1a0, gp[eax]);
                gp[esi] = pop(0x164a81);
                return return_to(0x164a85, 12, 0);
            }
        }
        gp[esi] = pop(0x164aa6);
        return_to(0x164aaa, 12, 0);
    }

    void update_event() {
        gp[esp] = flags.minus(gp[esp], 8, 4);
        gp[eax] = read(0x15e443, engine);
        gp[ecx] = read(0x15e448, gp[eax] + active_engine);
        gp[edx] = read(0x15e44e, engine_types + gp[ecx] * 4);
        flags.logic(gp[edx], 4);
        write(0x15e457, slot(4), none);
        write(0x15e45f, slot(0), 0, 1);
        if (!flags.zf) {
            gp[ecx] = 1;
            if (equal(read(0x15e46a, gp[eax] + 0x6c, 2), gp[ecx], 2)) {
                gp[edx] = read(0x15e470, game);
                push(0x15e476, gp[ebx]);
                if (equal(read(0x15e477, gp[edx] + 12, 1), 4, 1) ||
                    equal(read(0x15e47d, gp[eax] + 0xc04), gp[ecx])) {
                    push(0x15e485, gp[edi]);
                    gp[eax] = slot(8);
                    push(0x15e48a, gp[eax]);
                    gp[edi] = slot(16);
                    call(0x15e48f, 0x15b740);
                    result();
                    gp[edi] = pop(0x15e496);
                    if (!flags.zf) {
                        gp[ecx] = read(0x15e499, slot(4));
                        gp[ebx] = read(0x15e49d, slot(8));
                        push(0x15e4a1, gp[ecx]);
                        call(0x15e4a2, 0x15ddc0);
                    }
                }
                gp[ebx] = pop(0x15e4a7);
            }
        }
        return_to(0x15e4ab, 8, 0);
    }

    void advance_status() {
        const Word address = gp[esi];
        const Word current = address + offsetof(Status, current);
        const Word duration = address + offsetof(Status, duration);
        const Word next = address + offsetof(Status, next);
        byte(ecx, read(0x1654d8, duration, 1));
        flags.minus(gp[ecx], gp[ebx], 1);
        push(0x1654dd, gp[edi]);
        gp[edi] = widen8(read(0x1654de, current, 1));
        if (!flags.zf) {
            byte(ecx, flags.increment(gp[ecx] & 255, 1, true));
            write(0x1654e6, duration, gp[ecx], 1);
            if (flags.zf) {
                byte(ecx, read(0x1654eb, next, 1));
                if (!equal(gp[ecx], gp[ebx], 1)) {
                    write(0x1654f2, current, gp[ecx], 1);
                    gp[ecx] = read(0x1654f5, clock_data);
                    gp[ecx] = rate(0x1654fb, gp[ecx]);
                    convert(0, gp[ecx]);
                    s.xmm[0] = mul_ss(s.xmm[0], scalar(read(0x165503, 0x46a0cc)));
                    rounded(0x16550b, 0x165511, 0x165515, 12, 16, s.xmm[0]);
                    byte(ecx, read(0x165519, slot(16), 1));
                    write(0x16551d, duration, gp[ecx], 1);
                    write(0x165520, next, gp[ebx], 1);
                } else {
                    write(0x165525, current, gp[ebx], 1);
                    write(0x165528, duration, gp[ebx], 1);
                }
            }
        }
        gp[ecx] = widen8(read(0x16552b, current, 1));
        if (!equal(gp[edi], gp[ecx])) {
            gp[ecx] = read(0x165533, gp[edx] + active_engine);
            if (!equal(read(0x165539, engine_types + gp[ecx] * 4), gp[ebx])) {
                gp[eax] = widen16(gp[eax]);
                gp[eax] = read(0x165545, gp[edx] + player_handles + gp[eax] * 4);
                if (!equal(gp[eax], none)) {
                    push(0x16554e, 4);
                    push(0x165550, gp[eax]);
                    call(0x165551, 0xb7e50);
                }
            }
        }
        gp[edi] = pop(0x165556);
    }
    void update_status() {
        gp[edx] = read(0x1654b0, engine);
        gp[esp] = flags.minus(gp[esp], 8, 4);
        gp[eax] = flags.logic(gp[eax] & 0xffff, 4);
        push(0x1654be, gp[ebx]);
        gp[ecx] = 0xab + gp[eax] * (sizeof(Status) / 8);
        push(0x1654c6, gp[esi]);
        gp[esi] = gp[edx] + gp[ecx] * 8;
        gp[ecx] = read(0x1654ca, game);
        gp[ebx] = flags.logic(0, 4);
        if (!equal(read(0x1654d2, gp[ecx] + 12, 1), 4, 1)) advance_status();

        const Word pending = gp[esi] + offsetof(Status, pending);
        const Word timeout = gp[esi] + offsetof(Status, timeout);
        if (!equal(read(0x165557, pending, 2), gp[ebx], 2)) {
            gp[eax] = widen16(read(0x16555d, timeout, 2));
            gp[eax] = flags.increment(gp[eax], 4, true);
            clamp(eax, ecx, gp[ebx]);
            flags.minus(gp[eax], gp[ebx], 2);
            write(0x16556f, timeout, gp[eax], 2);
            if (flags.zf) {
                write(0x165575, gp[esi], gp[ebx], 1);
                write(0x165577, pending, gp[ebx], 2);
                write(0x16557b, timeout, gp[ebx], 2);
            }
        }
        gp[esi] = pop(0x16557f);
        gp[ebx] = pop(0x165580);
        return_to(0x165584, 8, 0);
    }
    void publish_status() {
        gp[eax] = read(0x161720, game);
        if (!equal(read(0x161725, gp[eax] + 12, 1), 4, 1)) {
            push(0x16172b, gp[ebx]);
            gp[ebx] = read(0x16172c, clock_data);
            gp[eax] = rate(0x161732, gp[ebx]);
            push(0x161736, gp[edi]);
            gp[edi] = read(0x161737, engine);
            gp[edx] = read(0x16173d, gp[edi] + 0x6d8);
            gp[ecx] = gp[eax] * 3;
            gp[eax] = time(0x161746, gp[ebx]);
            gp[ecx] = flags.plus(gp[ecx], gp[edx], 4);
            flags.minus(gp[eax], gp[ecx], 4);
            if (flags.sf == flags.of) {
                push(0x16174f, gp[esi]);
                gp[esi] = flags.logic(0, 4);
                do {
                    gp[edx] = read(0x161760, gp[edi] + active_engine);
                    gp[eax] = read(0x161766, engine_types + gp[edx] * 4);
                    if (flags.logic(gp[eax], 4)) {
                        gp[eax] = widen16(gp[esi]);
                        gp[eax] = read(0x161774, gp[edi] + player_handles + gp[eax] * 4);
                        if (!equal(gp[eax], none)) {
                            push(0x16177d, 16);
                            push(0x16177f, gp[eax]);
                            call(0x161780, 0xb7e50);
                        }
                    }
                    gp[esi] = flags.increment(gp[esi], 4, false);
                    flags.minus(gp[esi], 16, 4);
                } while (flags.sf != flags.of);
                gp[ecx] = time(0x16178b, gp[ebx]);
                write(0x16178e, gp[edi] + 0x6d8, gp[ecx]);
                gp[esi] = pop(0x161794);
            }
            gp[edi] = pop(0x161795);
            gp[ebx] = pop(0x161796);
        }
        return_to(0x161797, 0, 0);
    }

    void unit_timer() {
        gp[eax] = read(0x15dc90, engine);
        gp[ecx] = read(0x15dc95, gp[eax] + active_engine);
        gp[ecx] = read(0x15dc9b, engine_types + gp[ecx] * 4);
        gp[esp] = flags.minus(gp[esp], 8, 4);
        if (flags.logic(gp[ecx], 4)) {
            gp[edx] = read(0x15dca9, gp[ecx]);
            push(0x15dcab, 1);
            push(0x15dcad, gp[esi]);
            method(0x15dcae, read(0x15dcae, gp[edx] + 0x8c), 0x15dcb4);
            if (result()) {
                gp[ecx] = read(0x15dcb8, players);
                gp[edx] = player_base(0x15dcbe, gp[ecx]);
                gp[eax] = flags.logic(gp[esi] & 0xffff, 4);
                gp[eax] = flags.product(gp[eax], sizeof(Player));
                if (!equal(read(0x15dcce, gp[eax] + gp[edx] + unit), none)) {
                    gp[eax] = read(0x15dcd5, clock_data);
                    gp[ecx] = rate(0x15dcda, gp[eax]);
                    convert(0, gp[ecx]);
                    s.xmm[0] = mul_ss(s.xmm[0], scalar(read(0x15dce2, 0x46a0cc)));
                    push(0x15dcea, gp[edi]);
                    rounded(0x15dceb, 0x15dcf1, 0x15dcf5, 4, 8, s.xmm[0]);
                    gp[edi] = read(0x15dcf9, slot(8));
                    gp[edx] = flags.logic(0, 4);
                    gp[eax] = gp[esi];
                    call(0x15dd01, 0x154bd0);
                    gp[edi] = pop(0x15dd06);
                }
            }
        }
        return_to(0x15dd0a, 8, 0);
    }
    bool packet_ready() {
        gp[eax] = read(0x2489f0, engine);
        gp[ecx] = read(0x2489f5, gp[eax] + active_engine);
        gp[edx] = read(0x2489fb, engine_types + gp[ecx] * 4);
        gp[esp] = flags.minus(gp[esp], 108, 4);
        if (!flags.logic(gp[edx], 4)) return false;
        gp[ecx] = 1;
        if (!equal(read(0x248a0e, gp[eax] + 0x6c, 2), gp[ecx], 2)) return false;
        gp[edx] = read(0x248a14, game);
        if (!equal(read(0x248a1a, gp[edx] + 12, 1), 4, 1) &&
            !equal(read(0x248a20, gp[eax] + 0xc04), gp[ecx])) return false;
        return flags.logic(read(0x248a28, gp[eax], 1) & 0x20, 1);
    }
    void publish_packet() {
        if (packet_ready()) {
            push(0x248a2d, gp[esi]);
            push(0x248a2e, gp[edi]);
            push(0x248a2f, 0);
            push(0x248a31, 0);
            gp[esi] = slot(16);
            call(0x248a37, 0x2486f0);
            gp[ecx] = read(0x248a3c, engine);
            gp[eax] = gp[esi];
            push(0x248a44, gp[eax]);
            gp[ecx] = flags.plus(gp[ecx], 0x74, 4);
            push(0x248a48, gp[ecx]);
            call(0x248a49, 0x2490d0);
            gp[eax] = read(0x248a4e, engine);
            gp[edi] = gp[eax] + 0x74;
            gp[ecx] = 27;
            // The original REP copy publishes before advancing each element,
            // including on overlap and when the direction flag is set.
            while (gp[ecx]) {
                const Word value = read(0x248a5b, gp[esi]);
                write(0x248a5b, gp[edi], value);
                const Word delta = s.other_flags & 1024 ? 0u - 4 : 4;
                gp[esi] += delta;
                gp[edi] += delta;
                --gp[ecx];
                if (s.services.instruction) s.services.instruction(0x248a5b);
            }
            gp[ecx] = read(0x248a5d, gp[eax]);
            gp[ecx] = flags.logic(gp[ecx] & ~0x20u, 4);
            gp[edi] = pop(0x248a62);
            write(0x248a63, gp[eax], gp[ecx]);
            gp[esi] = pop(0x248a65);
        }
        return_to(0x248a69, 108, 0);
    }
    static constexpr Word queue = 0x50ee28, queue_count = 0x50eec4;
    void shift_queue() {
        gp[ecx] = 1;
        flags.minus(gp[edx], gp[ecx], 4);
        if (greater()) {
            push(0x248358, gp[esi]);
            gp[eax] = queue + sizeof(QueueItem);
            push(0x24835e, gp[edi]);
            do {
                gp[esi] = gp[eax];
                gp[edi] = read(0x248362, gp[esi]);
                gp[edx] = gp[eax] - sizeof(QueueItem);
                write(0x248367, gp[edx], gp[edi]);
                const Word tail = gp[esi] + offsetof(QueueItem, playback);
                if (const auto pair = this->template ordinary<std::array<Word, 2>>(tail)) {
                    gp[edi] = (*pair)[0];
                    gp[esi] = (*pair)[1];
                } else {
                    gp[edi] = read(0x248369, tail);
                    gp[esi] = read(0x24836c, tail + 4);
                }
                write(0x24836f, gp[edx] + 4, gp[edi]);
                write(0x248372, gp[edx] + 8, gp[esi]);
                gp[edx] = read(0x248375, queue_count);
                gp[ecx] = flags.increment(gp[ecx], 4, false);
                gp[eax] = flags.plus(gp[eax], sizeof(QueueItem), 4);
                flags.minus(gp[ecx], gp[edx], 4);
            } while (flags.sf != flags.of);
            gp[edi] = pop(0x248383);
            gp[esi] = pop(0x248384);
        }
        gp[edx] = flags.increment(gp[edx], 4, true);
        write(0x248386, queue_count, gp[edx]);
    }
    void update_queue() {
        constexpr Word delay = queue + offsetof(QueueItem, delay);
        constexpr Word started = queue + offsetof(QueueItem, started);
        gp[edx] = read(0x2482f0, queue_count);
        if (flags.logic(gp[edx], 4)) {
            word(eax, read(0x2482fe, delay, 2));
            flags.logic(gp[eax], 2);
            if (flags.sf != flags.of) {
                byte(eax, read(0x248346, started, 1));
                if (!result()) shift_queue();
            } else {
                word(eax, flags.increment(gp[eax] & 0xffff, 2, true));
                flags.minus(gp[eax], 0xffff, 2);
                write(0x24830f, delay, gp[eax], 2);
                if (flags.zf) {
                    gp[ecx] = read(0x248317, queue);
                    gp[eax] = none;
                    if (!equal(gp[ecx], gp[eax])) {
                        s.xmm[0] = scalar(read(0x248326, 0x46a0d0));
                        push(0x24832e, gp[ecx]);
                        call(0x24832f, 0x18c500);
                    }
                    flags.minus(gp[eax], none, 4);
                    write(0x248337, queue + offsetof(QueueItem, playback), gp[eax]);
                    if (!flags.zf) {
                        write(0x24833e, started, 1, 1);
                        return return_to(0x248345, 0, 0);
                    }
                }
            }
        }
        return_to(0x24838c, 0, 0);
    }
    void execute() {
        static_assert(last(entry) != 0);
        if constexpr (entry == 0x15ed59) fade();
        if constexpr (entry == 0x15e6bc) update_scoreboard();
        if constexpr (entry == 0x15ea50) scale_players();
        if constexpr (entry == 0x1649b0) update_local_target();
        if constexpr (entry == 0x15e440) update_event();
        if constexpr (entry == 0x1654b0) update_status();
        if constexpr (entry == 0x161720) publish_status();
        if constexpr (entry == 0x15dc90) unit_timer();
        if constexpr (entry == 0x2489f0) publish_packet();
        if constexpr (entry == 0x2482f0) update_queue();
    }
};

template<class State> bool finish(State &s) {
    Word *cursor;
    if (reference<0x15ef91>() || !player::admissible(s, cursor, 0x15ef91, 0x15ef94)) return false;
    s.gp[esp] = s.flags.plus(s.gp[esp], 28, 4);
    if (cursor) *cursor = 0x15ef94;
    s.pop();
    return true;
}

template<Word entry, class State, class Services, class Spill>
Word run(State &s, Services routes, Spill single) {
    Word *cursor;
    if (reference<entry>() || !player::admissible(s, cursor, entry, last(entry))) return none;
    try {
        Tick<entry, State, Services, Spill>{s, cursor, routes, single}.execute();
        return 0;
    } catch (player::Resume resume) {
        return resume.pc;
    }
}
} // namespace halo2::native_frame_multiplayer_tick
