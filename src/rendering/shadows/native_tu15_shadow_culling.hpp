#pragma once
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
#include "halo2/detail/native_frame_accounting.hpp"
#endif

#include "rendering/renderer/native_tu15_render_table_access.hpp"
#include "physics/runtime/native_tu15_move_unit.hpp"

namespace halo2::native_shadow_culling {
using native_render_table::Word;
using native_move_unit::sum;
using native_move_unit::product;
using enum native_object_tick_detail::boundary::Register;
using Byte = std::uint8_t;
constexpr Word negative_one = 0x46a0dc;

inline bool reference() {
    static const bool disabled = [] {
        const auto* value = std::getenv("HALO2_REFERENCE_SHADOW_CULLING");
        return value && *value;
    }();
    return disabled;
}

// The unrolled four-point loop and its scalar tail have separate observer
// PCs. Each axis has two independent tests and can update both limits.
struct BoundsSites {
    Word lower, check_lower, lower_value, save_lower;
    Word upper_value, check_upper, new_upper, save_upper;
};
constexpr BoundsSites updates[]{
    {0x122150, 0x122154, 0x12215a, 0x12215d, 0x12215f, 0x122164, 0x12216a, 0x12216d},
    {0x122170, 0x122175, 0x12217b, 0x12217e, 0x122181, 0x122186, 0x12218c, 0x12218f},
    {0x122192, 0x122197, 0x12219d, 0x1221a0, 0x1221a3, 0x1221a8, 0x1221ae, 0x1221b1},
    {0x1221b4, 0x1221b8, 0x1221be, 0x1221c1, 0x1221c3, 0x1221c8, 0x1221ce, 0x1221d1},
    {0x1221d4, 0x1221d9, 0x1221df, 0x1221e2, 0x1221e5, 0x1221ea, 0x1221f0, 0x1221f3},
    {0x1221f6, 0x1221fb, 0x122200, 0x122202, 0x122205, 0x122209, 0x12220f, 0x122211},
    {0x122214, 0x122218, 0x12221e, 0x122221, 0x122223, 0x122228, 0x12222e, 0x122231},
    {0x122234, 0x122239, 0x12223f, 0x122242, 0x122245, 0x12224a, 0x122250, 0x122253},
    {0x122256, 0x12225b, 0x122261, 0x122264, 0x122267, 0x12226c, 0x122272, 0x122275},
    {0x122278, 0x12227c, 0x122282, 0x122285, 0x122287, 0x12228c, 0x122292, 0x122295},
    {0x122298, 0x12229d, 0x1222a3, 0x1222a6, 0x1222a9, 0x1222ae, 0x1222b4, 0x1222b7},
    {0x1222ba, 0x1222bf, 0x1222c5, 0x1222c8, 0x1222cb, 0x1222d0, 0x1222d6, 0x1222d9},
    {0x1222f4, 0x1222f8, 0x1222fe, 0x122301, 0x122303, 0x122308, 0x12230e, 0x122311},
    {0x122314, 0x122319, 0x12231f, 0x122322, 0x122325, 0x12232a, 0x122330, 0x122333},
    {0x122336, 0x12233b, 0x122340, 0x122342, 0x122345, 0x122349, 0x12234f, 0x122351},
};

template<class State> struct Frame : native_render_table::Access<State> {
    using Base = native_render_table::Access<State>;
    using Base::Base;
    using Base::s;
    using Base::gp;
    using Base::flags;
    using Base::at;
    using Base::store;
    using Base::push;
    using Base::pop;
    using Base::finish;
    using Base::admitted;
    Word& sp = gp[esp];
    decltype(State::xmm)& x = s.xmm;

    Word word(Word pc, Word address) const {
        at(pc);
        if (const auto value = this->template fields<Word>(address)) {
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
            execution_accounting::RequiredCall::copied(s.memory, address, sizeof(Word));
#endif
            return *value;
        }
        return physics_step_detail::r(s.memory, address, 4);
    }
    Word byte(Word pc, Word address) const { return this->read(pc, address, 1); }
    Word slot(Word pc, Word offset) const { return word(pc, sp + offset); }
    void save(Word pc, Word offset, Word value) { store(pc, sp + offset, value); }
    void save_byte(Word pc, Word offset, Word value) { store(pc, sp + offset, Byte(value), 1); }
    bool low(Word reg, Word pc, Word address) {
        s.set(reg, byte(pc, address), 1, 0);
        return flags.logic(Byte(gp[reg]), 1) != 0;
    }
    static __m128 scalar(Word value) { return _mm_set_ss(std::bit_cast<float>(value)); }
    __m128 real(Word pc, Word address) const { return scalar(word(pc, address)); }
    __m128 local(Word pc, Word offset) const { return real(pc, sp + offset); }
    void publish(Word pc, Word address, __m128 value) {
        store(pc, address, std::bit_cast<Word>(_mm_cvtss_f32(value)));
    }
    void spill(Word pc, Word offset, __m128 value) { publish(pc, sp + offset, value); }
    bool above(__m128 left, __m128 right) {
        flags.scalar_compare(left, right, false);
        return !flags.cf && !flags.zf;
    }
    bool distinct(__m128 left, __m128 right) {
        flags.scalar_compare(left, right, true);
        s.set(eax, flags.bits() | 2, 1, 8);
        flags.logic((gp[eax] >> 8) & 0x44, 1);
        return flags.pf;
    }
    bool less(Word a, Word b) {
        flags.minus(a, b, 4);
        return flags.sf != flags.of;
    }
    bool positive(Word value) {
        flags.logic(value, 4);
        return !flags.zf && !flags.sf;
    }

    // 122130 expands min/max pairs in x, y, z order. Reload immediately
    // before publishing because the points and output may overlap.
    void include_point(Word bounds, Word point, Word& value, const BoundsSites* sites) {
        for (Word axis = 0; axis < 3; ++axis) {
            const auto& pc = sites[axis];
            const Word input = point + axis * 4, pair = bounds + axis * 8;
            x[0] = real(pc.lower, pair);
            if (above(x[0], real(pc.check_lower, input))) {
                value = word(pc.lower_value, input);
                store(pc.save_lower, pair, value);
            }
            x[0] = real(pc.upper_value, input);
            if (above(x[0], real(pc.check_upper, pair + 4))) {
                value = word(pc.new_upper, input);
                store(pc.save_upper, pair + 4, value);
            }
        }
    }

    bool expand_bounds() {
        if (reference() || !admitted(0x122130, 0x12235c)) return false;
        auto& [bounds, cursor, count, points, stack, value, groups, consumed] = gp;
        push(0x122130, groups);
        push(0x122131, consumed);
        consumed = flags.logic(0, 4);
        if (!less(count, 4)) {
            groups = flags.right(count - 4, 2, 4, false);
            groups = flags.increment(groups, 4, false);
            cursor = points + 20;
            consumed = groups * 4;
            push(0x12214e, value);
            do {
                for (Word i = 0; i < 4; ++i)
                    include_point(bounds, cursor - 20 + 12 * i, value, updates + i * 3);
                cursor = flags.plus(cursor, 48, 4);
                groups = flags.increment(groups, 4, true);
            } while (!flags.zf);
            value = pop(0x1222e6);
        }
        if (less(consumed, count)) {
            cursor = points + 12 * consumed + 8;
            count = flags.minus(count, consumed, 4);
            do {
                include_point(bounds, cursor - 8, groups, updates + 12);
                cursor = flags.plus(cursor, 12, 4);
                count = flags.increment(count, 4, true);
            } while (!flags.zf);
        }
        consumed = pop(0x12235a);
        groups = pop(0x12235b);
        finish(0x12235c);
        return true;
    }

    template<unsigned Width> void copy(Word pc) {
        while (gp[ecx]) {
            const Word value = this->read(pc, gp[esi], Width);
            store(pc, gp[edi], value, Width);
            const Word delta = (s.other_flags & 0x400) ? 0u - Width : Width;
            gp[esi] += delta;
            gp[edi] += delta;
            --gp[ecx];
        }
    }

    // 1681C0 builds two oppositely directed clipping planes. The first
    // receives the epsilon-limited camera offset. Keep the frame copies
    // and order of each plane's dot product, including the REP transfer.
    void initialize() {
        auto& [address, camera, bounds, plane, stack, count, value, destination] = gp;
        sp = flags.minus(sp, 0x1ec, 4);
        camera = slot(0x1681c6, 0x1f0);
        const bool enabled = low(eax, 0x1681cd, camera + 0x84);
        push(0x1681d5, plane);
        push(0x1681d6, count);
        count = slot(0x1681d7, 0x204);
        push(0x1681de, value);
        push(0x1681df, destination);
        save_byte(0x1681e0, 0x13, 1);
        address = (enabled || low(eax, 0x1681e7, camera + 0x85)) ? 1 : flags.logic(0, 4);
        s.set(edx, byte(0x1681fa, sp + 0x220), 1, 0);
        s.set(edx, flags.logic(Byte(bounds) & address, 1), 1, 0);
        address = word(0x168203, 0x474d40);
        value = word(0x168208, address);
        save_byte(0x16820a, 0x220, bounds);
        bounds = slot(0x168211, 0x218);
        store(0x168218, bounds, value);
        value = word(0x16821a, address + 4);
        x[5] = real(0x16821d, 0x46a5a0);
        store(0x168225, bounds + 4, value);
        value = word(0x168228, address + 8);
        store(0x16822b, bounds + 8, value);
        value = word(0x16822e, address + 12);
        store(0x168231, bounds + 12, value);
        value = word(0x168234, address + 16);
        store(0x168237, bounds + 16, value);
        address = word(0x16823a, address + 20);
        store(0x16823d, bounds + 20, address);
        x[0] = real(0x168240, camera + 0xb0);
        x[0] = sum(x[0], local(0x168248, 0x204));
        bounds = flags.logic(0, 4);
        const bool below_floor = above(x[5], x[0]);
        for (Word i = 0; i < 4; ++i) save(0x168256 + i * 4, 0x4c + i * 4, bounds);
        if (!below_floor) x[5] = x[0];

        x[0] = real(0x16826b, camera + 0xe8);
        x[3] = real(0x168273, camera + 0xec);
        x[4] = real(0x16827b, camera + 0xe4);
        address = camera + 0x54;
        bounds = address;
        value = word(0x168288, bounds);
        save(0x16828a, 0x28, value);
        value = word(0x16828e, bounds + 4);
        bounds = word(0x168291, bounds + 8);
        save(0x168294, 0x2c, value);
        x[1] = local(0x168298, 0x2c);
        x[0] = product(x[0], x[1]);
        save(0x1682a2, 0x30, bounds);
        x[2] = local(0x1682a6, 0x30);
        x[3] = product(x[3], x[2]);
        x[0] = sum(x[0], x[3]);
        x[3] = local(0x1682b4, 0x28);
        x[4] = product(x[4], x[3]);
        x[0] = sum(x[0], x[4]);
        x[4] = _mm_setzero_ps();
        value = slot(0x1682c5, 0x208);
        x[6] = _mm_sub_ss(x[4], x[3]);
        x[3] = _mm_sub_ss(x[4], x[1]);
        x[1] = _mm_sub_ss(x[4], x[2]);
        spill(0x1682e1, 0x30, x[1]);
        x[1] = sum(_mm_sub_ss(x[4], x[0]), x[5]);
        x[5] = real(0x1682f2, camera + 0xb4);

        x[0] = x[4];
        x[0] = _mm_sub_ss(x[0], real(0x1682fd, address));
        spill(0x168301, 0x14, x[0]);
        x[0] = x[4];
        x[0] = _mm_sub_ss(x[0], real(0x16830a, address + 4));
        spill(0x16830f, 0x18, x[0]);
        bounds = slot(0x168315, 0x18);
        spill(0x168319, 0x2c, x[3]);
        x[3] = real(0x16831f, camera + 0xbc);
        x[0] = x[4];
        x[0] = _mm_sub_ss(x[0], real(0x16832a, address + 8));
        address = slot(0x16832f, 0x14);
        spill(0x168333, 0x1c, x[0]);
        x[0] = real(0x168339, camera + 0xb8);
        camera = flags.shift(count * 3, 2, 4);
        save(0x168348, 0x38, address);
        address = slot(0x16834c, 0x1c);
        save(0x168350, 0x3c, bounds);
        bounds = camera;
        spill(0x168356, 0x34, x[1]);
        x[1] = local(0x16835c, 0x3c);
        x[0] = product(x[0], x[1]);
        camera = flags.right(camera, 2, 4, false);
        save(0x168369, 0x40, address);
        x[2] = local(0x16836d, 0x40);
        x[3] = product(x[3], x[2]);
        x[0] = sum(x[0], x[3]);
        x[3] = local(0x16837b, 0x38);
        destination = sp + 0x7c;
        copy<4>(0x168385);
        x[5] = product(x[5], x[3]);
        x[0] = sum(x[0], x[5]);
        x[5] = _mm_sub_ss(x[4], x[3]);
        x[3] = _mm_sub_ss(x[4], x[1]);
        x[1] = _mm_sub_ss(x[4], x[2]);
        spill(0x1683a4, 0x40, x[1]);
        camera = bounds;
        x[1] = x[4];
        camera = flags.logic(camera & 3, 4);
        x[1] = _mm_sub_ss(x[1], x[0]);
        spill(0x1683b6, 0x28, x[6]);
        spill(0x1683bc, 0x38, x[5]);
        spill(0x1683c2, 0x3c, x[3]);
        spill(0x1683c8, 0x44, x[1]);
        copy<1>(0x1683ce);
        x[6] = real(0x1683d0, 0x46a30c);
        plane = flags.logic(0, 4);
        save(0x1683da, 0x20, plane);
    }

    // The first point of each batch and the scalar tail accumulate x,z,y.
    // The three middle points accumulate y,x,z with a different product
    // operand order. Rounding and even NaN selection can differ.
    bool first_point(Word pc, Word point, Word plane) {
        x[0] = real(pc, point);
        x[0] = product(x[0], real(pc + 5, plane));
        x[1] = real(pc + 9, point + 8);
        x[1] = product(x[1], real(pc + 14, plane + 8));
        x[0] = sum(x[0], x[1]);
        x[1] = real(pc + 23, plane + 4);
        x[1] = product(x[1], real(pc + 28, point + 4));
        x[0] = sum(x[0], x[1]);
        x[0] = _mm_sub_ss(x[0], real(pc + 36, plane + 12));
        return above(x[0], x[6]);
    }

    bool next_point(Word pc, Word point, Word plane) {
        x[0] = real(pc, point + 4);
        x[0] = product(x[0], real(pc + 5, plane + 4));
        x[1] = real(pc + 10, point);
        x[1] = product(x[1], real(pc + 15, plane));
        x[0] = sum(x[0], x[1]);
        x[1] = real(pc + 23, point + 8);
        x[1] = product(x[1], real(pc + 28, plane + 8));
        x[0] = sum(x[0], x[1]);
        x[0] = _mm_sub_ss(x[0], real(pc + 37, plane + 12));
        return above(x[0], x[6]);
    }

    void classify(Word count, Word plane) {
        auto& point = gp[eax];
        auto& inside = gp[edx];
        auto& index = gp[esi];
        auto& limit = gp[edi];
        index = flags.logic(0, 4);
        if (!less(count, 4)) {
            limit = count - 3;
            point = sp + 0x80;
            do {
                inside = first_point(0x168430, point - 4, plane) ? 1 : flags.logic(0, 4);
                for (Word i = 0; i < 3; ++i) {
                    const Word pc = 0x168467 + 60 * i;
                    const bool next = next_point(pc, point + 8 + 12 * i, plane);
                    save_byte(pc + 45, 0x5c + index + i, inside);
                    inside = next ? 1 : flags.logic(0, 4);
                }
                save_byte(0x16851b, 0x5f + index, inside);
                index = flags.plus(index, 4, 4);
                point = flags.plus(point, 48, 4);
            } while (less(index, limit));
        }
        if (less(index, count)) {
            point = sp + 0x80 + 12 * index;
            do {
                inside = first_point(0x168540, point - 4, plane) ? 1 : flags.logic(0, 4);
                save_byte(0x168577, 0x5c + index, inside);
                index = flags.increment(index, 4, false);
                point = flags.plus(point, 12, 4);
            } while (less(index, count));
        }
    }

    // A straddling segment moves only its outside endpoint. The denominator
    // is tested with UCOMISS/LAHF, so an unordered result still divides.
    void intersect(Word y, Word plane, Byte first_inside) {
        x[5] = real(0x1685cd, y + 8);
        x[3] = real(0x1685d2, y + 16);
        x[5] = _mm_sub_ss(x[5], real(0x1685d7, y - 4));
        x[3] = _mm_sub_ss(x[3], real(0x1685dc, y + 4));
        x[2] = real(0x1685e1, y + 12);
        x[2] = _mm_sub_ss(x[2], real(0x1685e6, y));
        x[1] = x[5];
        x[1] = product(x[1], real(0x1685ed, plane));
        x[0] = x[3];
        x[0] = product(x[0], real(0x1685f4, plane + 8));
        x[1] = sum(x[1], x[0]);
        x[0] = product(real(0x1685fd, plane + 4), x[2]);
        x[1] = sum(x[1], x[0]);
        if (distinct(x[1], x[4])) {
            x[0] = real(0x168613, plane + 4);
            x[0] = product(x[0], real(0x168618, y));
            x[7] = real(0x16861c, y + 4);
            x[7] = product(x[7], real(0x168621, plane + 8));
            x[0] = sum(x[0], x[7]);
            x[7] = real(0x16862a, plane);
            x[7] = product(x[7], real(0x16862e, y - 4));
            x[0] = sum(x[0], x[7]);
            x[7] = real(0x168637, negative_one);
            x[0] = _mm_sub_ss(x[0], real(0x16863f, plane + 12));
            x[7] = _mm_div_ss(x[7], x[1]);
            x[0] = product(x[0], x[7]);
        } else x[0] = x[4];
        flags.logic(first_inside, 1);
        x[1] = product(x[0], x[5]);
        x[1] = sum(x[1], real(0x16865a, y - 4));
        x[2] = product(x[2], x[0]);
        x[2] = sum(x[2], real(0x168663, y));
        x[3] = product(x[3], x[0]);
        x[3] = sum(x[3], real(0x16866b, y + 4));
        spill(0x168670, 0x14, x[1]);
        gp[eax] = slot(0x168676, 0x14);
        spill(0x16867a, 0x18, x[2]);
        spill(0x168680, 0x1c, x[3]);
        if (first_inside) {
            store(0x16869a, y + 8, gp[eax]);
            gp[eax] = slot(0x16869d, 0x18);
            store(0x1686a1, y + 12, gp[eax]);
            gp[eax] = slot(0x1686a4, 0x1c);
            store(0x1686a8, y + 16, gp[eax]);
        } else {
            store(0x168688, y - 4, gp[eax]);
            gp[eax] = slot(0x16868b, 0x18);
            store(0x16868f, y, gp[eax]);
            gp[eax] = slot(0x168691, 0x1c);
            store(0x168695, y + 4, gp[eax]);
        }
    }

    void clip_pairs() {
        auto& [outside, plane, y, first_inside, stack, count, index, pairs] = gp;
        outside = count;
        y = count >> 31 ? 0xffffffffu : 0;
        outside = flags.minus(outside, y, 4);
        pairs = flags.right(outside, 1, 4, true);
        index = flags.logic(0, 4);
        if (!positive(pairs)) return;
        y = sp + 0x80;
        do {
            const Word side = sp + 0x5c + 2 * index;
            const bool rejected = !low(ebx, 0x1685a0, side) && !low(eax, 0x1685a8, side + 1);
            outside = rejected ? 1 : flags.logic(0, 4);
            const Word mask = sp + 0x4c + index;
            const Word skip = flags.logic(byte(0x1685b9, mask) | Byte(outside), 1);
            store(0x1685b9, mask, skip, 1);
            if (!skip && flags.minus(Byte(first_inside), byte(0x1685c3, side + 1), 1))
                intersect(y, plane, Byte(first_inside));
            index = flags.increment(index, 4, false);
            y = flags.plus(y, 24, 4);
        } while (less(index, pairs));
        first_inside = slot(0x1686b7, 0x20);
    }

    void clip_planes() {
        auto& plane = gp[ebx];
        do {
            bool enabled;
            if (!flags.logic(plane, 4)) {
                enabled = low(eax, 0x1683e4, sp + 0x21c);
                if (enabled) gp[ecx] = sp + 0x28;
            } else {
                enabled = flags.minus(plane, 1, 4) || low(eax, 0x1683fe, sp + 0x220);
                if (enabled) gp[ecx] = sp + 0x38;
            }
            if (enabled) {
                classify(gp[ebp], gp[ecx]);
                clip_pairs();
            }
            plane = flags.increment(plane, 4, false);
            less(plane, 2);
            save(0x1686bf, 0x20, plane);
        } while (flags.sf != flags.of);
    }

    // Transform and project the surviving endpoints. The stored z remains
    // unclamped. Only the negative reciprocal used for x and y has a floor.
    void project(Word z) {
        auto& view = gp[eax];
        view = slot(0x168740, 0x200);
        x[0] = real(0x168747, view + 4);
        x[3] = real(0x16874c, z - 8);
        x[4] = real(0x168751, z - 4);
        x[5] = real(0x168756, z);
        const bool scaled = distinct(x[0], x[7]);
        view = slot(0x168761, 0x200);
        if (scaled) {
            x[0] = product(real(0x16876a, view + 4), x[3]);
            x[3] = x[0];
            x[0] = product(real(0x168776, view + 4), x[4]);
            x[4] = x[0];
            x[0] = product(real(0x168782, view + 4), x[5]);
            x[5] = x[0];
        }
        x[0] = real(0x16878e, view + 0x20);
        x[1] = real(0x168793, view + 0x14);
        x[2] = real(0x168798, view + 0x18);
        x[1] = product(x[1], x[4]);
        x[0] = product(x[0], x[5]);
        x[0] = sum(x[0], x[1]);
        x[1] = real(0x1687a9, view + 8);
        x[2] = product(x[2], x[4]);
        x[1] = product(x[1], x[3]);
        x[0] = sum(x[0], x[1]);
        x[1] = real(0x1687ba, view + 0x24);
        x[0] = sum(x[0], real(0x1687bf, view + 0x2c));
        x[1] = product(x[1], x[5]);
        x[1] = sum(x[1], x[2]);
        x[2] = product(real(0x1687cc, view + 12), x[3]);
        x[1] = sum(x[1], x[2]);
        x[2] = real(0x1687d9, view + 0x28);
        x[1] = sum(x[1], real(0x1687de, view + 0x30));
        x[2] = product(x[2], x[5]);
        x[5] = product(real(0x1687e7, view + 0x1c), x[4]);
        x[4] = real(0x1687f0, view + 16);
        x[2] = sum(x[2], x[5]);
        x[4] = product(x[4], x[3]);
        x[2] = sum(x[2], x[4]);
        x[2] = sum(x[2], real(0x168801, view + 0x34));
        x[4] = above(x[2], x[6]) ? x[6] : x[2];
        x[3] = real(0x168811, negative_one);
        view = slot(0x168819, 0x210);
        flags.logic(view, 4);
        x[3] = _mm_div_ss(x[3], x[4]);
        x[0] = product(x[0], x[3]);
        x[1] = product(x[1], x[3]);
        spill(0x16882e, 0x14, x[0]);
        spill(0x168834, 0x18, x[1]);
        spill(0x16883a, 0x1c, x[2]);
    }

    void publish_point() {
        auto& bounds = gp[eax];
        auto& value = gp[ebp];
        if (!flags.zf) {
            value = slot(0x168842, 0x14);
            bounds = gp[edx];
            store(0x168848, bounds, value);
            value = slot(0x16884a, 0x18);
            store(0x16884e, bounds + 4, value);
            value = slot(0x168851, 0x1c);
            store(0x168855, bounds + 8, value);
            value = slot(0x168858, 0x48);
        }
        bounds = slot(0x16885c, 0x218);
        x[3] = real(0x168863, bounds);
        if (above(x[3], x[0])) publish(0x16886c, bounds, x[0]);
        if (above(x[0], real(0x168870, bounds + 4))) publish(0x168876, bounds + 4, x[0]);
        x[0] = real(0x16887b, bounds + 8);
        if (above(x[0], x[1])) publish(0x168885, bounds + 8, x[1]);
        if (above(x[1], real(0x16888a, bounds + 12))) publish(0x168890, bounds + 12, x[1]);
        x[0] = real(0x168895, bounds + 16);
        if (above(x[0], x[2])) publish(0x16889f, bounds + 16, x[2]);
        if (above(x[2], real(0x1688a4, bounds + 20))) publish(0x1688aa, bounds + 20, x[2]);
    }

    void emit_pairs() {
        auto& [value, index, point, pair, stack, count, endpoints, output] = gp;
        value = count;
        point = count >> 31 ? 0xffffffffu : 0;
        value = flags.minus(value, point, 4);
        count = value;
        index = flags.logic(0, 4);
        count = flags.right(count, 1, 4, true);
        const bool any = positive(count);
        save(0x1686d6, 0x20, index);
        save(0x1686da, 0x24, index);
        save(0x1686de, 0x48, count);
        if (!any) return;
        output = slot(0x1686e8, 0x210);
        x[7] = real(0x1686ef, 0x46a0d0);
        x[6] = real(0x1686f7, 0x46a340);
        pair = sp + 0x84;
        do {
            if (!low(eax, 0x168710, sp + 0x4c + index)) {
                value = slot(0x16871c, 0x20);
                endpoints = 2;
                value = flags.plus(value, endpoints, 4);
                point = output;
                save_byte(0x168729, 0x13, 0);
                index = pair;
                save(0x168730, 0x20, value);
                output = flags.plus(output, 24, 4);
                do {
                    project(index);
                    publish_point();
                    point = flags.plus(point, 12, 4);
                    index = flags.plus(index, 12, 4);
                    endpoints = flags.increment(endpoints, 4, true);
                } while (!flags.zf);
                index = slot(0x1688bc, 0x24);
            }
            index = flags.increment(index, 4, false);
            pair = flags.plus(pair, 24, 4);
            less(index, count);
            save(0x1688c6, 0x24, index);
        } while (flags.sf != flags.of);
    }

    bool clip_segments() {
        if (reference() || !admitted(0x1681c0, 0x1688f8)) return false;
        initialize();
        clip_planes();
        emit_pairs();
        gp[eax] = slot(0x1688d0, 0x214);
        flags.logic(gp[eax], 4);
        gp[edi] = pop(0x1688d9);
        gp[esi] = pop(0x1688da);
        gp[ebp] = pop(0x1688db);
        gp[ebx] = pop(0x1688dc);
        if (!flags.zf) {
            s.set(ecx, this->read(0x1688df, sp + 0x10, 2), 2, 0);
            store(0x1688e4, gp[eax], gp[ecx] & 0xffff, 2);
        }
        s.set(ecx, byte(0x1688e7, sp + 3), 1, 0);
        gp[eax] = flags.logic(0, 4);
        flags.logic(Byte(gp[ecx]), 1);
        s.set(eax, flags.zf, 1, 0);
        sp = flags.plus(sp, 0x1ec, 4);
        finish(0x1688f8, 36);
        return true;
    }
};
} // namespace halo2::native_shadow_culling
