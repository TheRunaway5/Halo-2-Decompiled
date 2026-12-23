#pragma once

// TU1.5 collision BSP feature builders. Keep counters in their original
// signed 16-bit domain. The three arrays grow independently, including
// when the first of two swept features consumes the last available slot.
#include "gameplay/units/native_tu15_effect_runtime_call.hpp"

namespace halo2::native_collision_features {
using namespace native_object_tick_detail::boundary;
using native_effect_runtime::Word;
using native_move_unit::product;
using native_move_unit::sum;

constexpr Word max_features = 256;
constexpr Word vertices = 8, vertex_stride = 32;
constexpr Word edges = vertices + vertex_stride * max_features, edge_stride = 44;
constexpr Word surfaces = edges + edge_stride * max_features, surface_stride = 108;
constexpr Word projection_axes = 0x44ac8c;
constexpr Word one = 0x46a0d0, zero = 0x46a0e8, epsilon = 0x46a0ec, opposite = 0x46a30c;

template<class Base>
struct Geometry : Base {
    using Base::Base;
    using Base::s;
    using Base::gp;
    using Base::flags;
    using Base::at;
    using Base::read;
    using Base::load;
    using Base::byte;
    using Base::word;
    using Base::slot;
    using Base::save;
    using Base::store;
    using Base::scalar;
    using Base::local;
    using Base::spill;
    using Base::write_scalar;
    using Base::less;
    using Base::above;
    using Base::push;
    using Base::pop;
    using Base::finish;
    using Base::child;

    // A record view lasts for consecutive reads only. A page crossing or
    // a provider without ordinary pages keeps all original fault points.
    template<Word Size> struct Fields {
        Geometry &owner;
        Word base;
        const std::byte *bytes{};

        Fields(Geometry &o, Word address) : owner(o), base(address) {
            if constexpr (std::endian::native == std::endian::little)
                if (base <= 0xffffffffu - (Size - 1))
                    if (const auto *page = owner.s.memory.direct_page(base, Size))
                        bytes = page->bytes + (base & 4095u);
        }
        template<Word Offset> Word value(Word pc) const {
            static_assert(Offset + 4 <= Size);
            if (!bytes) return owner.load(pc, base + Offset);
            owner.at(pc);
            Word bits;
            std::memcpy(&bits, bytes + Offset, sizeof(bits));
            return bits;
        }
        template<Word Offset> __m128 real(Word pc) const {
            return _mm_set_ss(std::bit_cast<float>(value<Offset>(pc)));
        }
    };

    static Word as_short(Word v) { return Base::signed_short(v & 0xffff); }
    Word index_at(Word pc, Word address) { return as_short(read(pc, address, 2)); }
    bool room(Word count) {
        flags.minus(count & 0xffff, max_features, 2);
        return less();
    }
    bool nonempty(Word count, Word width = 4) {
        flags.logic(count, width);
        return !flags.zf && !less();
    }
    // UCOMISS followed by LAHF and TEST AH,0x44. Unordered input takes
    // the scaling path, and AH survives until EAX is assigned again.
    bool scale_test() {
        const auto ah = (flags.bits() | 2u) & 0xff;
        gp[eax] = (gp[eax] & 0xffff00ffu) | ah << 8;
        flags.logic(ah & 0x44, 1);
        return flags.pf;
    }

    // 1E6050 follows the directed edge ring of a surface. The next edge
    // is chosen by the surface on the right, with each point copied before
    // looking up the next edge. Output can overlap the input or the stack.
    void boundary_points() {
        push(0x1e6050, gp[ecx]);
        gp[ecx] = load(0x1e6051, gp[edi] + 44);
        gp[edx] = slot(0x1e6054, 8);
        gp[ecx] = read(0x1e6058, gp[ecx] + gp[edx] * 8 + 2, 2);
        push(0x1e605d, gp[ebx]);
        push(0x1e605e, gp[ebp]);
        gp[eax] = flags.logic(0, 4);
        save(0x1e6061, 8, gp[ecx]);
        push(0x1e6065, gp[esi]);
        do {
            gp[edx] = load(0x1e6066, gp[edi] + 52);
            gp[ebx] = slot(0x1e6069, 20);
            gp[ebp] = load(0x1e606d, gp[edi] + 60);
            gp[ecx] = gp[edx] + gp[ecx] * 12;
            gp[edx] = index_at(0x1e6076, gp[ecx] + 10);
            flags.minus(gp[edx], gp[ebx], 4);
            gp[edx] = flags.zf;
            gp[ebx] = read(0x1e6082, gp[ecx] + gp[edx] * 2, 2);
            gp[ebx] = flags.plus(flags.shift(gp[ebx], 4, 4), gp[ebp], 4);
            gp[ebp] = slot(0x1e608b, 24);
            gp[esi] = gp[ebp] + as_short(gp[eax]) * 12;
            gp[ebp] = load(0x1e6099, gp[ebx]);
            store(0x1e609b, gp[esi], 4, gp[ebp]);
            gp[ebp] = load(0x1e609d, gp[ebx] + 4);
            store(0x1e60a0, gp[esi] + 4, 4, gp[ebp]);
            gp[ebx] = load(0x1e60a3, gp[ebx] + 8);
            store(0x1e60a6, gp[esi] + 8, 4, gp[ebx]);
            gp[ecx] = read(0x1e60a9, gp[ecx] + gp[edx] * 2 + 4, 2);
            gp[edx] = slot(0x1e60ae, 12);
            gp[eax] = flags.increment(gp[eax], 4, false);
            flags.minus(gp[ecx], gp[edx], 4);
        } while (!flags.zf);
        gp[esi] = pop(0x1e60b7);
        gp[ebp] = pop(0x1e60b8);
        gp[ebx] = pop(0x1e60b9);
        gp[ecx] = pop(0x1e60ba);
        finish(0x1e60bb, 8);
    }

    // 24DFB0 emits a point and, for a positive height, the lowered point
    // and a vertical edge. The two capacity checks are independent.
    void vertex() {
        auto &x = s.xmm;
        gp[edx] = flags.logic(0, 4);
        word(edx, read(0x24dfb2, gp[ecx], 2));
        const bool first = room(gp[edx]);
        push(0x24dfba, gp[ebx]);
        byte(ebx, 0x24dfbb, gp[esp] + 24);
        push(0x24dfbf, gp[ebp]);
        gp[ebp] = slot(0x24dfc0, 20);
        if (first) {
            gp[eax] = flags.shift(as_short(gp[edx]), 5, 4);
            gp[edx] = flags.increment(gp[edx], 4, false);
            store(0x24dfcd, gp[ecx], 2, gp[edx]);
            gp[edx] = slot(0x24dfd0, 12);
            gp[eax] += vertices + gp[ecx];
            store(0x24dfd8, gp[eax], 4, gp[edx]);
            gp[edx] = slot(0x24dfda, 16);
            store(0x24dfde, gp[eax] + 4, 4, gp[edx]);
            byte(edx, 0x24dfe1, gp[esp] + 24);
            store(0x24dfe5, gp[eax] + 13, 1, gp[ebx]);
            store(0x24dfe8, gp[eax] + 12, 1, gp[edx]);
            store(0x24dfeb, gp[eax] + 8, 4, gp[ebp]);
            store(0x24dfee, gp[eax] + 14, 2, gp[edi]);
            gp[ebx] = gp[esi];
            gp[ebp] = load(0x24dff4, gp[ebx]);
            gp[edx] = gp[eax] + 16;
            store(0x24dff9, gp[edx], 4, gp[ebp]);
            gp[ebp] = load(0x24dffb, gp[ebx] + 4);
            store(0x24dffe, gp[edx] + 4, 4, gp[ebp]);
            gp[ebx] = load(0x24e001, gp[ebx] + 8);
            gp[ebp] = slot(0x24e004, 20);
            store(0x24e008, gp[edx] + 8, 4, gp[ebx]);
            byte(ebx, 0x24e00b, gp[esp] + 28);
            write_scalar(0x24e00f, gp[eax] + 28, x[4]);
        }
        x[2] = _mm_setzero_ps();
        if (above(x[3], x[2])) swept_vertex();
        gp[ebp] = pop(0x24e0df);
        gp[ebx] = pop(0x24e0e0);
        finish(0x24e0e1, 20);
    }

    void swept_vertex() {
        auto &x = s.xmm;
        x[0] = scalar(0x24e020, gp[esi] + 8);
        gp[edx] = flags.logic(0, 4);
        word(edx, read(0x24e027, gp[ecx], 2));
        const bool second = room(gp[edx]);
        x[0] = _mm_sub_ss(x[0], x[3]);
        if (second) {
            gp[eax] = flags.shift(as_short(gp[edx]), 5, 4) + vertices + gp[ecx];
            gp[edx] = flags.increment(gp[edx], 4, false);
            store(0x24e040, gp[ecx], 2, gp[edx]);
            gp[edx] = slot(0x24e043, 12);
            store(0x24e047, gp[eax], 4, gp[edx]);
            gp[edx] = slot(0x24e049, 16);
            store(0x24e04d, gp[eax] + 4, 4, gp[edx]);
            byte(edx, 0x24e050, gp[esp] + 24);
            store(0x24e054, gp[eax] + 8, 4, gp[ebp]);
            store(0x24e057, gp[eax] + 12, 1, gp[edx]);
            store(0x24e05a, gp[eax] + 13, 1, gp[ebx]);
            store(0x24e05d, gp[eax] + 14, 2, gp[edi]);
            gp[edx] = load(0x24e061, gp[esi]);
            x[1] = scalar(0x24e063, gp[esi] + 4);
            store(0x24e068, gp[eax] + 16, 4, gp[edx]);
            write_scalar(0x24e06b, gp[eax] + 20, x[1]);
            write_scalar(0x24e070, gp[eax] + 24, x[0]);
            write_scalar(0x24e075, gp[eax] + 28, x[4]);
        }
        gp[edx] = flags.logic(0, 4);
        word(edx, read(0x24e07c, gp[ecx] + 2, 2));
        if (!room(gp[edx])) return;
        gp[eax] = flags.product(as_short(gp[edx]), edge_stride) + edges + gp[ecx];
        gp[edx] = flags.increment(gp[edx], 4, false);
        store(0x24e095, gp[ecx] + 2, 2, gp[edx]);
        gp[ecx] = slot(0x24e099, 12);
        gp[edx] = slot(0x24e09d, 16);
        store(0x24e0a1, gp[eax], 4, gp[ecx]);
        byte(ecx, 0x24e0a3, gp[esp] + 24);
        store(0x24e0a7, gp[eax] + 4, 4, gp[edx]);
        store(0x24e0aa, gp[eax] + 8, 4, gp[ebp]);
        store(0x24e0ad, gp[eax] + 12, 1, gp[ecx]);
        store(0x24e0b0, gp[eax] + 13, 1, gp[ebx]);
        store(0x24e0b3, gp[eax] + 14, 2, gp[edi]);
        gp[edx] = load(0x24e0b7, gp[esi]);
        x[1] = scalar(0x24e0b9, gp[esi] + 4);
        store(0x24e0be, gp[eax] + 16, 4, gp[edx]);
        write_scalar(0x24e0c1, gp[eax] + 20, x[1]);
        write_scalar(0x24e0c6, gp[eax] + 24, x[0]);
        write_scalar(0x24e0cb, gp[eax] + 28, x[2]);
        write_scalar(0x24e0d0, gp[eax] + 32, x[2]);
        write_scalar(0x24e0d5, gp[eax] + 36, x[3]);
        write_scalar(0x24e0da, gp[eax] + 40, x[4]);
    }

    // The multiply destination is significant for NaNs. Reload the last
    // two factors, since an ordinary read is not guaranteed by every bank.
    void scale_point(Word transform, unsigned tmp, Word y_pc, Word z_pc) {
        auto &x = s.xmm;
        x[0] = x[tmp] = product(x[tmp], x[0]);
        x[tmp] = scalar(y_pc, transform);
        x[1] = x[tmp] = product(x[tmp], x[1]);
        x[tmp] = scalar(z_pc, transform);
        x[2] = x[tmp] = product(x[tmp], x[2]);
    }

    // 24E710 derives the material from the incident edge. A null transform
    // leaves the position in the original BSP vertex storage.
    void transform_vertex() {
        auto &x = s.xmm;
        gp[esp] = flags.minus(gp[esp], 12, 4);
        push(0x24e713, gp[esi]);
        push(0x24e714, gp[edi]);
        gp[edi] = load(0x24e715, gp[edx] + 60);
        gp[eax] = flags.shift(gp[eax], 4, 4);
        gp[esi] = read(0x24e71b, gp[edi] + gp[eax] + 12, 2);
        gp[eax] = flags.plus(gp[eax], gp[edi], 4);
        flags.logic(gp[ecx], 4);
        gp[edi] = load(0x24e724, gp[edx] + 52);
        gp[edx] = load(0x24e727, gp[edx] + 44);
        gp[esi] = gp[edi] + gp[esi] * 12;
        gp[edi] = index_at(0x24e730, gp[esi] + 8);
        gp[edx] += gp[edi] * 8;
        if (!flags.zf) vertex_position(gp[ecx]);
        gp[ecx] = flags.logic(0, 4);
        byte(ecx, 0x24e809, gp[edx] + 5);
        x[4] = local(0x24e80c, 28);
        x[3] = local(0x24e812, 24);
        gp[esi] = gp[eax];
        push(0x24e81a, gp[ecx]);
        gp[ecx] = flags.logic(0, 4);
        byte(ecx, 0x24e81d, gp[edx] + 4);
        push(0x24e820, gp[ecx]);
        gp[ecx] = slot(0x24e821, 44);
        push(0x24e825, gp[edi]);
        word(edi, read(0x24e826, gp[edx] + 6, 2));
        push(0x24e82a, gp[ecx]);
        gp[ecx] = slot(0x24e82b, 48);
        push(0x24e82f, gp[ecx]);
        gp[ecx] = slot(0x24e830, 60);
        child(0x24e834, 0x24dfb0);
        gp[edi] = pop(0x24e839);
        gp[esi] = pop(0x24e83a);
        gp[esp] = flags.plus(gp[esp], 12, 4);
        finish(0x24e83e, 20);
    }
    void vertex_position(Word transform) {
        auto &x = s.xmm;
        x[3] = scalar(0x24e73d, transform);
        flags.scalar_compare(x[3], scalar(0x24e741, one), true);
        {
            Fields<12> point(*this, gp[eax]);
            x[0] = point.template real<0>(0x24e748);
            x[1] = point.template real<4>(0x24e74c);
            x[2] = point.template real<8>(0x24e751);
        }
        if (scale_test()) scale_point(transform, 3, 0x24e763, 0x24e76e);
        {
            Fields<52> m(*this, transform);
            x[3] = m.template real<28>(0x24e779);
            x[4] = m.template real<16>(0x24e77e);
            x[3] = product(x[3], x[2]);
            x[4] = product(x[4], x[1]);
            x[3] = sum(x[3], x[4]);
            x[4] = product(m.template real<4>(0x24e78f), x[0]);
            x[3] = sum(x[3], x[4]);
            x[3] = sum(x[3], m.template real<40>(0x24e79c));
            x[4] = m.template real<20>(0x24e7a1);
        }
        spill(0x24e7a6, 8, x[3]);
        {
            Fields<52> m(*this, transform);
            x[3] = product(m.template real<32>(0x24e7ac), x[2]);
            x[4] = product(x[4], x[1]);
            x[3] = sum(x[3], x[4]);
            x[4] = product(m.template real<8>(0x24e7bd), x[0]);
            x[3] = sum(x[3], x[4]);
            x[3] = sum(x[3], m.template real<44>(0x24e7ca));
        }
        spill(0x24e7cf, 12, x[3]);
        {
            Fields<52> m(*this, transform);
            x[3] = product(m.template real<36>(0x24e7d5), x[2]);
            x[2] = product(m.template real<24>(0x24e7de), x[1]);
            x[1] = m.template real<12>(0x24e7e7);
            x[3] = sum(x[3], x[2]);
            x[1] = product(x[1], x[0]);
            x[3] = sum(x[3], x[1]);
            x[3] = sum(x[3], m.template real<48>(0x24e7f8));
        }
        spill(0x24e7fd, 16, x[3]);
        gp[eax] = gp[esp] + 8;
    }

    // 24EDB0 visits vertices, edges and surfaces in that order. The
    // counters and list heads are mutable across child calls.
    enum class Kind { vertex, edge, face };
    template<Kind kind> void visit() {
        constexpr bool v = kind == Kind::vertex;
        constexpr bool e = kind == Kind::edge;
        constexpr Word offset = v ? 0x808 : e ? 0x404 : 0;
        if constexpr (v || e) {
            gp[eax] = load(v ? 0x24edb9 : 0x24ee20, gp[edi] + offset);
            nonempty(gp[eax]);
        } else {
            flags.minus(load(0x24ee7f, gp[edi]), 0, 4);
        }
        save(v ? 0x24edc1 : e ? 0x24ee28 : 0x24ee82, 8, 0);
        if (flags.zf || less()) return;
        gp[v || e ? eax : edx] = gp[edi] + offset + 4;
        save(v ? 0x24edd1 : e ? 0x24ee38 : 0x24ee8f, 32, gp[edi] + offset + 4);
        do {
            if constexpr (v) {
                gp[ecx] = slot(0x24ede0, 28);
                gp[edx] = slot(0x24ede4, 24);
                gp[eax] = slot(0x24ede8, 20);
                push(0x24edec, gp[ebx]);
                push(0x24eded, gp[ebp]);
                push(0x24edee, gp[ecx]);
                push(0x24edef, gp[edx]);
                gp[edx] = slot(0x24edf0, 48);
                push(0x24edf4, gp[eax]);
                gp[eax] = load(0x24edf5, gp[edx]);
                gp[edx] = slot(0x24edf7, 36);
                gp[ecx] = gp[esi];
                child(0x24edfd, 0x24e710);
            } else if constexpr (e) {
                gp[ecx] = slot(0x24ee40, 28);
                gp[edx] = slot(0x24ee44, 24);
                gp[eax] = slot(0x24ee48, 20);
                push(0x24ee4c, gp[ebx]);
                push(0x24ee4d, gp[ebp]);
                push(0x24ee4e, gp[ecx]);
                gp[ecx] = slot(0x24ee4f, 44);
                push(0x24ee53, gp[edx]);
                push(0x24ee54, gp[eax]);
                gp[eax] = load(0x24ee55, gp[ecx]);
                gp[ecx] = slot(0x24ee57, 36);
                push(0x24ee5b, gp[esi]);
                child(0x24ee5c, 0x24e850);
            } else {
                gp[eax] = slot(0x24ee93, 28);
                gp[ecx] = slot(0x24ee97, 24);
                gp[edx] = slot(0x24ee9b, 20);
                push(0x24ee9f, gp[ebx]);
                push(0x24eea0, gp[ebp]);
                push(0x24eea1, gp[eax]);
                gp[eax] = slot(0x24eea2, 44);
                push(0x24eea6, gp[ecx]);
                gp[ecx] = load(0x24eea7, gp[eax]);
                gp[eax] = slot(0x24eea9, 32);
                push(0x24eead, gp[edx]);
                push(0x24eeae, gp[ecx]);
                child(0x24eeaf, 0x24eb60);
            }
            constexpr Word pc = v ? 0x24ee02 : e ? 0x24ee61 : 0x24eeb4;
            gp[eax] = slot(pc, 8);
            gp[edx] = slot(pc + 4, 32);
            gp[ecx] = load(pc + 8, gp[edi] + offset);
            gp[eax] = flags.increment(gp[eax], 4, false);
            gp[edx] = flags.plus(gp[edx], 4, 4);
            flags.minus(gp[eax], gp[ecx], 4);
            save(pc + (v || e ? 20 : 16), 8, gp[eax]);
            save(pc + (v || e ? 24 : 20), 32, gp[edx]);
        } while (less());
    }
    void gather() {
        push(0x24edb0, gp[ecx]);
        push(0x24edb1, gp[ebp]);
        gp[ebp] = slot(0x24edb2, 28);
        push(0x24edb6, gp[esi]);
        gp[esi] = gp[eax];
        visit<Kind::vertex>();
        visit<Kind::edge>();
        visit<Kind::face>();
        gp[esi] = pop(0x24eece);
        gp[ebp] = pop(0x24eecf);
        gp[ecx] = pop(0x24eed0);
        finish(0x24eed1, 20);
    }

    // Projection is used by all three polygon writers. The normal's major
    // axis and sign select two indices in the TU1.5 projection table. They
    // are fetched again on each pass, including for aliased output.
    template<Word Start, unsigned Count>
    void project_polygon(Word points) {
        auto &x = s.xmm;
        gp[eax] = flags.logic(0, 4);
        do {
            byte(ecx, Start, gp[esi] + 38);
            word(ebx, read(Start + 3, gp[esi] + 36, 2));
            gp[ecx] = low_byte(gp[ecx]);
            gp[ebx] = as_short(gp[ebx]);
            gp[ecx] = flags.shift((gp[ecx] + gp[ebx] * 2) * 3, 1, 4);
            gp[ebx] = index_at(Start + 21, projection_axes + gp[ecx] + 2);
            gp[ecx] = index_at(Start + 28, projection_axes + gp[ecx]);
            gp[edx] = points + gp[eax] * 12;
            x[0] = scalar(Start + 42, gp[edx] + gp[ebx] * 4);
            gp[edx] = load(Start + 47, gp[edx] + gp[ecx] * 4);
            gp[Count] = flags.increment(gp[Count], 4, false);
            const auto output = gp[esi] + 44 + gp[eax] * 8;
            store(Start + 51, output, 4, gp[edx]);
            write_scalar(Start + 55, output + 4, x[0]);
            gp[ecx] = load(Start + 61, gp[esi] + 40);
            gp[eax] = as_short(gp[Count]);
            flags.minus(gp[eax], gp[ecx], 4);
        } while (less());
    }
    // 24E580 stores one plane and projects the points onto its dominant
    // axes. A downward plane moves with the bottom of the sweep.
    void face() {
        gp[ecx] = slot(0x24e580, 44);
        gp[eax] = flags.logic(0, 4);
        word(eax, read(0x24e586, gp[ecx] + 4, 2));
        const bool available = room(gp[eax]);
        push(0x24e58e, gp[ebp]);
        gp[ebp] = slot(0x24e58f, 12);
        if (available) append_face();
        gp[ebp] = pop(0x24e702);
        finish(0x24e703, 44);
    }

    void append_face() {
        auto &x = s.xmm;
        gp[edx] = flags.product(as_short(gp[eax]), surface_stride);
        gp[eax] = flags.increment(gp[eax], 4, false);
        store(0x24e5a0, gp[ecx] + 4, 2, gp[eax]);
        gp[eax] = slot(0x24e5a4, 24);
        push(0x24e5a8, gp[esi]);
        gp[esi] = surfaces + gp[ecx] + gp[edx];
        gp[ecx] = slot(0x24e5b0, 32);
        gp[edx] = slot(0x24e5b4, 36);
        store(0x24e5b8, gp[esi] + 8, 4, gp[edx]);
        word(edx, read(0x24e5bb, gp[esp] + 48, 2));
        store(0x24e5c0, gp[esi], 4, gp[eax]);
        byte(eax, 0x24e5c2, gp[esp] + 40);
        store(0x24e5c6, gp[esi] + 4, 4, gp[ecx]);
        byte(ecx, 0x24e5c9, gp[esp] + 44);
        store(0x24e5cd, gp[esi] + 14, 2, gp[edx]);
        store(0x24e5d1, gp[esi] + 12, 1, gp[eax]);
        store(0x24e5d4, gp[esi] + 13, 1, gp[ecx]);
        gp[ecx] = slot(0x24e5d7, 20);
        push(0x24e5db, gp[edi]);
        gp[edi] = load(0x24e5dc, gp[ecx]);
        gp[edx] = gp[eax] = gp[esi] + 16;
        store(0x24e5e3, gp[edx], 4, gp[edi]);
        gp[edi] = load(0x24e5e5, gp[ecx] + 4);
        store(0x24e5e8, gp[edx] + 4, 4, gp[edi]);
        gp[edi] = load(0x24e5eb, gp[ecx] + 8);
        store(0x24e5ee, gp[edx] + 8, 4, gp[edi]);
        gp[ecx] = load(0x24e5f1, gp[ecx] + 12);
        store(0x24e5f4, gp[edx] + 12, 4, gp[ecx]);
        write_scalar(0x24e5f7, gp[esi] + 32, x[0]);
        child(0x24e5fc, 0x123210);

        x[1] = _mm_setzero_ps();
        gp[edx] = as_short(gp[eax]);
        store(0x24e607, gp[esi] + 36, 2, gp[eax]);
        x[0] = scalar(0x24e60b, gp[esi] + 16 + gp[edx] * 4);
        gp[eax] = above(x[0], x[1]) ? 1 : flags.logic(0, 4);
        store(0x24e61f, gp[esi] + 38, 1, gp[eax]);
        gp[eax] = index_at(0x24e622, gp[esp] + 16);
        gp[edi] = flags.logic(0, 4);
        const bool any = nonempty(gp[eax]);
        store(0x24e62b, gp[esi] + 40, 4, gp[eax]);
        if (any) {
            gp[eax] = flags.logic(0, 4);
            push(0x24e632, gp[ebx]);
            project_polygon<0x24e633, edi>(gp[ebp]);
            gp[ebx] = pop(0x24e67a);
        }
        x[0] = local(0x24e67b, 28);
        if (above(x[0], x[1])) {
            gp[eax] = slot(0x24e686, 24);
            if (above(x[1], scalar(0x24e68a, gp[eax] + 8))) lower_face();
        }
        gp[edi] = pop(0x24e700);
        gp[esi] = pop(0x24e701);
    }
    void lower_face() {
        auto &x = s.xmm;
        x[1] = scalar(0x24e690, gp[esi] + 24);
        x[2] = scalar(0x24e695, gp[esi] + 28);
        word(eax, read(0x24e69a, gp[esi] + 36, 2));
        flags.minus(gp[eax] & 0xffff, 2, 2);
        x[1] = product(x[1], x[0]);
        x[2] = _mm_sub_ss(x[2], x[1]);
        write_scalar(0x24e6aa, gp[esi] + 28, x[2]);
        if (flags.zf) return;
        gp[edx] = read(0x24e6b1, gp[esi] + 38, 1);
        gp[ecx] = as_short(gp[eax]);
        gp[eax] = (gp[edx] + gp[ecx] * 2) * 3;
        gp[edx] = flags.logic(0, 4);
        flags.minus(read(0x24e6c0, projection_axes + 2 + gp[eax] * 2, 2), 2, 2);
        gp[eax] = load(0x24e6c9, gp[esi] + 40);
        set_low_byte(gp[edx], flags.zf);
        gp[ecx] = flags.logic(0, 4);
        if (!nonempty(gp[eax])) return;
        gp[eax] = flags.logic(0, 4);
        gp[edx] = as_short(gp[edx]);
        do {
            gp[eax] = gp[edx] + gp[eax] * 2;
            x[1] = scalar(0x24e6e3, gp[esi] + 44 + gp[eax] * 4);
            gp[eax] = gp[esi] + 44 + gp[eax] * 4;
            gp[ecx] = flags.increment(gp[ecx], 4, false);
            x[1] = _mm_sub_ss(x[1], x[0]);
            write_scalar(0x24e6f2, gp[eax], x[1]);
            gp[edi] = load(0x24e6f6, gp[esi] + 40);
            gp[eax] = as_short(gp[ecx]);
            flags.minus(gp[eax], gp[edi], 4);
        } while (less());
    }

    // 24EB60 assembles one BSP surface on the caller's scratch stack.
    // The plane lookup is external and may change the vertex count.
    void transform_face() {
        gp[esp] = flags.minus(gp[esp], 116, 4);
        push(0x24eb63, gp[ebx]);
        push(0x24eb64, gp[ebp]);
        gp[ebp] = slot(0x24eb65, 128);
        push(0x24eb6c, gp[edi]);
        gp[ecx] = gp[esp] + 32;
        gp[edi] = gp[eax];
        gp[eax] = load(0x24eb73, gp[edi] + 44);
        push(0x24eb76, gp[ecx]);
        push(0x24eb77, gp[ebp]);
        gp[ebx] = gp[eax] + gp[ebp] * 8;
        child(0x24eb7b, 0x1e6050);
        gp[edx] = index_at(0x24eb80, gp[ebx]);
        push(0x24eb83, gp[edi]);
        save(0x24eb84, 16, gp[eax]);
        gp[eax] = gp[esp] + 20;
        child(0x24eb8c, 0x14ce30);

        flags.logic(gp[esi], 4);
        gp[edi] = slot(0x24eb93, 12);
        if (!flags.zf) {
            if (nonempty(gp[edi] & 0xffff, 2)) face_points(gp[esi]);
            face_plane(gp[esi]);
        }
        gp[edx] = slot(0x24ed4e, 152);
        push(0x24ed55, gp[edx]);
        gp[eax] = flags.logic(0, 4);
        word(eax, read(0x24ed58, gp[ebx] + 6, 2));
        s.xmm[0] = local(0x24ed5c, 144);
        gp[ecx] = flags.logic(0, 4);
        byte(ecx, 0x24ed67, gp[ebx] + 5);
        gp[edx] = flags.logic(0, 4);
        byte(edx, 0x24ed6c, gp[ebx] + 4);
        push(0x24ed6f, gp[eax]);
        gp[eax] = slot(0x24ed70, 156);
        push(0x24ed77, gp[ecx]);
        gp[ecx] = slot(0x24ed78, 156);
        push(0x24ed7f, gp[edx]);
        gp[edx] = slot(0x24ed80, 152);
        push(0x24ed87, gp[ebp]);
        push(0x24ed88, gp[eax]);
        push(0x24ed89, gp[ecx]);
        push(0x24ed8a, gp[edx]);
        gp[eax] = gp[esp] + 48;
        push(0x24ed8f, gp[eax]);
        gp[ecx] = gp[esp] + 68;
        push(0x24ed94, gp[ecx]);
        push(0x24ed95, gp[edi]);
        child(0x24ed96, 0x24e580);
        gp[edi] = pop(0x24ed9b);
        gp[ebp] = pop(0x24ed9c);
        gp[ebx] = pop(0x24ed9d);
        gp[esp] = flags.plus(gp[esp], 116, 4);
        finish(0x24eda1, 24);
    }
    void face_points(Word transform) {
        auto &x = s.xmm;
        x[3] = scalar(0x24eba6, one);
        gp[ecx] = gp[esp] + 40;
        gp[edx] = gp[edi] & 0xffff;
        do {
            x[4] = scalar(0x24ebc0, transform);
            {
                Fields<12> point(*this, gp[ecx] - 8);
                x[0] = point.template real<0>(0x24ebc4);
                x[1] = point.template real<4>(0x24ebc9);
                x[2] = point.template real<8>(0x24ebce);
            }
            flags.scalar_compare(x[4], x[3], true);
            if (scale_test()) scale_point(transform, 4, 0x24ebe2, 0x24ebed);
            {
                Fields<52> m(*this, transform);
                x[4] = m.template real<28>(0x24ebf8);
                x[5] = m.template real<16>(0x24ebfd);
                x[4] = product(x[4], x[2]);
                x[5] = product(x[5], x[1]);
                x[4] = sum(x[4], x[5]);
                x[5] = x[0];
                x[5] = product(x[5], m.template real<4>(0x24ec11));
                x[4] = sum(x[4], x[5]);
                x[4] = sum(x[4], m.template real<40>(0x24ec1a));
                x[5] = m.template real<32>(0x24ec1f);
            }
            write_scalar(0x24ec24, gp[ecx] - 8, x[4]);
            {
                Fields<52> m(*this, transform);
                x[4] = product(m.template real<8>(0x24ec29), x[0]);
                x[5] = product(x[5], x[2]);
                x[4] = sum(x[4], x[5]);
                x[5] = product(m.template real<20>(0x24ec3a), x[1]);
                x[4] = sum(x[4], x[5]);
                x[4] = sum(x[4], m.template real<44>(0x24ec47));
            }
            write_scalar(0x24ec4c, gp[ecx] - 4, x[4]);
            {
                Fields<52> m(*this, transform);
                x[4] = product(m.template real<12>(0x24ec51), x[0]);
                x[0] = product(m.template real<36>(0x24ec5a), x[2]);
                x[4] = sum(x[4], x[0]);
                x[0] = product(m.template real<24>(0x24ec67), x[1]);
                x[4] = sum(x[4], x[0]);
                x[4] = sum(x[4], m.template real<48>(0x24ec74));
            }
            write_scalar(0x24ec79, gp[ecx], x[4]);
            gp[ecx] = flags.plus(gp[ecx], 12, 4);
            gp[edx] = flags.increment(gp[edx], 4, true);
        } while (!flags.zf);
    }
    void face_plane(Word transform) {
        auto &x = s.xmm;
        {
            Fields<12> normal(*this, gp[esp] + 16);
            x[3] = normal.template real<0>(0x24ec87);
            x[4] = normal.template real<8>(0x24ec8d);
            x[2] = normal.template real<4>(0x24ec93);
        }
        {
            Fields<52> m(*this, transform);
            x[0] = m.template real<4>(0x24ec99);
            x[1] = m.template real<28>(0x24ec9e);
            x[6] = m.template real<32>(0x24eca3);
            x[0] = product(x[0], x[3]);
            x[1] = product(x[1], x[4]);
            x[0] = sum(x[0], x[1]);
            x[1] = product(m.template real<16>(0x24ecb4), x[2]);
            x[0] = sum(x[0], x[1]);
            x[1] = product(m.template real<8>(0x24ecc1), x[3]);
            x[5] = x[2];
            x[6] = product(x[6], x[4]);
            x[1] = sum(x[1], x[6]);
            x[6] = product(m.template real<20>(0x24ecd5), x[2]);
            x[2] = product(m.template real<24>(0x24ecde), x[5]);
            x[5] = product(m.template real<12>(0x24ece7), x[3]);
            x[3] = product(m.template real<36>(0x24ecf0), x[4]);
            x[2] = sum(x[2], x[5]);
            x[2] = sum(x[2], x[3]);
            x[3] = product(m.template real<48>(0x24ed01), x[2]);
            x[1] = sum(x[1], x[6]);
        }
        spill(0x24ed0e, 24, x[2]);
        x[2] = product(scalar(0x24ed14, transform + 44), x[1]);
        spill(0x24ed1d, 20, x[1]);
        x[1] = product(scalar(0x24ed23, transform + 40), x[0]);
        spill(0x24ed2c, 16, x[0]);
        x[0] = scalar(0x24ed32, transform);
        x[0] = product(x[0], local(0x24ed36, 28));
        x[3] = sum(x[3], x[2]);
        x[3] = sum(x[3], x[1]);
        x[3] = sum(x[3], x[0]);
        spill(0x24ed48, 28, x[3]);
    }

    // 24E850 rejects internal edges before transforming either endpoint.
    // Comparing directed plane indices is separate from comparing their
    // unsigned magnitudes. Opposite orientations use different thresholds.
    void transform_edge() {
        gp[esp] = flags.minus(gp[esp], 44, 4);
        push(0x24e853, gp[ebx]);
        push(0x24e854, gp[esi]);
        gp[esi] = gp[ecx];
        gp[ecx] = load(0x24e857, gp[esi] + 52);
        gp[eax] *= 3;
        gp[edx] = index_at(0x24e85d, gp[ecx] + gp[eax] * 4 + 10);
        gp[eax] = gp[ecx] + gp[eax] * 4;
        gp[ecx] = load(0x24e865, gp[esi] + 44);
        word(ebx, read(0x24e868, gp[ecx] + gp[edx] * 8, 2));
        push(0x24e86c, gp[edi]);
        gp[edi] = index_at(0x24e86d, gp[eax] + 8);
        gp[edx] = gp[ecx] + gp[edx] * 8;
        save(0x24e874, 28, gp[edi]);
        word(edi, read(0x24e878, gp[ecx] + gp[edi] * 8, 2));
        flags.minus(gp[edi] & 0xffff, gp[ebx] & 0xffff, 2);
        save(0x24e87f, 24, gp[ecx]);
        if (!flags.zf) {
            edge_direction();
            if (!flags.zf) {
                edge_winding();
                if (flags.zf) {
                    if (!above(s.xmm[0], scalar(0x24e973, opposite))) {
                        restore_edge(0x24e97c);
                        return;
                    }
                } else {
                    s.xmm[1] = scalar(0x24e985, epsilon);
                    if (!above(s.xmm[1], s.xmm[0])) {
                        restore_edge(0x24eb56);
                        return;
                    }
                }
            }
            gp[edx] = slot(0x24e996, 60);
            if (flags.logic(gp[edx], 4)) edge_position(gp[edx]);
            submit_edge();
        }
        restore_edge(0x24eb56);
    }
    void restore_edge(Word pc) {
        gp[edi] = pop(pc);
        gp[esi] = pop(pc + 1);
        gp[ebx] = pop(pc + 2);
        gp[esp] = flags.plus(gp[esp], 44, 4);
        finish(pc + 6, 24);
    }
    void edge_direction() {
        auto &x = s.xmm;
        gp[ecx] = read(0x24e889, gp[eax], 2);
        gp[edx] = load(0x24e88c, gp[esi] + 60);
        gp[eax] = read(0x24e88f, gp[eax] + 2, 2);
        gp[ecx] = flags.plus(flags.shift(gp[ecx], 4, 4), gp[edx], 4);
        gp[eax] = flags.shift(gp[eax], 4, 4);
        {
            Fields<12> end(*this, gp[eax] + gp[edx]);
            x[3] = end.template real<0>(0x24e89b);
            x[4] = end.template real<4>(0x24e8a0);
            x[5] = end.template real<8>(0x24e8a6);
        }
        {
            Fields<12> start(*this, gp[ecx]);
            x[3] = _mm_sub_ss(x[3], start.template real<0>(0x24e8ac));
            x[4] = _mm_sub_ss(x[4], start.template real<4>(0x24e8b0));
            x[5] = _mm_sub_ss(x[5], start.template real<8>(0x24e8b5));
        }
        gp[eax] = flags.plus(gp[eax], gp[edx], 4);
        gp[edx] = as_short(gp[ebx]);
        gp[ebx] = load(0x24e8bf, gp[esi] + 12);
        push(0x24e8c2, gp[ebp]);
        gp[ebp] = as_short(gp[edi]);
        save(0x24e8c6, 20, gp[ebp]);
        gp[ebp] = flags.logic(gp[ebp] & 0x7fff, 4);
        save(0x24e8d0, 24, gp[edx]);
        gp[edx] = flags.logic(gp[edx] & 0x7fff, 4);
        gp[esi] = flags.plus(flags.shift(gp[ebp], 4, 4), gp[ebx], 4);
        gp[edi] = flags.plus(flags.shift(gp[edx], 4, 4), gp[ebx], 4);
        gp[ebx] = flags.right(slot(0x24e8e8, 20), 15, 4, false);
        set_low_byte(gp[ebx], flags.logic(gp[ebx] & 1, 1));
        store(0x24e8f2, gp[esp] + 19, 1, gp[ebx]);
        gp[ebx] = flags.right(slot(0x24e8f6, 24), 15, 4, false);
        set_low_byte(gp[ebx], flags.logic(gp[ebx] & 1, 1));
        flags.minus(gp[ebp], gp[edx], 4);
        spill(0x24e902, 36, x[3]);
        spill(0x24e908, 40, x[4]);
        spill(0x24e90e, 44, x[5]);
        gp[ebp] = pop(0x24e914);
    }
    void edge_winding() {
        auto &x = s.xmm;
        // Dot the cross product of the two plane normals with the edge.
        // The order of components and of the scalar products is observable.
        x[2] = scalar(0x24e917, gp[esi] + 8);
        x[1] = scalar(0x24e91c, gp[edi] + 8);
        x[1] = product(x[1], scalar(0x24e921, gp[esi] + 4));
        x[6] = scalar(0x24e926, gp[edi]);
        x[6] = product(x[6], scalar(0x24e92a, gp[esi] + 4));
        flags.minus(read(0x24e92f, gp[esp] + 15, 1), low_byte(gp[ebx]), 1);
        x[0] = x[2];
        x[0] = product(x[0], scalar(0x24e936, gp[edi] + 4));
        x[2] = product(x[2], scalar(0x24e93b, gp[edi]));
        x[1] = _mm_sub_ss(x[1], x[0]);
        x[0] = scalar(0x24e943, gp[edi] + 8);
        x[0] = product(x[0], scalar(0x24e948, gp[esi]));
        x[2] = _mm_sub_ss(x[2], x[0]);
        x[0] = scalar(0x24e950, gp[edi] + 4);
        x[0] = product(x[0], scalar(0x24e955, gp[esi]));
        x[0] = _mm_sub_ss(x[0], x[6]);
        x[0] = product(x[0], x[5]);
        x[2] = product(x[2], x[4]);
        x[1] = product(x[1], x[3]);
        x[0] = sum(x[0], x[2]);
        x[0] = sum(x[0], x[1]);
    }

    void edge_position(Word transform) {
        auto &x = s.xmm;
        x[7] = scalar(0x24e9a2, transform);
        x[6] = scalar(0x24e9a6, one);
        flags.scalar_compare(x[7], x[6], true);
        const bool scaled = scale_test();
        x[0] = x[3];
        x[1] = x[4];
        x[2] = x[5];
        if (scaled) {
            x[0] = product(x[7], x[3]);
            x[1] = product(x[7], x[4]);
            x[2] = product(x[7], x[5]);
        }
        // Apply the linear part first, then the affine origin. Only the
        // origin receives translation. Stores can alias the input matrix.
        {
            Fields<52> m(*this, transform);
            x[3] = m.template real<4>(0x24e9d5);
            x[4] = m.template real<16>(0x24e9da);
            x[3] = product(x[3], x[0]);
            x[4] = product(x[4], x[1]);
            x[3] = sum(x[3], x[4]);
            x[4] = product(m.template real<28>(0x24e9eb), x[2]);
            x[3] = sum(x[3], x[4]);
        }
        spill(0x24e9f8, 32, x[3]);
        {
            Fields<52> m(*this, transform);
            x[3] = product(m.template real<32>(0x24e9fe), x[2]);
            x[4] = x[0];
            x[4] = product(x[4], m.template real<8>(0x24ea0a));
            x[3] = sum(x[3], x[4]);
            x[4] = product(m.template real<20>(0x24ea13), x[1]);
            x[3] = sum(x[3], x[4]);
        }
        spill(0x24ea20, 36, x[3]);
        {
            Fields<52> m(*this, transform);
            x[3] = product(m.template real<12>(0x24ea26), x[0]);
            x[0] = product(m.template real<24>(0x24ea2f), x[1]);
        }
        x[1] = scalar(0x24ea38, gp[ecx] + 4);
        x[3] = sum(x[3], x[0]);
        x[0] = product(scalar(0x24ea41, transform + 36), x[2]);
        x[2] = scalar(0x24ea4a, gp[ecx] + 8);
        x[3] = sum(x[3], x[0]);
        x[0] = scalar(0x24ea53, gp[ecx]);
        spill(0x24ea57, 40, x[3]);
        x[3] = scalar(0x24ea5d, transform);
        flags.scalar_compare(x[3], x[6], true);
        if (scale_test()) scale_point(transform, 3, 0x24ea71, 0x24ea7c);
        {
            Fields<52> m(*this, transform);
            x[3] = m.template real<4>(0x24ea87);
            x[4] = m.template real<28>(0x24ea8c);
            x[3] = product(x[3], x[0]);
            x[4] = product(x[4], x[2]);
            x[3] = sum(x[3], x[4]);
            x[4] = product(m.template real<16>(0x24ea9d), x[1]);
            x[3] = sum(x[3], x[4]);
            x[3] = sum(x[3], m.template real<40>(0x24eaaa));
            x[4] = m.template real<32>(0x24eaaf);
        }
        spill(0x24eab4, 44, x[3]);
        {
            Fields<52> m(*this, transform);
            x[3] = x[0];
            x[3] = product(x[3], m.template real<8>(0x24eabd));
            x[4] = product(x[4], x[2]);
            x[3] = sum(x[3], x[4]);
            x[4] = product(m.template real<20>(0x24eaca), x[1]);
            x[3] = sum(x[3], x[4]);
            x[3] = sum(x[3], m.template real<44>(0x24ead7));
        }
        spill(0x24eadc, 48, x[3]);
        {
            Fields<52> m(*this, transform);
            x[3] = product(m.template real<12>(0x24eae2), x[0]);
            x[0] = product(m.template real<36>(0x24eaeb), x[2]);
            x[3] = sum(x[3], x[0]);
            x[0] = product(m.template real<24>(0x24eaf8), x[1]);
            x[3] = sum(x[3], x[0]);
            x[3] = sum(x[3], m.template real<48>(0x24eb05));
        }
        spill(0x24eb0a, 52, x[3]);
        gp[ecx] = gp[esp] + 44;
    }
    void submit_edge() {
        gp[eax] = slot(0x24eb14, 80);
        gp[esi] = slot(0x24eb18, 24);
        push(0x24eb1c, gp[eax]);
        gp[eax] = slot(0x24eb1d, 32);
        const Word surface = gp[esi] + gp[eax] * 8;
        gp[edx] = flags.logic(0, 4);
        word(edx, read(0x24eb23, surface + 6, 2));
        s.xmm[4] = local(0x24eb28, 68);
        push(0x24eb2e, gp[edx]);
        gp[edx] = flags.logic(0, 4);
        byte(edx, 0x24eb31, surface + 5);
        push(0x24eb35, gp[edx]);
        gp[edx] = flags.logic(0, 4);
        byte(edx, 0x24eb38, surface + 4);
        push(0x24eb3c, gp[edx]);
        gp[edx] = slot(0x24eb3d, 88);
        push(0x24eb41, gp[eax]);
        gp[eax] = slot(0x24eb42, 96);
        push(0x24eb46, gp[eax]);
        gp[eax] = slot(0x24eb47, 92);
        push(0x24eb4b, gp[edx]);
        push(0x24eb4c, gp[eax]);
        gp[eax] = gp[esp] + 64;
        child(0x24eb51, 0x24e0f0);
    }

    // 24E0F0 inserts the edge, its vertical translation, and a pair of
    // side polygons. The normal uses x87 precision through the length
    // comparison. Only the spilled single participates in SSE division.
    void edge() {
        auto &x = s.xmm;
        gp[esp] = flags.minus(gp[esp], 56, 4);
        push(0x24e0f3, gp[ebx]);
        push(0x24e0f4, gp[ebp]);
        push(0x24e0f5, gp[esi]);
        push(0x24e0f6, gp[edi]);
        gp[edi] = slot(0x24e0f7, 104);
        gp[edx] = flags.logic(0, 4);
        word(edx, read(0x24e0fd, gp[edi] + 2, 2));
        const bool available = room(gp[edx]);
        gp[esi] = gp[eax];
        if (available) append_edge<false>();
        else x[5] = local(0x24e187, 76);
        x[2] = _mm_setzero_ps();
        if (above(x[4], x[2])) {
            gp[edx] = flags.logic(0, 4);
            word(edx, read(0x24e19b, gp[edi] + 2, 2));
            if (room(gp[edx])) append_edge<true>();
            if (wall_normal()) {
                if (wall_points()) append_wall<false>();
                if (reverse_wall()) append_wall<true>();
            }
        }
        gp[edi] = pop(0x24e567);
        gp[esi] = pop(0x24e568);
        gp[ebp] = pop(0x24e569);
        gp[ebx] = pop(0x24e56a);
        gp[esp] = flags.plus(gp[esp], 56, 4);
        finish(0x24e56e, 32);
    }
    template<bool Lower>
    void append_edge() {
        auto &x = s.xmm;
        gp[eax] = flags.product(as_short(gp[edx]), edge_stride);
        gp[edx] = flags.increment(gp[edx], 4, false);
        store(Lower ? 0x24e1ad : 0x24e111, gp[edi] + 2, 2, gp[edx]);
        const Word address = edges + gp[eax] + gp[edi];
        gp[edx] = slot(Lower ? 0x24e1b1 : 0x24e115, 80);
        store(Lower ? 0x24e1b5 : 0x24e119, address, 4, gp[edx]);
        gp[edx] = slot(Lower ? 0x24e1bc : 0x24e120, 84);
        if constexpr (Lower) gp[eax] = address;
        store(Lower ? 0x24e1c7 : 0x24e124, address + 4, 4, gp[edx]);
        gp[edx] = slot(Lower ? 0x24e1ca : 0x24e12b, 88);
        if constexpr (!Lower) gp[eax] = address;
        store(Lower ? 0x24e1ce : 0x24e136, address + 8, 4, gp[edx]);
        byte(edx, Lower ? 0x24e1d1 : 0x24e139, gp[esp] + 92);
        store(Lower ? 0x24e1d5 : 0x24e13d, address + 12, 1, gp[edx]);
        byte(edx, Lower ? 0x24e1d8 : 0x24e140, gp[esp] + 96);
        store(Lower ? 0x24e1dc : 0x24e144, address + 13, 1, gp[edx]);
        word(edx, read(Lower ? 0x24e1df : 0x24e147, gp[esp] + 100, 2));
        if constexpr (!Lower) x[5] = local(0x24e14c, 76);
        store(Lower ? 0x24e1e4 : 0x24e152, address + 14, 2, gp[edx]);
        if constexpr (Lower) {
            x[0] = scalar(0x24e1e8, gp[ecx] + 8);
            gp[edx] = load(0x24e1ed, gp[ecx]);
            x[1] = scalar(0x24e1ef, gp[ecx] + 4);
            store(0x24e1f4, address + 16, 4, gp[edx]);
            write_scalar(0x24e1f7, address + 20, x[1]);
            x[0] = _mm_sub_ss(x[0], x[4]);
            write_scalar(0x24e200, address + 24, x[0]);
        } else {
            gp[ebx] = gp[ecx];
            gp[ebp] = load(0x24e158, gp[ebx]);
            gp[edx] = address + 16;
            store(0x24e15d, gp[edx], 4, gp[ebp]);
            gp[ebp] = load(0x24e15f, gp[ebx] + 4);
            store(0x24e162, gp[edx] + 4, 4, gp[ebp]);
            gp[ebx] = load(0x24e165, gp[ebx] + 8);
            store(0x24e168, gp[edx] + 8, 4, gp[ebx]);
        }
        gp[ebx] = gp[esi];
        gp[ebp] = load(Lower ? 0x24e207 : 0x24e16d, gp[ebx]);
        gp[edx] = address + 28;
        store(Lower ? 0x24e20c : 0x24e172, gp[edx], 4, gp[ebp]);
        gp[ebp] = load(Lower ? 0x24e20e : 0x24e174, gp[ebx] + 4);
        store(Lower ? 0x24e211 : 0x24e177, gp[edx] + 4, 4, gp[ebp]);
        gp[ebx] = load(Lower ? 0x24e214 : 0x24e17a, gp[ebx] + 8);
        store(Lower ? 0x24e217 : 0x24e17d, gp[edx] + 8, 4, gp[ebx]);
        write_scalar(Lower ? 0x24e21a : 0x24e180, address + 40, x[5]);
    }
    bool wall_normal() {
        namespace fp = physics_world_runtime_detail;
        auto &f = s.fp;
        auto &x = s.xmm;
        this->extend(0x24e21f, gp[esi] + 4);
        gp[eax] = load(0x24e222, gp[esi]);
        f.st(0) = -f.st(0);
        save(0x24e226, 20, gp[eax]);
        this->single(0x24e22a, gp[esp] + 16);
        this->extend(0x24e22e, gp[esp] + 16);
        f.st(0) = fp::mul(f.st(0), this->extended(0x24e232, gp[esp] + 16));
        this->extend(0x24e236, gp[esp] + 20);
        f.st(0) = fp::mul(f.st(0), this->extended(0x24e23a, gp[esp] + 20));
        f.st(1) = fp::add(f.st(1), f.st(0));
        f.pop();
        f.st(0) = fp::root(f.st(0));
        this->single(0x24e242, gp[esp] + 104, false);
        f.st(0) = std::fabs(f.st(0));
        this->extend(0x24e248, epsilon);
        this->compare_pop(0x24e24e);
        this->discard(0x24e250);
        if (!flags.cf && !flags.zf) return false;
        x[3] = local(0x24e258, 104);
        x[0] = scalar(0x24e25e, one);
        flags.scalar_compare(x[3], x[2], true);
        x[0] = _mm_div_ss(x[0], x[3]);
        const bool project = scale_test();
        x[1] = x[0];
        x[1] = product(x[1], local(0x24e274, 16));
        x[0] = product(x[0], local(0x24e27a, 20));
        spill(0x24e280, 16, x[1]);
        spill(0x24e286, 20, x[0]);
        return project;
    }

    // Construct the two upper and two lower corners in winding order,
    // preserving the intermediate copies in the visible scratch frame.
    bool wall_points() {
        auto &x = s.xmm;
        x[3] = scalar(0x24e292, gp[ecx] + 4);
        x[6] = product(scalar(0x24e297, gp[ecx]), x[1]);
        gp[edx] = gp[ecx];
        gp[eax] = load(0x24e2a1, gp[edx]);
        save(0x24e2a3, 24, gp[eax]);
        gp[eax] = load(0x24e2a7, gp[edx] + 4);
        gp[edx] = load(0x24e2aa, gp[edx] + 8);
        x[3] = sum(product(x[3], x[0]), x[6]);
        x[6] = scalar(0x24e2b5, gp[ecx]);
        x[6] = sum(x[6], scalar(0x24e2b9, gp[esi]));
        spill(0x24e2bd, 36, x[6]);
        x[6] = scalar(0x24e2c3, gp[ecx] + 4);
        x[6] = sum(x[6], scalar(0x24e2c8, gp[esi] + 4));
        spill(0x24e2cd, 40, x[6]);
        x[6] = scalar(0x24e2d3, gp[ecx] + 8);
        x[6] = sum(x[6], scalar(0x24e2d8, gp[esi] + 8));
        save(0x24e2dd, 28, gp[eax]);
        gp[eax] = slot(0x24e2e1, 36);
        spill(0x24e2e5, 44, x[6]);
        save(0x24e2eb, 48, gp[eax]);
        gp[eax] = slot(0x24e2ef, 44);
        save(0x24e2f3, 56, gp[eax]);
        gp[eax] = load(0x24e2f7, gp[ecx] + 4);
        x[6] = local(0x24e2fa, 56);
        save(0x24e300, 32, gp[edx]);
        gp[edx] = slot(0x24e304, 40);
        save(0x24e308, 52, gp[edx]);
        gp[edx] = load(0x24e30c, gp[ecx]);
        gp[ecx] = load(0x24e30e, gp[ecx] + 8);
        x[6] = _mm_sub_ss(x[6], x[4]);
        save(0x24e315, 64, gp[eax]);
        gp[eax] = flags.logic(0, 4);
        word(eax, read(0x24e31b, gp[edi] + 4, 2));
        const bool available = room(gp[eax]);
        spill(0x24e323, 56, x[6]);
        save(0x24e329, 68, gp[ecx]);
        x[6] = local(0x24e32d, 68);
        x[6] = _mm_sub_ss(x[6], x[4]);
        spill(0x24e337, 104, x[3]);
        save(0x24e33d, 60, gp[edx]);
        spill(0x24e341, 68, x[6]);
        return available;
    }
    bool reverse_wall() {
        gp[esi] = slot(0x24e442, 60);
        gp[eax] = slot(0x24e446, 36);
        gp[ecx] = slot(0x24e44a, 40);
        gp[edx] = slot(0x24e44e, 44);
        save(0x24e452, 36, gp[esi]);
        gp[esi] = slot(0x24e456, 64);
        save(0x24e45a, 60, gp[eax]);
        gp[eax] = flags.logic(0, 4);
        word(eax, read(0x24e460, gp[edi] + 4, 2));
        const bool available = room(gp[eax]);
        save(0x24e468, 40, gp[esi]);
        gp[esi] = slot(0x24e46c, 68);
        save(0x24e470, 44, gp[esi]);
        save(0x24e474, 64, gp[ecx]);
        save(0x24e478, 68, gp[edx]);
        return available;
    }

    template<bool Reverse> void append_wall() {
        auto &x = s.xmm;
        if constexpr (!Reverse) {
            gp[ecx] = slot(0x24e34d, 84);
            gp[edx] = flags.product(as_short(gp[eax]), surface_stride);
            gp[esi] = surfaces + gp[edi] + gp[edx];
            gp[edx] = slot(0x24e35e, 88);
            gp[eax] = flags.increment(gp[eax], 4, false);
            store(0x24e363, gp[edi] + 4, 2, gp[eax]);
            gp[eax] = slot(0x24e367, 80);
            store(0x24e36b, gp[esi], 4, gp[eax]);
            byte(eax, 0x24e36d, gp[esp] + 92);
            store(0x24e371, gp[esi] + 4, 4, gp[ecx]);
            byte(ecx, 0x24e374, gp[esp] + 96);
            store(0x24e378, gp[esi] + 8, 4, gp[edx]);
            word(edx, read(0x24e37b, gp[esp] + 100, 2));
            store(0x24e380, gp[esi] + 12, 1, gp[eax]);
            gp[eax] = gp[esi] + 16;
            store(0x24e386, gp[esi] + 13, 1, gp[ecx]);
            store(0x24e389, gp[esi] + 14, 2, gp[edx]);
            write_scalar(0x24e38d, gp[eax], x[1]);
            write_scalar(0x24e391, gp[eax] + 4, x[0]);
            write_scalar(0x24e396, gp[eax] + 8, x[2]);
            write_scalar(0x24e39b, gp[esi] + 28, x[3]);
            write_scalar(0x24e3a0, gp[esi] + 32, x[5]);
            child(0x24e3a5, 0x123210);
            store(0x24e3aa, gp[esi] + 36, 2, gp[eax]);
            gp[eax] = as_short(gp[eax]);
            x[0] = scalar(0x24e3b1, gp[esi] + 16 + gp[eax] * 4);
        } else {
            gp[edx] = slot(0x24e482, 80);
            gp[ecx] = flags.product(as_short(gp[eax]), surface_stride);
            gp[esi] = surfaces + gp[edi] + gp[ecx];
            gp[ecx] = slot(0x24e493, 88);
            gp[eax] = flags.increment(gp[eax], 4, false);
            store(0x24e498, gp[edi] + 4, 2, gp[eax]);
            gp[eax] = slot(0x24e49c, 84);
            store(0x24e4a0, gp[esi] + 4, 4, gp[eax]);
            byte(eax, 0x24e4a3, gp[esp] + 96);
            store(0x24e4a7, gp[esi], 4, gp[edx]);
            byte(edx, 0x24e4a9, gp[esp] + 92);
            store(0x24e4ad, gp[esi] + 8, 4, gp[ecx]);
            word(ecx, read(0x24e4b0, gp[esp] + 100, 2));
            store(0x24e4b5, gp[esi] + 13, 1, gp[eax]);
            gp[eax] = gp[esi] + 16;
            x[4] = _mm_sub_ss(x[2], x[1]);
            store(0x24e4c2, gp[esi] + 12, 1, gp[edx]);
            store(0x24e4c5, gp[esi] + 14, 2, gp[ecx]);
            x[1] = x[2];
            write_scalar(0x24e4cc, gp[eax] + 8, x[2]);
            write_scalar(0x24e4d1, gp[eax], x[4]);
            x[1] = _mm_sub_ss(x[1], x[0]);
            write_scalar(0x24e4d9, gp[eax] + 4, x[1]);
            x[2] = _mm_sub_ss(x[2], x[3]);
            write_scalar(0x24e4e2, gp[esi] + 28, x[2]);
            write_scalar(0x24e4e7, gp[esi] + 32, x[5]);
            child(0x24e4ec, 0x123210);
            gp[edx] = as_short(gp[eax]);
            store(0x24e4f4, gp[esi] + 36, 2, gp[eax]);
            x[0] = scalar(0x24e4f8, gp[esi] + 16 + gp[edx] * 4);
        }
        gp[eax] = above(x[0], scalar(Reverse ? 0x24e4fe : 0x24e3b7, zero)) ? 1 : flags.logic(0, 4);
        store(Reverse ? 0x24e510 : 0x24e3c9, gp[esi] + 38, 1, gp[eax]);
        gp[Reverse ? edi : ebp] = flags.logic(0, 4);
        store(Reverse ? 0x24e515 : 0x24e3ce, gp[esi] + 40, 4, 4);
        if constexpr (Reverse) {
            project_polygon<0x24e520, edi>(gp[esp] + 24);
        } else {
            project_polygon<0x24e3e0, ebp>(gp[esp] + 24);
            x[0] = local(0x24e427, 20);
            x[3] = local(0x24e42d, 104);
            x[1] = local(0x24e433, 16);
            x[5] = local(0x24e439, 76);
            x[2] = _mm_setzero_ps();
        }
    }
};

template<Word Entry, Word End, class State, class Route>
Word bridge(State &s, Route route, native_effect_runtime::Spill spill = nullptr) {
    using Call = native_effect_runtime::Call<Entry, End, State, Route>;
    Geometry<Call> owner(s, spill, nullptr, route);
    return owner.run([&] {
        if constexpr (Entry == 0x24edb0) owner.gather();
        else if constexpr (Entry == 0x24e710) owner.transform_vertex();
        else if constexpr (Entry == 0x24dfb0) owner.vertex();
        else if constexpr (Entry == 0x24e850) owner.transform_edge();
        else if constexpr (Entry == 0x24e0f0) owner.edge();
        else if constexpr (Entry == 0x24eb60) owner.transform_face();
        else if constexpr (Entry == 0x1e6050) owner.boundary_points();
        else {
            static_assert(Entry == 0x24e580);
            owner.face();
        }
    });
}
} // namespace halo2::native_collision_features
