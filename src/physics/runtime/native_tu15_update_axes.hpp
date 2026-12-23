#pragma once

// TU1.5 pre-physics pose tracking and character controller output.
// Source PCs are retained at memory, floating-point and child boundaries.
#include "physics/runtime/native_tu15_move_queries.hpp"

namespace halo2::native_update_axes {
using Word = std::uint32_t;
using enum native_object_tick_detail::boundary::Register;
using native_move_queries::Fields;
using native_move_queries::mul_ss;
using native_move_queries::add_ss;
namespace tick = native_object_tick_detail;
namespace fp = physics_step_detail;
constexpr Word none = 0xffffffff, zero_vector = 0x474d04;
struct Vector { Word x, y, z; };
struct Body {
    Word flags, direction, active;
    Vector position, forward, up;
    std::byte rotation[0x24];
    Word attached;
    Vector axis, motion;
};
struct Step {
    Word cosine;
    Vector axis, delta;
    Word caller, duration, speed, acceleration;
};
static_assert(sizeof(Vector) == 12 && offsetof(Body, up) == 0x24 &&
              offsetof(Body, axis) == 0x58 && offsetof(Body, motion) == 0x64);
static_assert(offsetof(Step, axis) == 4 && offsetof(Step, delta) == 16 &&
              offsetof(Step, caller) == 28 && offsetof(Step, acceleration) == 40);

// Both inputs must be ordinary to keep either view. A device read of
// one could otherwise change the backing of the other.
struct Axes {
    Fields target, current;
    Axes(const SourcePhysicsContactMemory &memory, Word to, Word from, Word target_size = sizeof(Vector))
        : target(memory, to, target_size), current(memory, from, sizeof(Vector)) {
        if (target.bytes.size() != target_size || current.bytes.size() != sizeof(Vector)) {
            target.bytes = {};
            current.bytes = {};
        }
    }
};

enum Outcome : unsigned {
    resting, dominant_x, dominant_y, forced, controller_tail, vehicle_tail, dynamic_mode, other_tail,
    character, vehicle, dynamic, timed, other, no_limits, clamped_speed, limited_speed,
    reset, snap, accelerate, rotate, no_rotation, inactive, below_threshold, set_direction
};

template<Word Entry, class State> bool admitted(const State &s, Word *&cursor) {
    static_assert(Entry == 0x121a90 || Entry == 0x1ed880 || Entry == 0x1ede00 ||
                  Entry == 0x1f9bf0 || Entry == 0x1f46d0);
    constexpr Word last = Entry == 0x121a90 ? 0x121e1e : Entry == 0x1ed880 ? 0x1edcee :
                          Entry == 0x1ede00 ? 0x1ede39 : Entry == 0x1f9bf0 ? 0x1f9c71 : 0x1f46f6;
    cursor = nullptr;
    if (s.active_mmx || s.image != SourcePhysicsContactImage::TitleUpdate15 ||
        std::endian::native != std::endian::little) return false;
    if (!s.services.instruction) return !s.observe;
    if (!s.instruction_cursor) return native_census_detail::uncursored(s, Entry, last);
    const auto *policy = s.live_instruction_cursor();
    return policy && State::has_literal_service_sites(*policy) &&
           tick::admitted(s, Entry, last, cursor, false);
}

template<class State>
struct Frame : native_move_queries::Frame<State> {
    using Base = native_move_queries::Frame<State>;
    using Base::Base;
    using Base::s;
    using Base::gp;
    using Base::flags;
    using Base::cursor;
    using Base::read;
    using Base::field;
    using Base::store;
    using Base::scalar;
    using Base::write_scalar;
    using Base::push;
    using Base::pop;
    using Base::reached;

    Word take(Word pc) {
        const auto value = read(pc, gp[esp]);
        gp[esp] += 4;
        return value;
    }
    Word leave(Word pc, Word cleanup = 0) {
        take(pc);
        gp[esp] += cleanup;
        return 0;
    }
    __m128 component(Word pc, const Fields &row, Word offset) {
        return _mm_set_ss(fp::f(field(pc, row, offset)));
    }
    long double extended(Word pc, Word address) { return fp::ext(fp::f(read(pc, address))); }
    void spill(Word pc, Word address) {
        store(pc, address, fp::u(fp::spill(s.fp.st(0))));
        s.fp.pop();
    }
    // UCOMISS, LAHF and TEST AH,44h. Nonzero and unordered both have
    // even parity. Preserve AH even when no controller update follows.
    bool nonzero(__m128 left, __m128 right) {
        flags.scalar_compare(left, right, true);
        s.set(eax, flags.bits() | 2u, 1, 8);
        flags.logic((gp[eax] >> 8) & 0x44, 1);
        return flags.pf;
    }

    // 1F9BF0. A zero 3-vector leaves the direction untouched. Otherwise
    // compare the two horizontal magnitudes using the original x87 stack.
    Word direction() {
        auto &x = s.xmm;
        const Word input = gp[ecx] + 0xdc, output = gp[edx] + offsetof(Body, direction);
        bool y;
        {
            const Fields row(s.memory, input, sizeof(Vector));
            x[1] = component(0x1f9bf0, row, offsetof(Vector, x));
            x[0] = _mm_setzero_ps();
            if (!nonzero(x[1], x[0])) {
                x[1] = component(0x1f9c04, row, offsetof(Vector, y));
                if (!nonzero(x[1], x[0])) {
                    x[1] = component(0x1f9c15, row, offsetof(Vector, z));
                    if (!nonzero(x[1], x[0])) {
                        reached(resting);
                        return leave(0x1f9c71);
                    }
                }
            }
            s.fp.push(fp::ext(fp::f(field(0x1f9c26, row, offsetof(Vector, x)))));
            s.fp.st(0) = std::fabs(s.fp.st(0));
            s.fp.push(fp::ext(fp::f(field(0x1f9c2e, row, offsetof(Vector, y)))));
            s.fp.st(0) = std::fabs(s.fp.st(0));
            s.compare_and_pop(s.fp.st(1));
            s.fp.pop();
            y = !flags.cf && !flags.zf;
            flags.scalar_compare(x[0], component(y ? 0x1f9c40 : 0x1f9c59, row,
                                 y ? offsetof(Vector, y) : offsetof(Vector, x)), false);
        }
        const bool negative = !flags.cf && !flags.zf;
        reached(y ? dominant_y : dominant_x);
        if (y) {
            store(negative ? 0x1f9c49 : 0x1f9c51, output, negative ? 2 : 3);
            return leave(negative ? 0x1f9c50 : 0x1f9c58);
        }
        store(negative ? 0x1f9c62 : 0x1f9c6a, output, negative ? 5 : 4);
        return leave(negative ? 0x1f9c69 : 0x1f9c71);
    }

    Word dynamic_direction() {
        s.set(ecx, read(0x1f46d0, gp[eax] + 0xbc, 1), 1);
        this->test8(gp[ecx]);
        if (!flags.zf) {
            s.xmm[0] = scalar(0x1f46da, gp[eax] + 0xd8);
            flags.scalar_compare(s.xmm[0], scalar(0x1f46e2, 0x46a178), false);
            if (!flags.cf) {
                reached(set_direction);
                gp[eax] = read(0x1f46eb, gp[esp] + 4);
                store(0x1f46ef, gp[eax] + offsetof(Body, direction), 4);
            } else reached(below_threshold);
        } else reached(inactive);
        return leave(0x1f46f6, 4);
    }

    template<class Route> void tail(Word site, Word target, Route &route) {
        if (cursor) *cursor = site;
        this->enter(target, [&](State &active) { route(active, target, site, true); });
    }
    template<Word Entry, class Route> bool call(Word site, Word target, Route &route) {
        push(site, site + 5);
        this->enter(target, [&](State &active) { route(active, target, site, false); });
        return admitted<Entry>(s, cursor);
    }
    // The branch tables are guest state. Missing or altered entries must
    // preserve both the original read fault and resolver error.
    template<class Resolve, class Route> Word controller_direction(Resolve resolve, Route route) {
        flags.logic(read(0x1ede00, gp[eax] + 0x14, 1) & 0x20, 1);
        if (!flags.zf) {
            reached(forced);
            gp[eax] = 1;
            store(0x1ede0b, gp[esi] + offsetof(Body, direction), 1);
            store(0x1ede0e, gp[esi] + offsetof(Body, active), 1, 1);
            return leave(0x1ede11);
        }
        gp[edx] = flags.increment(read(0x1ede12, gp[ecx], 1), 4, true);
        switch (resolve(read(0x1ede16, 0x1ede40 + gp[edx] * 4), s.image)) {
        case 0x1ede11: return leave(0x1ede11);
        case 0x1ede1d:
            reached(controller_tail);
            gp[ecx] = gp[eax];
            gp[edx] = gp[esi];
            tail(0x1ede21, 0x1f9bf0, route);
            return 0;
        case 0x1ede26:
            reached(vehicle_tail);
            gp[ecx] = gp[esi];
            tail(0x1ede28, 0x203170, route);
            return 0;
        case 0x1ede2d:
            reached(dynamic_mode);
            push(0x1ede2d, gp[esi]);
            if (!call<0x1ede00>(0x1ede2e, 0x1f46d0, route)) return 0x1ede33;
            return leave(0x1ede33);
        case 0x1ede34:
            reached(other_tail);
            gp[edx] = gp[ecx] + 16;
            gp[ecx] = gp[esi];
            tail(0x1ede39, 0x2048e0, route);
            return 0;
        default: throw std::runtime_error("Required original solver dispatch target unavailable");
        }
    }

    // 1ED880. Each output vector is a sequence of scalar transfers. A
    // source can overlap a later output or the saved stack slots.
    void initial_vectors() {
        const auto output = gp[ebx];
        gp[eax] = gp[edi] + 0x100;
        gp[edx] = read(0x1ed8a0, gp[eax]);
        gp[ecx] = output + offsetof(Body, up);
        store(0x1ed8a5, gp[ecx], gp[edx]);
        gp[edx] = read(0x1ed8a7, gp[eax] + 4);
        store(0x1ed8aa, gp[ecx] + 4, gp[edx]);
        gp[eax] = read(0x1ed8ad, gp[eax] + 8);
        store(0x1ed8b0, gp[ecx] + 8, gp[eax]);
        gp[ecx] = gp[edi] + 0xf4;
        gp[eax] = read(0x1ed8b9, gp[ecx]);
        gp[edx] = output + offsetof(Body, forward);
        store(0x1ed8be, gp[edx], gp[eax]);
        gp[eax] = read(0x1ed8c0, gp[ecx] + 4);
        store(0x1ed8c3, gp[edx] + 4, gp[eax]);
        gp[ecx] = read(0x1ed8c6, gp[ecx] + 8);
        gp[eax] = read(0x1ed8c9, zero_vector);
        store(0x1ed8ce, gp[edx] + 8, gp[ecx]);
        gp[edx] = gp[eax];
        gp[esi] = read(0x1ed8d3, gp[edx]);
        gp[ecx] = output + offsetof(Body, position);
        store(0x1ed8d8, gp[esp] + 32, gp[ecx]);
        store(0x1ed8dc, gp[ecx], gp[esi]);
        gp[esi] = read(0x1ed8de, gp[edx] + 4);
        store(0x1ed8e1, gp[ecx] + 4, gp[esi]);
        gp[edx] = read(0x1ed8e4, gp[edx] + 8);
        store(0x1ed8e7, gp[ecx] + 8, gp[edx]);
        gp[edx] = read(0x1ed8ea, 0x474ce8);
        store(0x1ed8f0, output + offsetof(Body, direction), 0);
        store(0x1ed8f7, output + offsetof(Body, active), 0, 1);
        store(0x1ed8fb, output + offsetof(Body, attached), 0, 1);
        gp[esi] = read(0x1ed8ff, gp[edx]);
        gp[ecx] = output + offsetof(Body, axis);
        store(0x1ed904, gp[ecx], gp[esi]);
        gp[esi] = read(0x1ed906, gp[edx] + 4);
        store(0x1ed909, gp[ecx] + 4, gp[esi]);
        gp[edx] = read(0x1ed90c, gp[edx] + 8);
        store(0x1ed90f, gp[ecx] + 8, gp[edx]);
        gp[edx] = read(0x1ed912, gp[eax]);
        gp[ecx] = output + offsetof(Body, motion);
        store(0x1ed917, gp[ecx], gp[edx]);
        gp[edx] = read(0x1ed919, gp[eax] + 4);
        store(0x1ed91c, gp[ecx] + 4, gp[edx]);
        gp[eax] = read(0x1ed91f, gp[eax] + 8);
        store(0x1ed922, gp[ecx] + 8, gp[eax]);
    }

    template<class Resolve, class Route> Word controller_mode(Resolve resolve, Route &route) {
        gp[eax] = read(0x1ed925, gp[ebp] + 8);
        s.set(ecx, read(0x1ed928, gp[eax] + 1, 1), 1);
        this->test8(gp[ecx]);
        if (!flags.zf) {
            s.set(ecx, flags.increment(gp[ecx], 1, true), 1);
            store(0x1ed931, gp[eax] + 1, gp[ecx], 1);
        }
        gp[ecx] = flags.increment(read(0x1ed934, gp[eax], 1), 4, true);
        const Word mode = resolve(read(0x1ed938, 0x1edcf4 + gp[ecx] * 4), s.image);
        switch (mode) {
        case 0x1ed93f:
        case 0x1ed94c: {
            const bool platform = mode == 0x1ed93f;
            const Word first = mode;
            reached(platform ? character : vehicle);
            push(first, gp[edi]);
            push(first + 1, gp[ebx]);
            gp[eax] = flags.plus(gp[eax], 16, 4);
            push(first + 5, gp[eax]);
            if (!call<0x1ed880>(first + 6, platform ? 0x1f8710 : 0x202ad0, route)) return first + 11;
            break;
        }
        case 0x1ed959:
            reached(dynamic);
            push(0x1ed959, gp[ebx]);
            gp[eax] = flags.plus(gp[eax], 16, 4);
            push(0x1ed95d, gp[eax]);
            if (!call<0x1ed880>(0x1ed95e, 0x1f4970, route)) return 0x1ed963;
            break;
        case 0x1ed965: {
            reached(timed);
            gp[edx] = read(0x1ed965, 0x51df54);
            gp[ecx] = tick::sx16(read(0x1ed96b, gp[edx] + 2, 2));
            s.xmm[0] = _mm_cvtsi32_ss(s.xmm[0], fp::si(gp[ecx]));
            s.xmm[0] = mul_ss(s.xmm[0], scalar(0x1ed973, 0x456918));
            write_scalar(0x1ed97b, gp[esp] + 20, s.xmm[0]);
            s.fp.push(extended(0x1ed981, gp[esp] + 20));
            const auto ticks = physics_contact_runtime_detail::integer_spill(s.fp.st(0), s.fp.status);
            store(0x1ed985, gp[esp] + 24, ticks);
            s.fp.pop();
            s.set(edx, read(0x1ed989, gp[esp] + 24, 1), 1);
            store(0x1ed98d, gp[eax] + 1, gp[edx], 1);
            gp[eax] = flags.plus(gp[eax], 16, 4);
            push(0x1ed993, gp[ebx]);
            push(0x1ed994, gp[eax]);
            gp[eax] = gp[edi];
            if (!call<0x1ed880>(0x1ed997, 0x1f39d0, route)) return 0x1ed99c;
            break;
        }
        case 0x1ed99e:
            reached(other);
            gp[eax] = flags.plus(gp[eax], 16, 4);
            push(0x1ed9a1, gp[eax]);
            gp[ecx] = gp[edi];
            gp[edx] = gp[ebx];
            if (!call<0x1ed880>(0x1ed9a6, 0x204770, route)) return 0x1ed9ab;
            break;
        default: throw std::runtime_error("Required original solver dispatch target unavailable");
        }
        return 0;
    }

    template<class Resolve, class Route> Word controller(Resolve resolve, Route route) {
        push(0x1ed880, gp[ebp]);
        gp[ebp] = gp[esp];
        gp[esp] = flags.minus(gp[esp] & ~15u, 0x94, 4);
        push(0x1ed88c, gp[ebx]);
        gp[ebx] = gp[eax];
        store(0x1ed88f, gp[ebx] + offsetof(Body, flags), 0);
        push(0x1ed895, gp[esi]);
        push(0x1ed896, gp[edi]);
        gp[edi] = read(0x1ed897, gp[ebp] + 12);
        initial_vectors();
        if (const auto pc = controller_mode(resolve, route)) return pc;
        gp[ecx] = read(0x1ed9ab, gp[ebp] + 8);
        gp[eax] = gp[edi];
        gp[esi] = gp[ebx];
        if (!call<0x1ed880>(0x1ed9b2, 0x1ede00, route)) return 0x1ed9b7;
        gp[esi] = read(0x1ed9b7, gp[edi] + 0x14c);
        this->test32(gp[esi]);
        if (!flags.zf) return 0x1ed9c1;
        gp[eax] = read(0x1eda14, gp[edi] + 8);
        gp[ecx] = read(0x1eda17, gp[eax]);
        gp[ecx] >>= 5;
        flags.logic(gp[ecx] & 1, 1);
        if (!flags.zf) return 0x1eda25;
        {
            const Fields saved(s.memory, gp[esp], 12);
            gp[edi] = pop(0x1edbc1, saved);
            gp[esi] = pop(0x1edbc2, saved);
            gp[ebx] = pop(0x1edbc3, saved);
        }
        gp[esp] = gp[ebp];
        const Fields stack(s.memory, gp[esp], 8);
        gp[ebp] = pop(0x1edbc6, stack);
        pop(0x1edbc7, stack);
        gp[esp] += 8;
        return 0;
    }

    // 121A90. Advance one orientation axis. EBX is angular velocity, ESI
    // is the in/out axis and EDI is its target. All vector and stack
    // aliases remain legal, including the two different snap exits.
    Word finish_step(Word pc) {
        gp[esp] = flags.plus(gp[esp], offsetof(Step, caller), 4);
        return leave(pc, 12);
    }
    Word reset_step(bool initial) {
        const auto first = initial ? ecx : edx;
        const auto second = initial ? edx : eax;
        const auto third = initial ? eax : ecx;
        const auto copy = [&](Word pc, Word source, Word destination) {
            gp[first] = read(pc, source);
            store(pc + 2, destination, gp[first]);
            gp[second] = read(pc + 4, source + 4);
            store(pc + 7, destination + 4, gp[second]);
            gp[third] = read(pc + 10, source + 8);
            store(pc + 13, destination + 8, gp[third]);
        };
        reached(initial ? no_limits : reset);
        gp[third] = read(initial ? 0x121aa4 : 0x121c66, zero_vector);
        copy(initial ? 0x121aa9 : 0x121c6c, gp[third], gp[ebx]);
        copy(initial ? 0x121ab9 : 0x121c7c, gp[edi], gp[esi]);
        return finish_step(initial ? 0x121acc : 0x121c8f);
    }

    bool constrained() {
        s.xmm[0] = _mm_setzero_ps();
        gp[esp] = flags.minus(gp[esp], offsetof(Step, caller), 4);
        const Fields limits(s.memory, gp[esp] + offsetof(Step, speed), 8);
        flags.scalar_compare(s.xmm[0], component(0x121a96, limits, 4), false);
        if (!flags.cf) flags.scalar_compare(s.xmm[0], component(0x121a9d, limits, 0), false);
        return flags.cf;
    }

    void cosine() {
        auto &x = s.xmm;
        {
            const Axes pair(s.memory, gp[edi], gp[esi]);
            x[0] = component(0x121acf, pair.target, 8);
            x[0] = mul_ss(x[0], component(0x121ad4, pair.current, 8));
            x[1] = component(0x121ad9, pair.target, 4);
            x[1] = mul_ss(x[1], component(0x121ade, pair.current, 4));
            x[0] = add_ss(x[0], x[1]);
            x[1] = component(0x121ae7, pair.current, 0);
            x[1] = mul_ss(x[1], component(0x121aeb, pair.target, 0));
            x[0] = add_ss(x[0], x[1]);
        }
        // Keep the upper-limit spill on the in-range path. It commits
        // before the actual cosine and can be rejected independently.
        x[1] = scalar(0x121af3, 0x46a0dc);
        flags.scalar_compare(x[1], x[0], false);
        if (!flags.cf && !flags.zf) {
            x[0] = x[1];
        } else {
            x[2] = scalar(0x121b05, 0x46a0d0);
            flags.scalar_compare(x[0], x[2], false);
            if (!flags.cf && !flags.zf) {
                x[0] = x[2];
            } else {
                flags.scalar_compare(x[1], x[0], false);
                if (!flags.cf && !flags.zf) {
                    write_scalar(0x121b1c, gp[esp], x[1]);
                    return;
                }
                flags.scalar_compare(x[0], x[2], false);
                write_scalar(0x121b26, gp[esp], x[2]);
                if (!flags.cf && !flags.zf) return;
            }
        }
        write_scalar(0x121b2d, gp[esp], x[0]);
    }

    // Compare speed squared with twice the angular distance times
    // acceleration in extended precision before rounding the chosen speed.
    void speed_limit() {
        const auto speed = gp[esp] + offsetof(Step, speed);
        const auto acceleration = gp[esp] + offsetof(Step, acceleration);
        auto &st = s.fp;
        const auto rate = extended(0x121b3a, acceleration);
        st.st(0) = fp::mul(st.st(0), rate);
        st.st(0) = fp::add(st.st(0), st.st(0));
        st.push(extended(0x121b40, speed));
        st.st(0) = fp::mul(st.st(0), extended(0x121b44, speed));
        if (cursor) *cursor = 0x121b48;
        st.push(st.st(1));
        s.compare_and_pop(st.st(1));
        st.pop();
        if (!flags.cf) {
            reached(clamped_speed);
            s.xmm[0] = scalar(0x121b50, speed);
            st.pop();
            write_scalar(0x121b58, speed, s.xmm[0]);
        } else {
            reached(limited_speed);
            st.st(0) = physics_solver_detail::root(st.st(0));
            spill(0x121b62, speed);
        }
    }

    void rotation_axis() {
        const auto axis = gp[esp] + offsetof(Step, axis);
        auto &x = s.xmm;
        {
            const Axes pair(s.memory, gp[edi], gp[esi]);
            x[0] = component(0x121b66, pair.target, 8);
            x[0] = mul_ss(x[0], component(0x121b6b, pair.current, 4));
            x[1] = component(0x121b70, pair.current, 8);
            x[1] = mul_ss(x[1], component(0x121b75, pair.target, 4));
            x[0] = _mm_sub_ss(x[0], x[1]);
            x[1] = component(0x121b7e, pair.target, 8);
            x[1] = mul_ss(x[1], component(0x121b83, pair.current, 0));
        }
        write_scalar(0x121b87, axis, x[0]);
        {
            const Axes pair(s.memory, gp[edi], gp[esi]);
            x[0] = component(0x121b8d, pair.target, 0);
            x[0] = mul_ss(x[0], component(0x121b91, pair.current, 8));
            x[0] = _mm_sub_ss(x[0], x[1]);
            x[1] = component(0x121b9a, pair.target, 0);
            x[1] = mul_ss(x[1], component(0x121b9e, pair.current, 4));
        }
        write_scalar(0x121ba3, axis + 4, x[0]);
        x[0] = scalar(0x121ba9, gp[esi]);
        x[0] = mul_ss(x[0], scalar(0x121bad, gp[edi] + 4));
        x[0] = _mm_sub_ss(x[0], x[1]);
        gp[eax] = axis;
        write_scalar(0x121bba, axis + 8, x[0]);
    }

    // Difference from the desired velocity, followed by its squared
    // length and the available change during this frame.
    void velocity_delta() {
        const auto axis = gp[esp] + offsetof(Step, axis);
        const auto delta = gp[esp] + offsetof(Step, delta);
        const auto speed = gp[esp] + offsetof(Step, speed);
        const auto acceleration = gp[esp] + offsetof(Step, acceleration);
        auto &x = s.xmm;
        x[3] = scalar(0x121bc5, speed);
        {
            const Fields v(s.memory, axis, sizeof(Vector));
            x[1] = component(0x121bcb, v, 4);
            x[0] = component(0x121bd1, v, 0);
            x[2] = component(0x121bd7, v, 8);
        }
        x[1] = mul_ss(x[1], x[3]);
        write_scalar(0x121be1, axis + 4, x[1]);
        x[1] = _mm_sub_ss(x[1], scalar(0x121be7, gp[ebx] + 4));
        x[2] = mul_ss(x[2], x[3]);
        x[4] = x[1];
        x[0] = mul_ss(x[0], x[3]);
        x[4] = mul_ss(x[4], x[1]);
        write_scalar(0x121bfb, axis + 8, x[2]);
        x[2] = _mm_sub_ss(x[2], scalar(0x121c01, gp[ebx] + 8));
        write_scalar(0x121c06, delta + 4, x[1]);
        write_scalar(0x121c0c, axis, x[0]);
        x[0] = _mm_sub_ss(x[0], scalar(0x121c12, gp[ebx]));
        write_scalar(0x121c16, delta + 8, x[2]);
        x[1] = mul_ss(x[0], x[0]);
        write_scalar(0x121c23, delta, x[0]);
        {
            const Fields args(s.memory, gp[esp] + offsetof(Step, duration), 12);
            x[0] = component(0x121c29, args, 0);
            x[0] = mul_ss(x[0], component(0x121c2f, args, 8));
        }
        x[2] = mul_ss(x[2], x[2]);
        x[2] = add_ss(x[2], x[4]);
        x[2] = add_ss(x[2], x[1]);
        x[1] = mul_ss(x[0], x[0]);
        x[1] = mul_ss(x[1], scalar(0x121c48, 0x46a100));
        flags.scalar_compare(x[1], x[2], false);
        write_scalar(0x121c53, speed, x[2]);
        write_scalar(0x121c59, acceleration, x[0]);
    }

    bool advance_velocity() {
        velocity_delta();
        const auto axis = gp[esp] + offsetof(Step, axis);
        if (!flags.cf && !flags.zf) {
            flags.scalar_compare(s.xmm[0], s.xmm[3], false);
            if (!flags.cf && !flags.zf) return false;
            reached(snap);
            gp[eax] = read(0x121c92, axis);
            gp[ecx] = read(0x121c96, axis + 4);
            gp[edx] = gp[ebx];
            store(0x121c9c, gp[edx], gp[eax]);
            gp[eax] = read(0x121c9e, axis + 8);
            store(0x121ca2, gp[edx] + 4, gp[ecx]);
            store(0x121ca5, gp[edx] + 8, gp[eax]);
        } else {
            reached(accelerate);
            auto &st = s.fp;
            st.push(extended(0x121caa, gp[esp] + offsetof(Step, speed)));
            st.st(0) = physics_solver_detail::root(st.st(0));
            st.st(0) = physics_solver_detail::divide(
                extended(0x121cb0, gp[esp] + offsetof(Step, acceleration)), st.st(0));
            const auto advance = [&](Word offset, Word load_delta, Word load_velocity, Word commit) {
                st.push(extended(load_delta, gp[esp] + offsetof(Step, delta) + offset));
                st.st(0) = fp::mul(st.st(0), st.st(1));
                st.st(0) = fp::add(st.st(0), extended(load_velocity, gp[ebx] + offset));
                spill(commit, gp[ebx] + offset);
            };
            advance(0, 0x121cb4, 0x121cba, 0x121cbc);
            advance(4, 0x121cbe, 0x121cc4, 0x121cc7);
            advance(8, 0x121cca, 0x121cd0, 0x121cd3);
            st.pop();
        }
        {
            const Fields updated(s.memory, gp[ebx], sizeof(Vector));
            gp[eax] = field(0x121cd8, updated, 8);
            gp[ecx] = field(0x121cdb, updated, 0);
            gp[edx] = field(0x121cdd, updated, 4);
        }
        store(0x121ce0, axis + 8, gp[eax]);
        gp[eax] = axis;
        store(0x121ce8, axis, gp[ecx]);
        store(0x121cec, axis + 4, gp[edx]);
        return true;
    }

    // Use the installed unit's FSIN/FCOS under the caller's x87 control
    // word. C1 and C2 belong to the instruction, before its single spill.
    template<class Function> void trigonometric(Function fn) {
        std::uint16_t status{};
        s.fp.st(0) = fn(s.fp.st(0), status);
        s.fp.status = (s.fp.status & ~0x600u) | (status & 0x600u);
    }

    // Rodrigues rotation with the game's separate multiplies and sums.
    // Flush X before reloading Y. A combined vector store changes aliases.
    template<class Sine, class Cosine> void rotate_axis(Sine sine, Cosine cosine_fn) {
        auto &x = s.xmm;
        const auto axis = gp[esp] + offsetof(Step, axis);
        const auto angle = gp[esp] + offsetof(Step, speed);
        const auto sin_value = gp[esp] + offsetof(Step, acceleration);
        s.fp.push(extended(0x121d12, angle));
        x[3] = scalar(0x121d16, axis + 8);
        trigonometric(sine);
        {
            const Axes pair(s.memory, axis, gp[esi]);
            x[4] = component(0x121d1e, pair.target, 4);
            x[0] = component(0x121d24, pair.current, 8);
            x[1] = component(0x121d29, pair.current, 4);
            x[5] = component(0x121d2e, pair.target, 0);
            x[2] = component(0x121d34, pair.current, 0);
            x[7] = component(0x121d38, pair.current, 4);
            x[1] = mul_ss(x[1], x[4]);
            x[0] = mul_ss(x[0], x[3]);
            x[0] = add_ss(x[0], x[1]);
            x[1] = component(0x121d49, pair.current, 0);
        }
        x[1] = mul_ss(x[1], x[5]);
        x[0] = add_ss(x[0], x[1]);
        x[1] = scalar(0x121d55, 0x46a0d0);
        x[7] = mul_ss(x[7], x[5]);
        x[2] = mul_ss(x[2], x[3]);
        gp[eax] = gp[esi];
        spill(0x121d67, sin_value);
        s.fp.push(extended(0x121d6b, angle));
        trigonometric(cosine_fn);
        spill(0x121d71, angle);
        {
            const Axes pair(s.memory, angle, gp[esi], 8);
            x[6] = component(0x121d75, pair.target, 0);
            x[1] = _mm_sub_ss(x[1], x[6]);
            x[0] = mul_ss(x[0], x[1]);
            x[1] = component(0x121d83, pair.current, 8);
            x[1] = mul_ss(x[1], x[5]);
            x[1] = _mm_sub_ss(x[1], x[2]);
            x[2] = component(0x121d90, pair.current, 0);
            x[2] = mul_ss(x[2], x[4]);
            x[2] = _mm_sub_ss(x[2], x[7]);
            x[7] = component(0x121d9c, pair.current, 0);
            x[7] = mul_ss(x[7], x[6]);
            x[6] = component(0x121da4, pair.current, 4);
            x[5] = mul_ss(x[5], x[0]);
            x[7] = add_ss(x[7], x[5]);
            x[5] = component(0x121db1, pair.current, 8);
            x[6] = mul_ss(x[6], x[3]);
            x[5] = mul_ss(x[5], x[4]);
            x[6] = _mm_sub_ss(x[6], x[5]);
            x[5] = component(0x121dc2, pair.target, 4);
            x[6] = mul_ss(x[6], x[5]);
            x[7] = _mm_sub_ss(x[7], x[6]);
            x[6] = component(0x121dd0, pair.target, 0);
        }
        write_scalar(0x121dd6, gp[esi], x[7]);
        {
            const Fields yz(s.memory, gp[esi] + 4, 8);
            x[7] = component(0x121dda, yz, 0);
            x[1] = mul_ss(x[1], x[5]);
            x[7] = mul_ss(x[7], x[6]);
            x[4] = mul_ss(x[4], x[0]);
            x[7] = add_ss(x[7], x[4]);
            x[7] = _mm_sub_ss(x[7], x[1]);
            x[1] = component(0x121df3, yz, 4);
        }
        x[1] = mul_ss(x[1], x[6]);
        x[3] = mul_ss(x[3], x[0]);
        x[1] = add_ss(x[1], x[3]);
        x[2] = mul_ss(x[2], x[5]);
        x[1] = _mm_sub_ss(x[1], x[2]);
        write_scalar(0x121e0c, gp[esi] + 4, x[7]);
        write_scalar(0x121e11, gp[esi] + 8, x[1]);
    }

    template<class Child> bool axis_call(Word pc, Word target, Child child) {
        push(pc, pc + 5);
        this->enter(target, child);
        return admitted<0x121a90>(s, cursor);
    }
    template<class Angle, class Normalize, class Sine, class Cosine>
    Word step(Angle angle, Normalize normalize, Sine sine, Cosine cosine_fn) {
        if (!constrained()) return reset_step(true);
        cosine();
        s.fp.push(extended(0x121b32, gp[esp]));
        if (!axis_call(0x121b35, 0x32ccd8, angle)) return 0x121b3a;
        speed_limit();
        rotation_axis();
        if (!axis_call(0x121bc0, 0x30bd0, normalize)) return 0x121bc5;
        if (!advance_velocity()) return reset_step(false);
        if (!axis_call(0x121cf0, 0x30bd0, normalize)) return 0x121cf5;
        auto &speed = s.xmm[0];
        speed = mul_ss(speed, scalar(0x121cf5, gp[esp] + offsetof(Step, duration)));
        const bool moving = nonzero(speed, scalar(0x121cfb, 0x46a0e8));
        write_scalar(0x121d06, gp[esp] + offsetof(Step, speed), speed);
        if (moving) {
            reached(rotate);
            rotate_axis(sine, cosine_fn);
            if (!axis_call(0x121e16, 0x30bd0, normalize)) return 0x121e1b;
        } else reached(no_rotation);
        return finish_step(0x121e1e);
    }
};

template<class State, class Operation>
struct Recording : Frame<State> {
    Operation execute;
    void run() { if (const auto pc = execute(*this)) throw native_move_queries::Resume{pc}; }
};

template<Word Entry, class State, class Reference, class... Children>
Word bridge(State &s, Reference reference, Children... children) {
    static const bool disabled = native_small_queries_detail::flag("HALO2_REFERENCE_UPDATE_AXES");
    static const bool verify = native_small_queries_detail::flag("HALO2_VERIFY_UPDATE_AXES");
    Word *cursor;
    if (disabled || !admitted<Entry>(s, cursor)) return none;
    const auto operation = [&](Frame<State> &frame) {
        if constexpr (Entry == 0x121a90) return frame.step(children...);
        if constexpr (Entry == 0x1ed880) return frame.controller(children...);
        if constexpr (Entry == 0x1ede00) return frame.controller_direction(children...);
        if constexpr (Entry == 0x1f9bf0) return frame.direction();
        if constexpr (Entry == 0x1f46d0) return frame.dynamic_direction();
    };
    if (!verify) {
        Frame<State> frame(s, cursor, nullptr);
        return operation(frame);
    }
    static native_small_queries_detail::VerifySummary total(
        Entry == 0x121a90 ? "Orientation axis" : Entry == 0x1ed880 ? "Controller result" :
        Entry == 0x1ede00 ? "Controller direction" : Entry == 0x1f9bf0 ? "Ground direction" : "Dynamic direction");
    try {
        tick::execute(s, cursor, true, total.hit, total.calls, total, reference,
            [&](State &state, Word *pc, tick::Trace<State> *record) {
                return Recording<State, decltype(operation)>{{state, pc, record}, operation};
            });
    } catch (native_move_queries::Resume continuation) {
        return continuation.pc;
    }
    return 0;
}
} // namespace halo2::native_update_axes
