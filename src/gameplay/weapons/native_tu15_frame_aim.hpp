#pragma once
#include "physics/runtime/native_tu15_frame_object_position.hpp"
#include "gameplay/weapons/native_tu15_frame_firing.hpp"
#include "gameplay/weapons/native_tu15_projectile_player_aim_entry.hpp"
#include "physics/runtime/native_tu15_frame_collision_ray.hpp"

namespace halo2::native_frame_firing {
namespace entry = native_tu15_projectile_player_aim_entry;
using moves::add_ss;
using moves::mul_ss;
using native_tu15_leaves::ordered_difference_ss;

inline bool positive(Word bits) {
    // Neither unordered nor either signed zero takes JA. Test without
    // changing FP status while the complete call may still be declined.
    return bits != 0 && bits <= 0x7f800000u;
}

// 1AD903 -> 1AF670. Neither authored auto-aim range is positive.
// Keep the four argument words, return PC, saved registers and the
// one-byte local in their Xbox locations, without reloading any of them.
inline bool no_candidate(State &s) {
    Word *cursor;
    if (!allowed(s, 0x1ad903, 0x1ad916, cursor) ||
        !allowed(s, 0x1af670, 0x1af7cf, cursor) || (_mm_getcsr() & 0x1f80u) != 0x1f80u) return false;
    const auto &g = s.gp;
    const Word top = g[esp];
    Arguments args(s, 0x9c);
    Word query, range, alternate;
    if (!args || top > 0xffffffffu - 0xe7 || !args.load(top + 0xe4, query) ||
        query > 0xffffffffu - 0x23 || !args.load(query + 0x1c, range) || positive(range) ||
        !args.load(query + 0x20, alternate) || positive(alternate)) return false;
    const std::array fields{
        Field{0x1ad903, 0x98, 4, g[ecx]}, Field{0x1ad904, 0x94, 4, g[edx]},
        Field{0x1ad905, 0x90, 4, g[eax]}, Field{0x1ad90a, 0x8c, 4, top + 0x34},
        Field{0x1ad916, 0x88, 4, 0x1ad91b}, Field{0x1af676, 8, 4, g[ebx]},
        Field{0x1af677, 4, 4, g[esi]}, Field{0x1af678, 0, 4, g[edi]}, Field{0x1af687, 14, 1, 0}};
    if (!args.publish(fields)) return false;
    s.xmm[0] = _mm_setzero_ps();
    s.xmm[1] = _mm_set_ss(fp::f(alternate));
    s.flags.scalar_compare(_mm_set_ss(fp::f(range)), s.xmm[0], false);
    s.flags.scalar_compare(s.xmm[1], s.xmm[0], false);
    s.gp[ecx] = query;
    s.gp[eax] = (top + 0x58) & ~0xffu;
    s.flags.plus(top - 0x90, 0x7c, 4);
    reached(cursor, 0x1af7cf);
    return true;
}

// 1ADBEE -> 1AF920. An absent controlled unit and a seated unit both
// request the angle constraint. An unparented unit never reads its seat.
inline bool unit_constraint(State &s) {
    Word *cursor;
    if (!allowed(s, 0x1af920, 0x1af96a, cursor)) return false;
    Arguments args(s, 8);
    auto &g = s.gp;
    Word players, rows, unit;
    const Word player_unit = (g[ecx] & 0xffff) * entry::player_stride + entry::player_unit;
    if (!args.load(entry::players, players) || !args.load(players + entry::object_rows, rows) ||
        !args.load(rows + player_unit, unit)) return false;
    bool constrained = true;
    Word body = unit, seat{};
    if (unit != moves::none) {
        Word headers, objects, parent;
        if (!args.load(entry::object_pool, headers) || !args.load(headers + entry::object_rows, objects) ||
            !args.load(objects + (unit & 0xffff) * entry::object_stride + entry::row_body, body) ||
            !args.load(body + 0x14, parent)) return false;
        if (parent != moves::none && !args.load(body + 0x1fc, seat, 2)) return false;
        constrained = parent != moves::none && seat != 0xffff;
    }
    const std::array fields{Field{0x1adbee, 4, 4, 0x1adbf3}, Field{0x1af942, 0, 4, g[esi]}};
    if (!args.publish(std::span(fields).first(unit == moves::none ? 1 : 2))) return false;
    g[edx] = moves::none;
    g[ecx] = body;
    s.set(eax, constrained ? 1 : 0, 1);
    if (!constrained) s.flags.logic(0, 1);
    else if (unit == moves::none) s.flags.minus(unit, moves::none, 4);
    else s.flags.minus(seat, 0xffff, 2);
    reached(cursor, 0x1af96a);
    return true;
}

template<class Live, class Route, class Spill, class Trig>
struct Aim {
    moves::Frame<Live> f;
    Route route;
    Spill single;
    Trig cosine, sine;
    Live &s = f.s;
    decltype(f.gp) g = f.gp;
    decltype(f.flags) flags = f.flags;
    decltype(State::xmm) &x = s.xmm;
    decltype(State::fp) &stack = s.fp;
    static constexpr Word one = 0x46a0d0;

    Word local(Word offset) const { return g[esp] + offset; }
    Word load(Word pc, Word offset, unsigned width = 4) { return f.read(pc, local(offset), width); }
    void save(Word pc, Word offset, Word value) { f.store(pc, local(offset), value); }
    __m128 lane(Word pc, Word offset) { return f.scalar(pc, local(offset)); }
    void store(Word pc, Word offset, __m128 value) { f.write_scalar(pc, local(offset), value); }
    void call(Word site, Word target) {
        f.push(site, site + 5);
        route(s, target, site);
        if (!allowed(s, 0x1ad91b, 0x1adc81, f.cursor)) throw moves::Resume{site + 5};
    }
    void push(long double value) {
        stack.push(value);
        stack.status &= ~0x200u;
    }
    long double &st(unsigned i = 0) { return stack.st(i); }
    void spill(Word pc, Word offset) {
        save(pc, offset, single(st(), stack.status));
        stack.pop();
    }
    bool nonzero(__m128 a, __m128 b) {
        flags.scalar_compare(a, b, true);
        s.set(eax, flags.bits() | 2u, 1, 8);
        flags.logic(s.reg(eax, 1, 8) & 0x44u, 1);
        return flags.pf;
    }

    void offset_direction(Word first, Word base) {
        for (unsigned axis = 0; axis < 3; ++axis) {
            const Word delta = axis * 4;
            const Word pc = first + (axis ? 16 + 17 * (axis - 1) : 0);
            x[0] = lane(pc, 0x60 + delta);
            x[0] = ordered_difference_ss(x[0], f.scalar(pc + 6, g[ebx] + delta));
            if (axis == 2) g[eax] = local(base);
            store(pc + (axis == 0 ? 10 : axis == 1 ? 11 : 15), base + delta, x[0]);
        }
    }
    void candidate() {
        flags.logic(g[eax] & 255, 1);
        if (flags.zf) return;
        s.set(eax, load(0x1ad923, 0x80, 1), 1);
        flags.logic(g[eax] & 255, 1);
        if (!flags.zf) return;
        offset_direction(0x1ad932, 0x28);
        call(0x1ad968, 0x30bd0);
        if (!nonzero(x[0], f.scalar(0x1ad96d, 0x46a0e8))) {
            g[edx] = g[edi];
            g[eax] = f.read(0x1ad97c, g[edx]);
            g[ecx] = f.read(0x1ad97e, g[edx] + 4);
            g[edx] = f.read(0x1ad981, g[edx] + 8);
            save(0x1ad984, 0x28, g[eax]);
            save(0x1ad988, 0x2c, g[ecx]);
            save(0x1ad98c, 0x30, g[edx]);
        }
        s.set(eax, load(0x1ad990, 0xe8, 1), 1);
        flags.logic(g[eax] & 255, 1);
        x[0] = lane(0x1ad999, 0xa4);
        if (flags.zf) x[0] = lane(0x1ad9a4, 0xa8);
        g[eax] = load(0x1ad9ad, 0x58);
        store(0x1ad9b1, 0x24, x[0]);
        save(0x1ad9b7, 0x44, g[eax]);
    }

    // BBE00 publishes the unit's current position. Accumulate squared
    // displacement in Z,Y,X order and round only after the square root.
    void project_motion() {
        g[eax] = load(0x1ad9bb, 0x48);
        f.store(0x1ad9bf, local(0x7c), g[esi] & 0xffff, 2);
        g[esi] = local(0xc);
        if (!native_frame_object_position::transfer_live(s, 0x1ad9c8u, 0x1ad9cdu, g[eax], g[esi]))
            call(0x1ad9c8, 0xbbe00);
        push(fp::ext(fp::f(load(0x1ad9cd, 0xc))));
        st() = fp::sub(st(), fp::ext(fp::f(load(0x1ad9d1, 0x34))));
        g[eax] = load(0x1ad9d5, 0x20);
        push(fp::ext(fp::f(load(0x1ad9d9, 0x10))));
        g[ecx] = load(0x1ad9dd, 0x18);
        st() = fp::sub(st(), fp::ext(fp::f(load(0x1ad9e1, 0x38))));
        g[edx] = load(0x1ad9e5, 0x1c);
        push(fp::ext(fp::f(load(0x1ad9e9, 0x14))));
        save(0x1ad9ed, 0x14, g[eax]);
        st() = fp::sub(st(), fp::ext(fp::f(load(0x1ad9f1, 0x3c))));
        g[eax] = local(0xc);
        save(0x1ad9f9, 0xc, g[ecx]);
        save(0x1ad9fd, 0x10, g[edx]);
        f.position(0x1ada01);
        push(st());
        st() = fp::mul(st(), st(1));
        for (unsigned i = 2; i <= 3; ++i) {
            f.position(i == 2 ? 0x1ada05 : 0x1ada0b);
            push(st(i));
            st() = fp::mul(st(), st(i + 1));
            st(1) = fp::add(st(1), st());
            stack.pop();
        }
        st(3) = physics_solver_detail::root(st());
        stack.status &= ~0x200u;
        stack.pop(); stack.pop(); stack.pop();
        spill(0x1ada19, 0x40);
        call(0x1ada1d, 0x30bd0);

        x[3] = lane(0x1ada22, 0x40);
        x[0] = lane(0x1ada28, 0xc);
        x[1] = lane(0x1ada2e, 0x10);
        x[2] = lane(0x1ada34, 0x14);
        x[1] = mul_ss(x[1], x[3]);
        x[1] = add_ss(x[1], lane(0x1ada3e, 0x38));
        store(0x1ada44, 0x38, x[1]);
        x[1] = lane(0x1ada4a, 0x18);
        x[0] = mul_ss(x[0], x[3]);
        x[0] = add_ss(x[0], lane(0x1ada54, 0x34));
        store(0x1ada5a, 0x34, x[0]);
        x[0] = f.scalar(0x1ada60, 0x46a270);
        x[1] = mul_ss(x[1], x[0]);
        store(0x1ada6c, 0x4c, x[1]);
        x[1] = lane(0x1ada72, 0x1c);
        x[1] = mul_ss(x[1], x[0]);
        g[ecx] = local(0x58);
        store(0x1ada80, 0x50, x[1]);
        x[1] = lane(0x1ada86, 0x20);
        // BCFB0 runs between the output push and the four final arguments.
        // A changed output slot is detected at the committed call boundary.
        const auto ray_result = g[ecx];
        f.push(0x1ada8c, g[ecx]);
        g[ecx] = load(0x1ada8d, 0x4c);
        x[2] = mul_ss(x[2], x[3]);
        x[2] = add_ss(x[2], lane(0x1ada95, 0x40));
        x[1] = mul_ss(x[1], x[0]);
        f.push(0x1ada9f, moves::none);
        store(0x1adaa1, 0x44, x[2]);
        store(0x1adaa7, 0x5c, x[1]);
        call(0x1adaad, 0xbcfb0);
        const auto ignored_object = g[eax];
        f.push(0x1adab2, g[eax]);
        g[edx] = local(0x58);
        f.push(0x1adab7, g[edx]);
        g[eax] = local(0x44);
        f.push(0x1adabc, g[eax]);
        f.push(0x1adabd, 0x2480000f);
        f.push(0x1adac2, 0x1adac7);
        const native_frame_collision_ray::Arguments query{
            g[esp], 0x2480000fu, g[eax], g[edx], ignored_object, moves::none, ray_result};
        if (!native_frame_collision_ray::Scope::invoke(s, 0x1adac2u, query, f.trace != nullptr))
            route(s, 0x16c620u, 0x1adac2u);
        if (!allowed(s, 0x1ad91b, 0x1adc81, f.cursor)) throw moves::Resume{0x1adac7u};
    }

    void blend() {
        offset_direction(0x1adac7, 0x18);
        call(0x1adafd, 0x30bd0);
        x[5] = _mm_setzero_ps();
        if (!nonzero(x[0], x[5])) {
            g[ecx] = g[edi];
            g[edx] = f.read(0x1adb10, g[ecx]);
            g[eax] = f.read(0x1adb12, g[ecx] + 4);
            g[ecx] = f.read(0x1adb15, g[ecx] + 8);
            save(0x1adb18, 0x18, g[edx]);
            save(0x1adb1c, 0x1c, g[eax]);
            save(0x1adb20, 0x20, g[ecx]);
        }
        x[4] = lane(0x1adb24, 0x24);
        x[1] = f.scalar(0x1adb2a, one);
        x[2] = lane(0x1adb32, 0x28);
        x[3] = lane(0x1adb38, 0x2c);
        x[1] = ordered_difference_ss(x[1], x[4]);
        x[0] = x[1];
        x[0] = mul_ss(x[0], lane(0x1adb45, 0x18));
        x[2] = mul_ss(x[2], x[4]);
        x[0] = add_ss(x[0], x[2]);
        x[2] = mul_ss(lane(0x1adb53, 0x1c), x[1]);
        x[3] = mul_ss(x[3], x[4]);
        x[2] = add_ss(x[2], x[3]);
        x[3] = mul_ss(lane(0x1adb65, 0x20), x[1]);
        x[1] = mul_ss(lane(0x1adb6f, 0x30), x[4]);
        x[3] = add_ss(x[3], x[1]);
        x[1] = mul_ss(x[3], x[3]);
        store(0x1adb84, 0x14, x[3]);
        x[3] = mul_ss(x[2], x[2]);
        store(0x1adb91, 0x10, x[2]);
        x[2] = x[0];
        x[1] = add_ss(x[1], x[3]);
        x[2] = mul_ss(x[2], x[0]);
        x[1] = add_ss(x[1], x[2]);
        const bool normalize = nonzero(x[1], x[5]);
        store(0x1adbad, 0xc, x[0]);
        store(0x1adbb3, 0x40, x[1]);
        if (!normalize) return;
        push(fp::ext(fp::f(load(0x1adbbb, 0x40))));
        st() = physics_solver_detail::root(st());
        st() = physics_solver_detail::divide(fp::ext(fp::f(f.read(0x1adbc1, one))), st());
        for (unsigned axis = 0; axis < 3; ++axis) {
            const Word pc = 0x1adbc7 + axis * 10;
            const Word offset = 0xc + axis * 4;
            push(fp::ext(fp::f(load(pc, offset))));
            st() = fp::mul(st(), st(1));
            spill(pc + 6, offset);
        }
        stack.status &= ~0x200u;
        stack.pop();
    }

    void constrain() {
        g[ecx] = load(0x1adbe7, 0xe0);
        if (!unit_constraint(s)) call(0x1adbee, 0x1af920);
        flags.logic(g[eax] & 255, 1);
        if (flags.zf) {
            g[edx] = load(0x1adc2c, 0xc);
            g[eax] = load(0x1adc30, 0x10);
            g[ecx] = load(0x1adc34, 0x14);
            const std::array fields{Field{0x1adc38, 0, 4, g[edx]}, Field{0x1adc3a, 4, 4, g[eax]},
                                    Field{0x1adc3d, 8, 4, g[ecx]}};
            native_frame_stores::publish(f, g[edi], fields);
            s.set(eax, 1, 1);
            return;
        }
        push(fp::ext(fp::f(load(0x1adbf7, 0xc8))));
        g[esp] = flags.minus(g[esp], 8, 4);
        std::uint16_t status;
        st() = cosine(st(), status);
        stack.status = (stack.status & ~0x600u) | (status & 0x600u);
        g[esi] = g[edi];
        g[eax] = local(0x14);
        spill(0x1adc09, 4);
        push(fp::ext(fp::f(load(0x1adc0d, 0xd0))));
        st() = sine(st(), status);
        stack.status = (stack.status & ~0x600u) | (status & 0x600u);
        spill(0x1adc16, 0);
        call(0x1adc19, 0x11fd70);
        x[4] = lane(0x1adc1e, 0x24);
        const Word negated = flags.minus(0, g[eax] & 255, 1);
        const Word mask = flags.borrow(negated, negated, 1);
        s.set(eax, flags.increment(mask, 1, false), 1);
    }
    Word pop(Word pc) {
        const auto value = load(pc, 0);
        g[esp] += 4;
        return value;
    }
    void finish() {
        flags.scalar_compare(x[4], f.scalar(0x1adc42, one), false);
        const bool acquired = !flags.cf && flags.logic(g[eax] & 255, 1);
        if (acquired) {
            g[edx] = load(0x1adc4f, 0x44);
            g[ecx] = f.read(0x1adc53, 0x51df54);
            f.store(0x1adc59, g[ebp] + 0x174, g[edx]);
            g[edx] = f.read(0x1adc5f, g[ecx] + 8);
        }
        g[edi] = pop(acquired ? 0x1adc62 : 0x1adc76);
        g[esi] = pop(acquired ? 0x1adc63 : 0x1adc77);
        if (acquired) f.store(0x1adc64, g[ebp] + 0x178, g[edx]);
        s.set(eax, acquired ? 1 : flags.logic(0, 1), 1);
        g[ebp] = pop(acquired ? 0x1adc6c : 0x1adc7a);
        g[esp] = flags.plus(g[esp], entry::frame_bytes, 4);
        pop(acquired ? 0x1adc73 : 0x1adc81);
        g[esp] += 12;
    }
};

template<class Live, class Route, class Spill, class Trig>
Word solve(Live &s, Route route, Spill single, Trig cosine, Trig sine) {
    Word *cursor;
    if (!allowed(s, 0x1ad91b, 0x1adc81, cursor)) return moves::none;
    Aim<Live, Route, Spill, Trig> aim{{s, cursor, nullptr}, route, single, cosine, sine};
    try {
        aim.candidate();
        aim.project_motion();
        aim.blend();
        aim.constrain();
        aim.finish();
    } catch (moves::Resume next) {
        return next.pc;
    }
    return 0;
}
} // namespace halo2::native_frame_firing
