#pragma once
#include "physics/runtime/native_tu15_frame_compute_perpendicular.hpp"

#include "gameplay/units/native_tu15_effect_runtime_call.hpp"
#include "gameplay/objects/native_tu15_indexed_gate_transfer.hpp"
#include "halo2/source_effect_compiled_symbols_tu15.hpp"

namespace halo2::native_effect_runtime {
template<Word Entry, class Base>
struct Locations : Base {
    using Base::Base;
    using Base::s;
    using Base::gp;
    using Base::flags;
    using Base::at;
    using Base::read;
    using Base::load;
    using Base::slot;
    using Base::save;
    using Base::store;
    using Base::scalar;
    using Base::write_scalar;
    using Base::spill;
    using Base::push;
    using Base::pop;
    using Base::finish;
    using Base::child;
    using Base::signed_short;
    using Base::index;
    using Base::offset;
    using Base::less;
    using Base::word;
    using Base::byte;
    using Base::low;
    using Base::local;
    using Base::single;
    using Base::extended;
    using Base::positive;
    using Base::definition_index;
    using Row = typename Base::Row;

    void move_to_origin() {
        auto& x = s.xmm;
        gp[ecx] = load(0x17b4ce, 0x4ecbd0);
        gp[edx] = load(0x17b4d4, gp[ecx] + 0x44);
        gp[ecx] = load(0x17b4d7, 0x474ce8);
        x[0] = scalar(0x17b4dd, gp[ecx]);
        gp[eax] = this->object_index(gp[eax]);
        gp[eax] = load(0x17b4e9, gp[edx] + gp[eax] * 4 + 8);
        x[0] = _mm_sub_ss(x[0], scalar(0x17b4ed, gp[eax] + 0x64));
        gp[eax] = flags.plus(gp[eax], 0x64, 4);
        spill(0x17b4f5, 16, x[0]);
        x[0] = scalar(0x17b4fb, gp[ecx] + 4);
        x[0] = _mm_sub_ss(x[0], scalar(0x17b500, gp[eax] + 4));
        spill(0x17b505, 20, x[0]);
        x[0] = scalar(0x17b50b, gp[ecx] + 8);
        x[0] = _mm_sub_ss(x[0], scalar(0x17b510, gp[eax] + 8));
        push(0x17b515, 1);
        gp[eax] = gp[ebp] + 8;
        push(0x17b51a, gp[eax]);
        push(0x17b51b, gp[eax]);
        gp[eax] = gp[esp] + 0x1c;
        push(0x17b520, gp[eax]);
        spill(0x17b521, 0x28, x[0]);
        child(0x17b527, 0x3ebc0);
    }
    void link_location() {
        gp[edi] = load(0x17b46e, gp[edx] + 0x44);
        word(eax, read(0x17b471, gp[esi], 2));
        push(0x17b474, gp[ebp]);
        gp[ebp] = offset(gp[ebx], location_size);
        gp[ebp] = flags.plus(gp[ebp], gp[edi], 4);
        flags.minus(gp[eax] & 0xffff, 0xffff, 2);
        if (flags.zf) gp[eax] = none;
        else {
            byte(ecx, 0x17b48f, gp[esp] + 0x28);
            gp[eax] = flags.logic(gp[eax] & 0x7fff, 4);
            set_low_byte(gp[ecx], flags.minus(0, low_byte(gp[ecx]), 1));
            gp[ecx] = flags.borrow(gp[ecx], gp[ecx], 4);
            gp[ecx] = flags.logic(gp[ecx] & 0x8000, 4);
            gp[eax] = flags.logic(gp[eax] | gp[ecx], 4);
        }
        store(0x17b4a4, gp[ebp] + 2, 2, gp[eax]);
        gp[esi] = flags.plus(gp[esi], 4, 4);
        gp[edi] = gp[ebp] + 8;
        gp[ecx] = 13;
        this->template transfer<true>(0x17b4b3);
        gp[esi] = slot(0x17b4b5, 0x20);
        const auto datum = signed_short(read(0x17b4b9, gp[esi] + 0x20, 2));
        const auto direct = native_indexed_gate_transfer::attempt<0x17b4bdu>(*this, datum);
        if (!direct.admitted) {
            gp[edx] = datum;
            child(0x17b4bd, 0x3eb10);
        }
        const bool adjust = low();
        if (direct.admitted ? direct.matched : adjust) {
            gp[eax] = load(0x17b4c6, gp[esi] + 0x48);
            flags.minus(gp[eax], none, 4);
            if (!flags.zf) move_to_origin();
        }
        gp[ecx] = signed_short(read(0x17b52c, gp[esp] + 0x24, 2));
        gp[edx] = load(0x17b531, gp[esi] + 0x7c + gp[ecx] * 4);
        gp[eax] = gp[esi] + 0x7c + gp[ecx] * 4;
        store(0x17b539, gp[ebp] + 4, 4, gp[edx]);
        gp[ebp] = pop(0x17b53c);
        gp[edi] = pop(0x17b53d);
        store(0x17b53e, gp[eax], 4, gp[ebx]);
    }
    void allocate() {
        gp[edx] = load(0x17b450, location_pool);
        gp[esp] = flags.minus(gp[esp], 12, 4);
        push(0x17b459, gp[ebx]);
        push(0x17b45a, gp[esi]);
        push(0x17b45b, gp[edi]);
        gp[esi] = gp[eax];
        gp[ebx] = this->allocate_handle(0x17b45e);
        flags.minus(gp[ebx], none, 4);
        const bool exhausted = flags.zf;
        if (exhausted) {
            gp[ecx] = load(0x17b54a, 0x51df54);
            gp[eax] = load(0x17b550, gp[ecx] + 8);
            gp[ecx] = signed_short(read(0x17b553, gp[ecx] + 2, 2));
            gp[edi] = load(0x17b557, 0x48c7ac);
            gp[ecx] = flags.product(gp[ecx], 60);
            gp[edx] = flags.minus(gp[eax], gp[edi], 4);
            flags.minus(gp[edx], gp[ecx], 4);
            if (!flags.zf && !less()) store(0x17b568, 0x48c7ac, 4, gp[eax]);
            gp[edi] = pop(0x17b56d);
        } else link_location();
        gp[esi] = pop(exhausted ? 0x17b56e : 0x17b540);
        gp[eax] = gp[ebx];
        gp[ebx] = pop(exhausted ? 0x17b571 : 0x17b543);
        gp[esp] = flags.plus(gp[esp], 12, 4);
        finish(exhausted ? 0x17b575 : 0x17b547, 12);
    }

    // The marker transform is optional. Use the provided object node when
    // present, otherwise copy the named input vector. Keep the source's
    // unordered compare via the AH status byte for zero and unit scale.
    bool different(__m128 a, __m128 b) {
        flags.scalar_compare(a, b, true);
        const Word status = low_byte(flags.bits() | 2);
        gp[eax] = (gp[eax] & 0xffff00ff) | (status << 8);
        flags.logic(status & 0x44, 1);
        return flags.pf;
    }
    void transform_point() {
        auto& x = s.xmm;
        x[0] = scalar(0x17b5be, gp[ecx]);
        x[1] = scalar(0x17b5c2, gp[edx]);
        x[2] = scalar(0x17b5c6, gp[edx] + 4);
        x[3] = scalar(0x17b5cb, gp[edx] + 8);
        for (Word axis = 0; axis != 3; ++axis) {
            auto& lane = x[axis + 1];
            lane = _mm_sub_ss(lane, scalar(0x17b5d0 + 5 * axis, gp[ecx] + 0x28 + 4 * axis));
        }
        if (different(x[0], x[7])) {
            x[0] = x[7];
            x[0] = _mm_div_ss(x[0], scalar(0x17b5eb, gp[ecx]));
            x[1] = product(x[0], x[1]);
            x[4] = product(x[0], x[2]);
            x[0] = product(x[0], x[3]);
            x[2] = x[4];
            x[3] = x[0];
        }
        {
            const Row node(*this, gp[ecx]);
            x[0] = node.real(0x17b60a, Field<Word>{12});
            x[4] = node.real(0x17b60f, Field<Word>{8});
            x[0] = product(x[0], x[3]);
            x[4] = product(x[4], x[2]);
            x[0] = sum(x[0], x[4]);
            x[4] = product(node.real(0x17b620, Field<Word>{4}), x[1]);
            x[0] = sum(x[0], x[4]);
            x[4] = node.real(0x17b62d, Field<Word>{20});
        }
        spill(0x17b632, 0x10, x[0]);
        x[0] = product(scalar(0x17b638, gp[ecx] + 24), x[3]);
        x[4] = product(x[4], x[2]);
        x[0] = sum(x[0], x[4]);
        x[4] = product(scalar(0x17b649, gp[ecx] + 16), x[1]);
        x[0] = sum(x[0], x[4]);
        spill(0x17b656, 0x14, x[0]);
        const Row node(*this, gp[ecx]);
        x[0] = product(node.real(0x17b65c, Field<Word>{36}), x[3]);
        x[3] = product(node.real(0x17b665, Field<Word>{32}), x[2]);
        x[2] = node.real(0x17b66e, Field<Word>{28});
        x[0] = sum(x[0], x[3]);
        x[2] = product(x[2], x[1]);
        x[0] = sum(x[0], x[2]);
    }
    void transform_direction() {
        auto& x = s.xmm;
        gp[eax] = load(0x17b5a2, gp[eax] + 12);
        x[1] = scalar(0x17b5a5, gp[ecx]);
        gp[edx] = flags.product(signed_short(gp[edx] & 0xffff), 28);
        gp[edx] = flags.plus(gp[edx], gp[eax], 4);
        if (different(x[1], x[0])) transform_point();
        else {
            spill(0x17b681, 0x10, x[0]);
            spill(0x17b687, 0x14, x[0]);
        }
        x[1] = scalar(0x17b68d, gp[edx] + 16);
        x[5] = scalar(0x17b692, gp[edx] + 20);
        x[4] = scalar(0x17b697, gp[ecx] + 12);
        x[2] = scalar(0x17b69c, gp[ecx] + 8);
        x[3] = scalar(0x17b6a1, gp[ecx] + 20);
        gp[ebx] = slot(0x17b6a6, 20);
        gp[edi] = slot(0x17b6aa, 16);
        x[2] = product(x[2], x[1]);
        x[4] = sum(product(x[4], x[5]), x[2]);
        x[2] = scalar(0x17b6ba, gp[ecx] + 4);
        x[3] = product(x[3], x[1]);
        spill(0x17b6c3, 24, x[0]);
        x[0] = scalar(0x17b6c9, gp[edx] + 12);
        gp[ebp] = slot(0x17b6ce, 24);
        x[2] = product(x[2], x[0]);
        x[4] = sum(x[4], x[2]);
        {
            const Row node(*this, gp[ecx]);
            x[2] = product(node.real(0x17b6da, Field<Word>{24}), x[5]);
            x[2] = sum(x[2], x[3]);
            x[3] = product(node.real(0x17b6e7, Field<Word>{16}), x[0]);
            x[2] = sum(x[2], x[3]);
            x[3] = product(node.real(0x17b6f4, Field<Word>{36}), x[5]);
            x[5] = product(node.real(0x17b6fd, Field<Word>{32}), x[1]);
            x[1] = node.real(0x17b706, Field<Word>{28});
            x[3] = sum(x[3], x[5]);
            x[1] = product(x[1], x[0]);
            x[3] = sum(x[3], x[1]);
        }
        spill(0x17b717, 28, x[4]);
        spill(0x17b71d, 32, x[2]);
        spill(0x17b723, 36, x[3]);
    }

    void copy_direction() {
        auto& x = s.xmm;
        gp[ecx] = signed_short(gp[edx] & 0xffff);
        gp[edx] = load(0x17b72e, gp[eax] + 12);
        gp[ecx] = flags.product(gp[ecx], 28);
        gp[eax] = gp[ecx] + gp[edx];
        gp[ecx] = gp[eax];
        {
            const Row vector(*this, gp[ecx]);
            gp[edi] = vector.get(0x17b739, Field<Word>{0});
            gp[ebx] = vector.get(0x17b73b, Field<Word>{4});
            gp[ebp] = vector.get(0x17b73e, Field<Word>{8});
        }
        gp[eax] = flags.plus(gp[eax], 12, 4);
        gp[edx] = load(0x17b744, gp[eax]);
        gp[ecx] = load(0x17b746, gp[eax] + 4);
        save(0x17b749, 28, gp[edx]);
        gp[edx] = load(0x17b74d, gp[eax] + 8);
        x[4] = local(0x17b750, 28);
        save(0x17b756, 32, gp[ecx]);
        x[2] = local(0x17b75a, 32);
        save(0x17b760, 36, gp[edx]);
        x[3] = local(0x17b764, 36);
    }
    void normalize() {
        auto& x = s.xmm;
        auto& f = s.fp;
        gp[eax] = gp[esp] + 16;
        gp[ecx] = gp[esp] + 28;
        if (!native_frame_compute_perpendicular::transfer_port(*this, 0x17b772u, 0x17b777u))
            child(0x17b772, 0x11f9c0);
        auto square = [&](Word pc, Word offset) {
            const auto value = extended(pc, gp[esp] + offset);
            f.st(0) = fp::mul(f.st(0), value);
        };
        auto accumulate = [&] {
            f.st(1) = fp::add(f.st(1), f.st(0));
            f.pop();
        };
        this->extend(0x17b777, gp[esp] + 24);
        square(0x17b77b, 24);
        x[0] = local(0x17b77f, 24);
        this->extend(0x17b785, gp[esp] + 20);
        x[1] = local(0x17b789, 20);
        square(0x17b78f, 20);
        accumulate();
        this->extend(0x17b795, gp[esp] + 16);
        square(0x17b799, 16);
        accumulate();
        f.st(0) = fp::root(f.st(0));
        single(0x17b7a1, gp[esp] + 12, false);
        f.st(0) = std::fabs(f.st(0));
        this->extend(0x17b7a7, 0x46a0ec);
        this->compare_pop(0x17b7ad);
        this->discard(0x17b7af);
        if (!flags.cf && !flags.zf) {
            x[5] = local(0x17b7e1, 16);
            return;
        }
        x[6] = x[7];
        x[6] = _mm_div_ss(x[6], local(0x17b7b6, 12));
        x[5] = x[6];
        x[5] = product(x[5], local(0x17b7bf, 16));
        x[1] = product(x[1], x[6]);
        x[0] = product(x[0], x[6]);
        spill(0x17b7cd, 16, x[5]);
        spill(0x17b7d3, 20, x[1]);
        spill(0x17b7d9, 24, x[0]);
    }
    void write_matrix() {
        auto& x = s.xmm;
        gp[ecx] = slot(0x17b7e7, 28);
        gp[edx] = slot(0x17b7eb, 32);
        write_scalar(0x17b7ef, gp[esi] + 4, x[7]);
        gp[eax] = gp[esi] + 8;
        store(0x17b7f7, gp[eax], 4, gp[ecx]);
        gp[ecx] = slot(0x17b7f9, 36);
        store(0x17b7fd, gp[eax] + 4, 4, gp[edx]);
        store(0x17b800, gp[eax] + 8, 4, gp[ecx]);
        gp[eax] = slot(0x17b803, 16);
        gp[ecx] = slot(0x17b807, 20);
        x[7] = product(x[0], x[2]);
        x[6] = product(x[1], x[3]);
        x[0] = product(x[0], x[4]);
        x[3] = product(x[3], x[5]);
        x[0] = _mm_sub_ss(x[0], x[3]);
        write_scalar(0x17b825, gp[esi] + 24, x[0]);
        x[0] = _mm_setzero_ps();
        x[2] = product(x[2], x[5]);
        x[1] = product(x[1], x[4]);
        gp[edx] = gp[esi] + 32;
        x[6] = _mm_sub_ss(x[6], x[7]);
        write_scalar(0x17b83c, gp[esi] + 20, x[6]);
        x[2] = _mm_sub_ss(x[2], x[1]);
        write_scalar(0x17b845, gp[esi] + 28, x[2]);
        store(0x17b84a, gp[edx], 4, gp[eax]);
        gp[eax] = slot(0x17b84c, 24);
        store(0x17b850, gp[edx] + 4, 4, gp[ecx]);
        store(0x17b853, gp[edx] + 8, 4, gp[eax]);
        gp[eax] = gp[esi] + 44;
        write_scalar(0x17b859, gp[eax], x[0]);
        write_scalar(0x17b85d, gp[eax] + 4, x[0]);
        write_scalar(0x17b862, gp[eax] + 8, x[0]);
        store(0x17b867, gp[eax], 4, gp[edi]);
        store(0x17b869, gp[eax] + 4, 4, gp[ebx]);
        gp[edi] = pop(0x17b86c);
        store(0x17b86d, gp[eax] + 8, 4, gp[ebp]);
        gp[ebp] = pop(0x17b870);
        gp[ebx] = pop(0x17b871);
    }
    void basis() {
        word(ecx, read(0x17b580, gp[eax], 2));
        s.xmm[0] = _mm_setzero_ps();
        s.xmm[7] = scalar(0x17b586, one);
        gp[esp] = flags.minus(gp[esp], 28, 4);
        push(0x17b591, gp[ebx]);
        store(0x17b592, gp[esi], 2, gp[ecx]);
        gp[ecx] = load(0x17b595, gp[eax] + 4);
        flags.logic(gp[ecx], 4);
        push(0x17b59a, gp[ebp]);
        push(0x17b59b, gp[edi]);
        if (flags.zf) copy_direction();
        else transform_direction();
        normalize();
        write_matrix();
        gp[esp] = flags.plus(gp[esp], 28, 4);
        finish(0x17b875);
    }

    Word symbol(Word id) { return source_effect_compiled_symbol_tu15(s.memory, id); }
    void find_any() {
        gp[edx] = slot(0x17b228, 0x73c);
        gp[edx] = flags.plus(gp[edx], 24, 4);
        do {
            flags.minus(load(0x17b232, gp[edx]), symbol(0x30000d9), 4);
            if (flags.zf) {
                save(0x17b244, 24, gp[ecx]);
                break;
            }
            gp[ecx] = flags.increment(gp[ecx], 4, false);
            gp[edx] = flags.plus(gp[edx], 28, 4);
            flags.minus(gp[ecx], gp[ebx], 4);
        } while (less());
    }
    void node() {
        gp[eax] = slot(0x17b267, 0x734);
        flags.minus(gp[eax], none, 4);
        gp[edx] = slot(0x17b271, 0x73c);
        save(0x17b278, 40, gp[ebx]);
        save(0x17b27c, 44, gp[edx]);
        if (flags.zf) {
            store(0x17b2be, gp[esp] + 32, 2, 0xffff);
            save(0x17b2c5, 36, 0);
            return;
        }
        gp[edx] = load(0x17b282, 0x4ecbd0);
        gp[edx] = load(0x17b288, gp[edx] + 0x44);
        gp[ecx] = flags.logic(0, 4);
        flags.minus(gp[esi], none, 4);
        set_low_byte(gp[ecx], flags.zf);
        gp[eax] = this->object_index(gp[eax]);
        gp[eax] = load(0x17b29b, gp[edx] + gp[eax] * 4 + 8);
        gp[edx] = signed_short(read(0x17b29f, gp[eax] + 0x116, 2));
        gp[ecx] = flags.increment(gp[ecx], 4, true);
        gp[ecx] = flags.logic(gp[ecx] & gp[esi], 4);
        store(0x17b2a9, gp[esp] + 32, 2, gp[ecx]);
        gp[ecx] = flags.product(signed_short(gp[ecx] & 0xffff), 52);
        gp[edx] = flags.plus(gp[edx], gp[eax], 4);
        gp[ecx] = flags.plus(gp[ecx], gp[edx], 4);
        save(0x17b2b8, 36, gp[ecx]);
    }
    bool named() {
        if (!positive(gp[ebx])) return false;
        gp[edx] = flags.logic(0, 4);
        positive(gp[ebx]);
        gp[eax] = slot(0x17b311, 0x73c);
        gp[eax] = flags.plus(gp[eax], 24, 4);
        do {
            flags.minus(load(0x17b320, gp[eax]), gp[edi], 4);
            if (flags.zf) {
                flags.minus(gp[edx], none, 4);
                return !flags.zf;
            }
            gp[edx] = flags.increment(gp[edx], 4, false);
            gp[eax] = flags.plus(gp[eax], 28, 4);
            flags.minus(gp[edx], gp[ebx], 4);
        } while (less());
        return false;
    }
    void alternate_markers() {
        gp[ecx] = flags.product(gp[esi], 0x70);
        gp[eax] = flags.minus(16, gp[esi], 4);
        push(0x17b380, gp[eax]);
        gp[eax] = slot(0x17b381, 0x738);
        gp[edx] = gp[esp] + 0x34 + gp[ecx];
        push(0x17b38c, gp[edx]);
        push(0x17b38d, gp[edi]);
        push(0x17b38e, gp[eax]);
        child(0x17b38f, 0x16918f);
        gp[edx] = signed_short(gp[eax] & 0xffff);
        gp[eax] = flags.logic(0, 4);
        if (positive(gp[edx])) {
            do {
                gp[ebx] = slot(0x17b3a0, 16);
                gp[ecx] = gp[eax] + gp[esi];
                gp[edi] = flags.shift(1, low_byte(gp[ecx]), 4);
                gp[ebx] = flags.logic(gp[ebx] | gp[edi], 4);
                gp[eax] = flags.increment(gp[eax], 4, false);
                flags.minus(gp[eax], gp[edx], 4);
                save(0x17b3b3, 16, gp[ebx]);
            } while (less());
        }
        gp[esi] = flags.plus(gp[esi], gp[edx], 4);
    }
    bool fallback_marker() {
        gp[eax] = slot(0x17b337, 0x734);
        flags.minus(gp[eax], none, 4);
        if (!flags.zf) {
            push(0x17b347, 16);
            push(0x17b349, gp[edi]);
            push(0x17b34a, gp[eax]);
            this->clear_low(gp[ecx]);
            gp[ebx] = gp[esp] + 0x3c;
            child(0x17b351, 0xbad60);
            gp[esi] = signed_short(gp[eax] & 0xffff);
            if (!flags.logic(gp[esi], 4)) {
                flags.minus(gp[edi], symbol(0x400054f), 4);
                if (flags.zf) gp[esi] = 1;
            }
            flags.minus(slot(0x17b36a, 0x738), none, 4);
            if (!flags.zf) alternate_markers();
            flags.logic(gp[esi], 4);
            gp[ebx] = slot(0x17b3bd, 0x740);
            if (!flags.zf) return false;
        }
        gp[edx] = slot(0x17b3c6, 24);
        flags.minus(gp[edx], none, 4);
        return !flags.zf;
    }
    void place() {
        gp[edi] = flags.logic(0, 4);
        if (!positive(gp[esi])) return;
        gp[ebx] = gp[esp] + 48;
        do {
            gp[eax] = slot(0x17b3f0, 16);
            gp[ecx] = gp[edi];
            gp[edx] = flags.shift(1, low_byte(gp[ecx]), 4);
            flags.logic(gp[eax] & gp[edx], 4);
            gp[edx] = slot(0x17b3ff, 20);
            set_low_byte(gp[ecx], !flags.zf);
            gp[eax] = gp[ebx];
            push(0x17b408, gp[ecx]);
            push(0x17b409, gp[edx]);
            push(0x17b40a, gp[ebp]);
            child(0x17b40b, 0x17b450);
            flags.minus(gp[eax], none, 4);
            if (flags.zf) break;
            gp[edi] = flags.increment(gp[edi], 4, false);
            gp[ebx] = flags.plus(gp[ebx], 0x70, 4);
            flags.minus(gp[edi], gp[esi], 4);
        } while (less());
        gp[ebx] = slot(0x17b41d, 0x740);
    }
    void populate() {
        gp[ecx] = load(0x17b2cd, gp[edi] + 12);
        gp[eax] = flags.logic(0, 4);
        positive(gp[ecx]);
        save(0x17b2d4, 20, gp[eax]);
        if (flags.zf || less()) return;
        for (;;) {
            gp[edx] = load(0x17b2e4, gp[edi] + 16);
            gp[edi] = load(0x17b2e7, gp[edx] + gp[eax] * 4);
            gp[esi] = flags.logic(0, 4);
            flags.minus(gp[edi], symbol(0x700054e), 4);
            save(0x17b2f2, 16, 0);
            if (flags.zf) gp[edi] = load(0x17b2fc, gp[ebp] + 12);
            if (flags.logic(gp[edi], 4) && (named() || fallback_marker())) {
                gp[esi] = gp[esp] + 48;
                gp[eax] = gp[esp] + 32;
                child(0x17b3d7, 0x17b580);
                gp[esi] = 1;
            }
            place();
            gp[eax] = slot(0x17b424, 20);
            gp[ecx] = slot(0x17b428, 28);
            gp[edx] = load(0x17b42c, gp[ecx] + 12);
            gp[eax] = flags.increment(gp[eax], 4, false);
            flags.minus(gp[eax], gp[edx], 4);
            save(0x17b432, 20, gp[eax]);
            if (!less()) break;
            gp[edi] = slot(0x17b2e0, 28);
        }
    }
    void initialize() {
        gp[esp] = flags.minus(gp[esp], 0x720, 4);
        push(0x17b1f6, gp[ebx]);
        gp[ebx] = slot(0x17b1f7, 0x734);
        push(0x17b1fe, gp[ebp]);
        gp[ebp] = offset(gp[eax], effect_size);
        push(0x17b20d, gp[esi]);
        gp[esi] = gp[ecx];
        gp[ecx] = load(0x17b210, effect_pool);
        push(0x17b216, gp[edi]);
        gp[ebp] = flags.plus(gp[ebp], load(0x17b217, gp[ecx] + 0x44), 4);
        gp[ecx] = flags.logic(0, 4);
        positive(gp[ebx]);
        save(0x17b21e, 24, none);
        if (!flags.zf && !less()) find_any();
        gp[edx] = load(0x17b248, gp[ebp] + 4);
        gp[ecx] = load(0x17b24b, definition_table);
        gp[edx] = definition_index(gp[edx]);
        gp[edi] = load(0x17b25a, gp[edx] + gp[ecx] + 8);
        save(0x17b25e, 28, gp[edi]);
        child(0x17b262, 0x17a230);
        node();
        populate();
        gp[edi] = pop(0x17b43c);
        gp[esi] = pop(0x17b43d);
        gp[ebp] = pop(0x17b43e);
        gp[ebx] = pop(0x17b43f);
        gp[esp] = flags.plus(gp[esp], 0x720, 4);
        finish(0x17b446, 16);
    }
    void execute() {
        if constexpr (Entry == 0x17b1f0) initialize();
        else if constexpr (Entry == 0x17b450) allocate();
        else if constexpr (Entry == 0x17b580) basis();
        else static_assert(Entry == 0, "Unknown TU1.5 effect location entry");
    }
};
} // namespace halo2::native_effect_runtime
