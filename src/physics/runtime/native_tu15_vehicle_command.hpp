#pragma once

// TU1.5 LiveSupport vehicle commands. In particular, LiveSupport FSTP
// uses a scalar spill without the particle unit's logical C1 update.
#include "physics/runtime/native_tu15_move_contacts.hpp"

namespace halo2::native_vehicle_command {
using namespace native_object_tick_detail::boundary;
using Word = std::uint32_t;
using native_move_contacts::admitted;
namespace fp_math = physics_world_runtime_detail;
constexpr Word none = 0xffffffffu;

template<Word Entry, Word End, class State, class Route>
struct Commands : native_object_motion_tail::MotionCall<State, Route> {
    using Base = native_object_motion_tail::MotionCall<State, Route>;
    using Base::Base;
    using Base::s;
    using Base::gp;
    using Base::flags;
    using Base::at;
    using Base::read;
    using Base::load;
    using Base::slot;
    using Base::scalar;
    using Base::write_scalar;
    using Base::extend;
    using Base::store;
    using Base::save;
    using Base::push;
    using Base::pop;
    using Base::finish;
    struct Resume { Word pc; };
    bool in_child{};

    void child(Word site, Word target) {
        push(site, site + 5);
        this->enter(target, [&](State& state) {
            in_child = true;
            this->route(state, target, site);
            in_child = false;
        });
        if (!admitted<Entry, End>(s, this->cursor)) throw Resume{site + 5};
    }
    void compare(Word site, Word retire) {
        at(site);
        s.flags = flags;
        s.compare_and_pop(s.fp.st(1));
        flags = s.flags;
        at(retire);
        (void)s.fp.st(0);
        s.fp.pop();
    }
    void absolute(Word from, Word to, Word offset) {
        extend(from, gp[ecx] + offset);
        at(to - 2);
        s.fp.st(0) = std::fabs(s.fp.st(0));
        at(to);
        save(to, offset, std::bit_cast<Word>(fp_math::spill(s.fp.st(0))));
        s.fp.pop();
    }
    void perpendicular() {
        auto& x = s.xmm;
        gp[esp] = flags.minus(gp[esp], 12, 4);
        absolute(0x11f9c3, 0x11f9c7, 0);
        absolute(0x11f9ca, 0x11f9cf, 4);
        absolute(0x11f9d3, 0x11f9d8, 8);
        extend(0x11f9dc, gp[esp]);
        x[0] = scalar(0x11f9df, gp[esp] + 8);
        extend(0x11f9e5, gp[esp] + 4);
        compare(0x11f9e9, 0x11f9eb);
        // Fetch the remaining components only as the chosen branch needs
        // them. The input and output vectors are allowed to overlap.
        if (!flags.cf) flags.scalar_compare(x[0], scalar(0x11f9ef, gp[esp]), false);
        Word end = 0x11fa0f;
        if (!flags.cf) {
            x[0] = _mm_setzero_ps();
            write_scalar(0x11f9f8, gp[eax], x[0]);
            gp[edx] = load(0x11f9fc, gp[ecx] + 8);
            store(0x11f9ff, gp[eax] + 4, 4, gp[edx]);
            x[0] = _mm_sub_ss(x[0], scalar(0x11fa02, gp[ecx] + 4));
            write_scalar(0x11fa07, gp[eax] + 8, x[0]);
        } else {
            flags.scalar_compare(x[0], scalar(0x11fa10, gp[esp] + 4), false);
            x[0] = _mm_setzero_ps();
            x[1] = x[0];
            if (!flags.cf) {
                x[1] = _mm_sub_ss(x[1], scalar(0x11fa1d, gp[ecx] + 8));
                write_scalar(0x11fa22, gp[eax], x[1]);
                write_scalar(0x11fa26, gp[eax] + 4, x[0]);
                gp[ecx] = load(0x11fa2b, gp[ecx]);
                store(0x11fa2d, gp[eax] + 8, 4, gp[ecx]);
                end = 0x11fa33;
            } else {
                gp[edx] = load(0x11fa34, gp[ecx] + 4);
                store(0x11fa37, gp[eax], 4, gp[edx]);
                x[1] = _mm_sub_ss(x[1], scalar(0x11fa39, gp[ecx]));
                write_scalar(0x11fa3d, gp[eax] + 4, x[1]);
                write_scalar(0x11fa42, gp[eax] + 8, x[0]);
                end = 0x11fa4a;
            }
        }
        gp[esp] = flags.plus(gp[esp], 12, 4);
        finish(end);
    }
    template<class Cosine> void tipped(Cosine cosine) {
        gp[ecx] = load(0xf8320, 0x4ecbd0);
        extend(0xf8326, 0x41c4cc);
        gp[edx] = load(0xf832c, gp[ecx] + 0x44);
        gp[ecx] = load(0xf832f, 0x4ecc1c);
        gp[eax] = flags.logic(gp[eax] & 0xffff, 4) * 3;
        gp[eax] = load(0xf833d, gp[edx] + gp[eax] * 4 + 8);
        gp[edx] = load(0xf8341, gp[ecx] + 0xf4);
        const auto offset = fp_math::ext(std::bit_cast<float>(load(0xf8347, gp[edx] + 0x70)));
        s.fp.st(0) = fp_math::sub(s.fp.st(0), offset);
        at(0xf834a);
        std::uint16_t status;
        s.fp.st(0) = cosine(s.fp.st(0), status);
        s.fp.status = (s.fp.status & ~0x600u) | (status & 0x600u);
        extend(0xf834c, gp[eax] + 0x84);
        at(0xf8352);
        std::swap(s.fp.st(0), s.fp.st(1));
        compare(0xf8354, 0xf8356);
        if (flags.cf || flags.zf) {
            set_low_byte(gp[eax], flags.logic(0, 1));
            finish(0xf835f);
        } else {
            set_low_byte(gp[eax], 1);
            finish(0xf835c);
        }
    }

    // Keep the per-field widths and order. A source store observer may
    // interrupt any single update, including a halfword inside the arrays.
    void clear_motion() {
        const auto base = gp[esi];
        store(0xf0f34, base + 0x34a, 1, 0);
        store(0xf0f3a, base + 0x348, 2, 0);
        for (Word i = 0; i != 6; ++i) store(0xf0f41 + i * 6, base + 0x34b + i, 1, 0);
        for (Word i = 0; i != 5; ++i) store(0xf0f65 + i * 6, base + 0x384 + i, 1, 0);
        store(0xf0f83, base + 0x38e, 2, 0);
        store(0xf0f8a, base + 0x351, 1, 0xff);
        constexpr Word channels[]{0x354, 0x358, 0x35c, 0x334, 0x338, 0x360, 0x364,
                                  0x368, 0x36c, 0x374, 0x370, 0x378, 0x37c};
        for (Word i = 0; i != std::size(channels); ++i)
            write_scalar(0xf0f91 + i * 8, base + channels[i], s.xmm[0]);
        store(0xf0ff9, base + 0x38c, 1, 0xfe);
        write_scalar(0xf1000, base + 0x380, s.xmm[0]);
        gp[ebx] = flags.logic(none, 4);
        store(0xf100b, base + 0x38b, 1, low_byte(gp[ebx]));
        gp[edx] = flags.logic(0, 4);
        gp[edi] = base + 0x398;
        store(0xf1019, gp[edi], 4, 0);
        store(0xf101b, gp[edi] + 4, 4, 0);
        gp[edi] = base + 0x390;
        store(0xf1024, gp[edi], 4, 0);
        store(0xf1026, gp[edi] + 4, 4, 0);
        store(0xf1029, base + 0x3ac, 4, gp[ecx]);
        const auto bits = read(0xf102f, base + 0x349, 1);
        store(0xf102f, base + 0x349, 1, flags.logic(bits | 1, 1));
    }
    void clear_handles() {
        const auto base = gp[esi];
        constexpr Word handles[]{0x3b8, 0x3bc, 0x3c8, 0x3c0, 0x3cc, 0x400};
        for (Word i = 0; i != std::size(handles); ++i)
            store(0xf1041 + i * 6, base + handles[i], 4, gp[ebx]);
        for (Word i = 0; i != 12; ++i)
            store(0xf1065 + i * 7, base + 0x404 + i * 2, 2, gp[ebx]);
        gp[eax] = base + 0x41c;
        gp[ecx] = 3;
        do {
            store(0xf10c4, gp[eax], 2, gp[ebx]);
            store(0xf10c7, gp[eax] + 2, 2, gp[ebx]);
            gp[eax] = flags.plus(gp[eax], 4, 4);
            gp[ecx] = flags.increment(gp[ecx], 4, true);
        } while (!flags.zf);
    }
    void reset() {
        s.xmm[0] = _mm_setzero_ps();
        gp[eax] = slot(0xf0f13, 4);
        gp[edx] = load(0xf0f17, 0x4ecbd0);
        gp[edx] = load(0xf0f1d, gp[edx] + 0x44);
        gp[ecx] = flags.logic(gp[eax] & 0xffff, 4);
        push(0xf0f28, gp[ebx]);
        gp[ecx] *= 3;
        push(0xf0f2c, gp[esi]);
        gp[esi] = load(0xf0f2d, gp[edx] + gp[ecx] * 4 + 8);
        gp[ecx] = flags.logic(0, 4);
        push(0xf0f33, gp[edi]);
        clear_motion();
        gp[ecx] = gp[esi] + 0x3d0;
        child(0xf103c, 0xbbf20);
        clear_handles();
        gp[edi] = pop(0xf10d1);
        gp[esi] = pop(0xf10d2);
        gp[ebx] = pop(0xf10d3);
        finish(0xf10d4, 4);
    }
    Word index(Word tag) { return flags.shift(flags.logic(tag & 0xffff, 4), 4, 4); }
    void try_animation(bool fallback) {
        const Word pc = fallback ? 0xf11bc : 0xf1181;
        push(pc, 0);
        push(pc + 2, 0);
        push(pc + 4, fallback ? 0x400000c : 0x700005c);
        push(pc + 9, 0x7000101);
        push(pc + 14, 0x7000101);
        push(pc + 19, 0x7000001);
        push(pc + 24, gp[ebx]);
        gp[eax] = flags.logic(0, 4);
        child(pc + 27, 0x111b10);
    }
    bool initialize() {
        gp[eax] = flags.logic(0, 4);
        push(0xf1136, gp[ebx]);
        store(0xf1137, gp[esi] + 0x3a0, 4, gp[ecx]);
        store(0xf113d, gp[esi] + 0x3a4, 4, gp[ecx]);
        store(0xf1143, gp[esi] + 0x3a8, 4, 0);
        store(0xf1149, gp[esi] + 0x3b0, 4, 0);
        store(0xf114f, gp[esi] + 0x3b4, 4, 0);
        child(0xf1155, 0xf0f10);
        flags.logic(read(0xf115a, gp[ebp] + 0x2ac, 1) & 1, 1);
        if (!flags.zf) {
            push(0xf1163, gp[ebx]);
            set_low_byte(gp[edx], 1);
            child(0xf1166, 0xbbbc0);
        }
        gp[eax] = load(0xf116b, 0x4ecbd0);
        gp[ecx] = load(0xf1170, gp[eax] + 0x44);
        gp[edx] = load(0xf1173, gp[ecx] + gp[edi] + 8);
        flags.minus(read(0xf1177, gp[edx] + 0x12a, 2), none, 2);
        if (!flags.zf) {
            try_animation(false);
            flags.logic(low_byte(gp[eax]), 1);
            if (!flags.zf) {
                gp[edi] = Base::signed_short(read(0xf11a5, gp[esi] + 0x12a, 2));
                gp[edi] = flags.plus(gp[edi], gp[esi], 4);
                child(0xf11ae, 0x1d6200);
                return true;
            }
            try_animation(true);
        }
        set_low_byte(gp[eax], 1);
        return false;
    }
    void create() {
        push(0xf10e0, gp[ebx]);
        gp[ebx] = slot(0xf10e1, 8);
        push(0xf10e5, gp[ebp]);
        push(0xf10e6, gp[esi]);
        gp[eax] = flags.logic(gp[ebx] & 0xffff, 4);
        push(0xf10ee, gp[edi]);
        gp[edi] = gp[eax] * 3;
        gp[eax] = load(0xf10f2, 0x4ecbd0);
        gp[ecx] = load(0xf10f7, gp[eax] + 0x44);
        gp[edi] = flags.shift(gp[edi], 2, 4);
        gp[esi] = load(0xf10fd, gp[ecx] + gp[edi] + 8);
        gp[edx] = load(0xf1101, gp[esi]);
        gp[ecx] = load(0xf1103, 0x4f0414);
        gp[edx] = index(gp[edx]);
        gp[ebp] = load(0xf1112, gp[edx] + gp[ecx] + 8);
        gp[edx] = index(load(0xf1116, gp[ebp] + 0x38));
        gp[edx] = load(0xf1122, gp[edx] + gp[ecx] + 8);
        gp[ecx] = flags.logic(none, 4);
        set_low_byte(gp[eax], flags.logic(0, 1));
        flags.minus(load(0xf112b, gp[edx] + 0x24), gp[ecx], 4);
        const bool attached = !flags.zf && initialize();
        gp[edi] = pop(attached ? 0xf11b3 : 0xf11de);
        gp[esi] = pop(attached ? 0xf11b4 : 0xf11df);
        gp[ebp] = pop(attached ? 0xf11b5 : 0xf11e0);
        if (attached) set_low_byte(gp[eax], 1);
        gp[ebx] = pop(attached ? 0xf11b8 : 0xf11e1);
        finish(attached ? 0xf11b9 : 0xf11e2, 12);
    }
    template<class Cosine> Word run(Cosine cosine) {
        if (!admitted<Entry, End>(s, this->cursor)) return none;
        load();
        try {
            if constexpr (Entry == 0x11f9c0) perpendicular();
            else if constexpr (Entry == 0xf8320) tipped(cosine);
            else if constexpr (Entry == 0xf0f10) reset();
            else if constexpr (Entry == 0xf10e0) create();
            else static_assert(Entry == 0, "Unknown TU1.5 vehicle command");
        } catch (Resume resumed) {
            return resumed.pc;
        } catch (...) {
            if (!in_child) { s.gp = gp; s.flags = flags; }
            throw;
        }
        return 0;
    }
};

template<Word Entry, Word End, class State, class Route, class Cosine>
Word bridge(State& state, Route route, Cosine cosine) {
    static const bool disabled = native_small_queries_detail::flag("HALO2_REFERENCE_VEHICLE_COMMAND");
    if (disabled) return none;
    return Commands<Entry, End, State, Route>{state, nullptr, nullptr, route}.run(cosine);
}
} // namespace halo2::native_vehicle_command
