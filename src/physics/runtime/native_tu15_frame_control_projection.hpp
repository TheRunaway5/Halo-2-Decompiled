#pragma once

#include "physics/runtime/physics_contact_runtime_internal.hpp"
#include "physics/runtime/native_tu15_frame_player_boundary.hpp"

namespace halo2::native_frame_control_projection {
namespace player = native_frame_player;
namespace tick = native_object_tick_detail;
namespace fp = physics_step_detail;
using enum tick::boundary::Register;
using player::Word;
using player::DataArray;
using player::ObjectHeader;
using player::Player;
using player::scalar;
using player::bits;
using player::add_ss;
using player::sub_ss;
using player::mul_ss;
using player::none;
using player::players;
using player::game;
using player::objects;
using player::widen16;

struct Vector { Word x, y, z; };
static_assert(sizeof(Vector) == 12);
inline constexpr Word player_context = 0x4f54f0, session = 0x51df50;
inline constexpr Word last(Word pc) {
    switch (pc) {
    case 0xe8a30: return 0xe8d4b;
    case 0xe8f10: return 0xe8f63;
    case 0x14f8f0: return 0x14fb52;
    case 0x13b590: return 0x13b609;
    default: return 0;
    }
}

template<Word entry, class State, class Services>
struct Control : player::Frame<State, Services, entry, last(entry)> {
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

    // Preserve the Xbox load order if any byte of a vector is observed
    // or unavailable. The three register destinations are live on faults.
    void vector(Word pc_x, Word pc_y, Word pc_z, Word address, unsigned x, unsigned y, unsigned z) {
        if (const auto value = this->template ordinary<Vector>(address)) {
            gp[x] = value->x;
            gp[y] = value->y;
            gp[z] = value->z;
        } else {
            gp[x] = read(pc_x, address);
            gp[y] = read(pc_y, address + 4);
            gp[z] = read(pc_z, address + 8);
        }
    }
    void save(Word pc, Word offset, unsigned lane) { write(pc, slot(offset), bits(s.xmm[lane])); }
    __m128 read_scalar(Word pc, Word address) { return scalar(read(pc, address)); }

    // E8A30 assembles four vectors in caller-visible scratch. Normalize
    // through the installed 30BD0 route. TU1.5 tests the returned length
    // with UCOMISS / LAHF / TEST AH,44h, including the unordered case.
    void normalize(bool spatial) {
        auto &x = s.xmm;
        if (!spatial) {
            x[0] = _mm_setzero_ps();
            save(0xe8abb, 24, 0);
        }
        call(spatial ? 0xe8a5b : 0xe8ac1, 0x30bd0);
        const unsigned zero = spatial ? 6 : 1;
        x[zero] = _mm_setzero_ps();
        flags.scalar_compare(x[0], x[zero], true);
        s.set(eax, flags.bits() | 2, 1, 8);
        flags.logic((gp[eax] >> 8) & 0x44, 1);
        if (!flags.pf) {
            gp[ecx] = gp[edi];
            const Word pc = spatial ? 0xe8a6e : 0xe8ad4;
            vector(pc, pc + 2, pc + 5, gp[ecx], edx, eax, ecx);
            write(pc + 8, slot(16), gp[edx]);
            write(pc + 12, slot(20), gp[eax]);
            write(pc + 16, slot(24), gp[ecx]);
            byte(ebx, flags.logic(0, 1));
        }
        if (spatial) {
            gp[edx] = read(0xe8a84, 0x474d04);
            vector(0xe8a8a, 0xe8a8c, 0xe8a8f, gp[edx], eax, ecx, edx);
            x[3] = read_scalar(0xe8a92, slot(16));
            x[0] = read_scalar(0xe8a98, slot(20));
            write(0xe8a9e, slot(40), gp[eax]);
            x[5] = read_scalar(0xe8aa2, slot(40));
            write(0xe8aa8, slot(44), gp[ecx]);
            x[2] = read_scalar(0xe8aac, slot(44));
            write(0xe8ab2, slot(48), gp[edx]);
        } else {
            x[0] = read_scalar(0xe8aea, slot(20));
            x[3] = read_scalar(0xe8af0, slot(16));
            x[6] = _mm_setzero_ps();
            x[5] = sub_ss(x[1], x[0]);
            x[2] = x[3];
            save(0xe8b03, 40, 5);
            save(0xe8b09, 44, 2);
            save(0xe8b0f, 48, 1);
        }
    }
    void finish(Word site) {
        gp[ebp] = pop(site);
        gp[ebx] = pop(site + 1);
        return_to(site + 5, 56, 12);
    }
    void degenerate() {
        gp[eax] = read(0xe8b19, slot(76));
        if (flags.logic(gp[eax], 4)) write(0xe8b21, gp[eax], 0, 2);
        if (!flags.logic(gp[ebp], 4)) return finish(0xe8d46);
        byte(eax, read(0xe8b2e, slot(68), 1));
        // Copy one word at a time. The output may alias the input.
        if (result()) {
            gp[edx] = read(0xe8b36, gp[esi]);
            write(0xe8b38, gp[ebp], gp[edx]);
            gp[eax] = read(0xe8b3b, gp[esi] + 4);
            write(0xe8b3e, gp[ebp] + 4, gp[eax]);
            gp[ecx] = read(0xe8b41, gp[esi] + 8);
            write(0xe8b44, gp[ebp] + 8, gp[ecx]);
            return finish(0xe8b47);
        }
        gp[eax] = read(0xe8b4f, gp[esi]);
        gp[edx] = gp[ebp];
        write(0xe8b53, gp[edx], gp[eax]);
        gp[ecx] = read(0xe8b55, gp[esi] + 4);
        write(0xe8b58, gp[edx] + 4, gp[ecx]);
        gp[eax] = read(0xe8b5b, gp[esi] + 8);
        write(0xe8b5e, gp[edx] + 8, gp[eax]);
        gp[ecx] = slot(16);
        gp[eax] = gp[ebp];
        write(0xe8b67, gp[ebp] + 8, bits(s.xmm[6]));
        call(0xe8b6c, 0x122b60);
        return finish(0xe8b71);
    }
    void project() {
        auto &x = s.xmm;
        x[4] = read_scalar(0xe8b79, slot(24));
        byte(eax, read(0xe8b7f, slot(68), 1));
        flags.logic(gp[eax], 1);
        x[1] = sub_ss(x[6], x[3]);
        save(0xe8b8c, 28, 1);
        x[1] = sub_ss(x[6], x[0]);
        save(0xe8b99, 32, 1);
        x[1] = sub_ss(x[6], x[4]);
        save(0xe8ba6, 36, 1);
        x[1] = sub_ss(x[6], x[5]);
        save(0xe8bb3, 52, 1);
        x[1] = sub_ss(x[6], x[2]);
        x[2] = mul_ss(x[2], read_scalar(0xe8bc0, gp[esi] + 4));
        save(0xe8bc5, 56, 1);
        x[1] = x[6];
        x[1] = sub_ss(x[1], read_scalar(0xe8bce, slot(48)));
        save(0xe8bd4, 60, 1);
        x[1] = read_scalar(0xe8bda, gp[edi] + 4);
        x[1] = mul_ss(x[1], x[0]);
        x[0] = mul_ss(x[0], read_scalar(0xe8be3, gp[esi] + 4));
        if (!flags.zf) {
            x[7] = read_scalar(0xe8bea, gp[edi] + 8);
            x[7] = mul_ss(x[7], x[4]);
            x[4] = mul_ss(x[4], read_scalar(0xe8bf3, gp[esi] + 8));
            x[1] = add_ss(x[1], x[7]);
            x[7] = read_scalar(0xe8bfc, gp[edi]);
            x[7] = mul_ss(x[7], x[3]);
            x[1] = add_ss(x[1], x[7]);
            save(0xe8c08, 68, 1);
            x[1] = read_scalar(0xe8c0e, gp[esi]);
            x[1] = mul_ss(x[1], x[3]);
            x[3] = read_scalar(0xe8c16, slot(48));
            x[3] = mul_ss(x[3], read_scalar(0xe8c1c, gp[esi] + 8));
            x[1] = add_ss(x[1], x[0]);
            x[0] = read_scalar(0xe8c25, gp[esi]);
            x[0] = mul_ss(x[0], x[5]);
            x[1] = add_ss(x[1], x[4]);
            x[0] = add_ss(x[0], x[3]);
        } else {
            x[4] = read_scalar(0xe8c37, gp[edi]);
            x[4] = mul_ss(x[4], x[3]);
            x[1] = add_ss(x[1], x[4]);
            save(0xe8c43, 68, 1);
            x[1] = read_scalar(0xe8c49, gp[esi]);
            x[1] = mul_ss(x[1], x[3]);
            x[1] = add_ss(x[1], x[0]);
            x[0] = read_scalar(0xe8c55, gp[esi]);
            x[0] = mul_ss(x[0], x[5]);
        }
        gp[eax] = read(0xe8c5d, 0x474d10);
        s.fp.push(fp::ext(fp::f(read(0xe8c62, slot(68)))));
        x[3] = read_scalar(0xe8c66, gp[eax] + 4);
        s.fp.st(0) = std::fabs(s.fp.st(0));
        x[3] = mul_ss(x[3], read_scalar(0xe8c6d, gp[esi] + 4));
        x[0] = add_ss(x[0], x[2]);
        x[2] = read_scalar(0xe8c76, gp[eax] + 8);
        x[2] = mul_ss(x[2], read_scalar(0xe8c7b, gp[esi] + 8));
        x[2] = add_ss(x[2], x[3]);
        x[3] = read_scalar(0xe8c84, gp[esi]);
        x[3] = mul_ss(x[3], read_scalar(0xe8c88, gp[eax]));
        s.fp.push(fp::ext(fp::f(read(0xe8c8c, 0x46a0cc))));
        x[2] = add_ss(x[2], x[3]);
        save(0xe8c96, 12, 2);
        x[2] = read_scalar(0xe8c9c, 0x456918);
        s.compare_and_pop(s.fp.st(1));
        s.fp.pop();
        save(0xe8ca8, 72, 1);
        save(0xe8cae, 8, 2);
        if (!flags.cf && !flags.zf) {
            x[2] = read_scalar(0xe8cb6, 0x46a240);
            save(0xe8cbe, 8, 2);
        }
    }
    bool exceeds(Word first, Word offset, Word second, Word threshold) {
        s.fp.push(fp::ext(fp::f(read(first, slot(offset)))));
        s.fp.st(0) = std::fabs(s.fp.st(0));
        s.fp.push(fp::ext(fp::f(read(second, threshold))));
        std::swap(s.fp.st(0), s.fp.st(1));
        s.compare_and_pop(s.fp.st(1));
        s.fp.pop();
        return !flags.cf && !flags.zf;
    }
    void select_axis() {
        if (exceeds(0xe8cc4, 72, 0xe8cca, slot(8))) byte(ecx, 1);
        else byte(ecx, flags.logic(0, 1));
        if (exceeds(0xe8cdc, 12, 0xe8ce2, 0x46a194)) byte(eax, 1);
        else byte(eax, flags.logic(0, 1));
        if (flags.logic(gp[ecx], 1) || result()) {
            flags.scalar_compare(s.xmm[1], s.xmm[6], false);
            gp[eax] = flags.cf ? 1 : flags.logic(0, 4);
        } else {
            flags.scalar_compare(s.xmm[0], s.xmm[6], false);
            gp[eax] = flags.cf ? 3 : 2;
        }
        gp[ecx] = read(0xe8d1f, slot(76));
        if (flags.logic(gp[ecx], 4)) write(0xe8d27, gp[ecx], gp[eax], 2);
        if (flags.logic(gp[ebp], 4)) {
            gp[ecx] = gp[eax] * (sizeof(Vector) / 4);
            gp[edx] = slot(16 + 4 * gp[ecx]);
            vector(0xe8d35, 0xe8d37, 0xe8d3a, gp[edx], eax, ecx, edx);
            write(0xe8d3d, gp[ebp], gp[eax]);
            write(0xe8d40, gp[ebp] + 4, gp[ecx]);
            write(0xe8d43, gp[ebp] + 8, gp[edx]);
        }
    }
    void movement() {
        gp[esp] = flags.minus(gp[esp], 56, 4);
        byte(ecx, read(0xe8a33, slot(60), 1));
        if (const auto value = this->template ordinary<Vector>(gp[eax])) {
            gp[edx] = value->y;
            flags.logic(gp[ecx], 1);
            gp[ecx] = value->x;
            gp[eax] = value->z;
        } else {
            gp[edx] = read(0xe8a37, gp[eax] + 4);
            flags.logic(gp[ecx], 1);
            gp[ecx] = read(0xe8a3c, gp[eax]);
            gp[eax] = read(0xe8a3e, gp[eax] + 8);
        }
        push(0xe8a41, gp[ebx]);
        push(0xe8a42, gp[ebp]);
        gp[ebp] = read(0xe8a43, slot(72));
        write(0xe8a47, slot(24), gp[eax]);
        byte(ebx, 1);
        write(0xe8a4d, slot(20), gp[edx]);
        write(0xe8a51, slot(16), gp[ecx]);
        gp[eax] = slot(16);
        normalize(!flags.zf);
        if (!flags.logic(gp[ebx], 1)) return degenerate();
        project();
        select_axis();
        finish(0xe8d46);
    }

    Word rows(Word pc, Word table) {
        const Word address = table + offsetof(DataArray, data);
        if (const auto base = this->template ordinary<Word>(address)) return *base;
        return read(pc, address);
    }
    void interrupt() {
        gp[edx] = read(0xe8f10, objects);
        gp[edx] = rows(0xe8f16, gp[edx]);
        gp[eax] = flags.logic(gp[ecx] & 0xffff, 4);
        gp[eax] *= sizeof(ObjectHeader) / 4;
        gp[eax] = read(0xe8f23, gp[edx] + gp[eax] * 4 + offsetof(ObjectHeader, object));
        push(0xe8f27, gp[esi]);
        gp[esi] = widen16(read(0xe8f28, gp[eax] + 0x346, 2));
        gp[esi] = flags.plus(gp[esi], gp[eax], 4);
        gp[eax] = read(0xe8f31, 0x473d28 + gp[edi] * 4);
        gp[eax] = read(0xe8f38, gp[eax] + 12);
        if (flags.logic(gp[eax], 4)) {
            push(0xe8f3f, gp[edi]);
            push(0xe8f40, gp[ecx]);
            const auto target = gp[eax];
            push(0xe8f41, 0xe8f43);
            this->enter(target, [&](State &v) { this->services(v, target, 0xe8f41); });
            if (!player::admissible(s, cursor, entry, last(entry))) throw player::Resume{0xe8f43};
        }
        gp[ecx] = flags.logic(gp[edi] & 31, 4);
        gp[edx] = flags.shift(1, gp[ecx], 4);
        gp[eax] = flags.right(gp[edi], 5, 4, true);
        gp[ecx] = read(0xe8f54, gp[esi] + 4 + gp[eax] * 4);
        gp[eax] = gp[esi] + 4 + gp[eax] * 4;
        gp[edx] = ~gp[edx];
        gp[ecx] = flags.logic(gp[ecx] & gp[edx], 4);
        write(0xe8f60, gp[eax], gp[ecx]);
        gp[esi] = pop(0xe8f62);
        return_to(0xe8f63, 0, 0);
    }
    void cluster() {
        push(0x13b590, gp[esi]);
        gp[esi] = read(0x13b591, game);
        gp[eax] = widen16(read(0x13b597, gp[esi] + 0x11fa, 2));
        push(0x13b59e, gp[edi]);
        gp[edi] = flags.logic(none, 4);
        gp[eax] = flags.increment(gp[eax], 4, true);
        if (flags.zf) {
            gp[eax] = read(0x13b5b2, gp[esi] + 0x11fc);
            push(0x13b5b8, none);
            call(0x13b5ba, 0xbcdf0);
            if (flags.logic(gp[eax], 4)) {
                gp[ecx] = read(0x13b5c3, gp[esi] + 0x11fc);
                call(0x13b5c9, 0xbcfb0);
                gp[ecx] = read(0x13b5ce, objects);
                gp[edx] = rows(0x13b5d4, gp[ecx]);
                gp[eax] = flags.logic(gp[eax] & 0xffff, 4);
                gp[eax] *= sizeof(ObjectHeader) / 4;
                gp[eax] = read(0x13b5df, gp[edx] + gp[eax] * 4 + offsetof(ObjectHeader, object));
                gp[ecx] = read(0x13b5e3, gp[eax] + 4);
                gp[ecx] = flags.right(gp[ecx], 8, 4, false);
                if (flags.logic(gp[ecx] & 1, 1)) {
                    word(eax, read(0x13b5ee, gp[eax] + 0x2c, 2));
                    if (!equal(gp[eax], 0xffff, 2)) {
                        gp[edi] = pop(0x13b5f8);
                        gp[esi] = pop(0x13b5f9);
                        return return_to(0x13b5fa, 0, 0);
                    }
                }
            } else write(0x13b5fb, gp[esi] + 0x11fa, 0, 2);
        } else {
            gp[eax] = flags.increment(gp[eax], 4, true);
            if (flags.zf) {
                word(eax, read(0x13b5a8, gp[esi] + 0x11fc, 2));
                gp[edi] = pop(0x13b5af);
                gp[esi] = pop(0x13b5b0);
                return return_to(0x13b5b1, 0, 0);
            }
        }
        word(eax, gp[edi]);
        gp[edi] = pop(0x13b607);
        gp[esi] = pop(0x13b608);
        return_to(0x13b609, 0, 0);
    }

    void check_context() {
        if (flags.logic(gp[eax], 4)) {
            byte(ecx, read(0x14f936, gp[eax] + 5, 1));
            if (flags.logic(gp[ecx], 1)) return write(0x14f93d, gp[esi] + 0x9c, 2, 2);
        }
        byte(eax, read(0x14f948, gp[esi] + 0x9f, 1));
        if (result()) return;
        gp[eax] = read(0x14f952, gp[esi] + 0xa0);
        if (positive(gp[eax])) return write(0x14f95c, gp[esi] + 0x9c, 3, 2);
        gp[eax] = read(0x14f967, game);
        byte(ecx, read(0x14f96c, gp[eax] + 0x1121, 1));
        if (flags.logic(gp[ecx], 1)) return write(0x14f976, gp[esi] + 0x9c, 8, 2);
        gp[ecx] = slot(8);
        push(0x14f985, gp[ecx]);
        call(0x14f986, 0xce650);
        if (result()) return write(0x14f98f, gp[esi] + 0x9c, 4, 2);
        call(0x14f99a, 0x1d2920);
        if (result()) write(0x14f9a3, gp[esi] + 0x9c, 5, 2);
    }
    bool next_player() {
        gp[edx] = gp[ebp] + 1;
        gp[ecx] = gp[ebx];
        call(0x14f9d5, 0x16ea60);
        gp[edx] = flags.logic(none, 4);
        if (!equal(gp[eax], gp[edx])) {
            const auto list = this->template ordinary<DataArray>(gp[ebx]);
            gp[ecx] = list ? Word(list->datum_size) : read(0x14f9e1, gp[ebx] + offsetof(DataArray, datum_size));
            gp[ebp] = list ? list->data : read(0x14f9e4, gp[ebx] + offsetof(DataArray, data));
            gp[ecx] = flags.product(gp[ecx], gp[eax]);
            gp[esi] = widen16(read(0x14f9ea, gp[ecx] + gp[ebp], 2));
            gp[ecx] = flags.plus(gp[ecx], gp[ebp], 4);
            gp[esi] = flags.logic(flags.shift(gp[esi], 16, 4) | gp[eax], 4);
            gp[ebp] = gp[eax];
            write(0x14f9f7, slot(44), gp[esi]);
            gp[edi] = gp[ecx];
        } else {
            gp[ebp] = read(0x14f9ff, gp[ebx] + 32);
            write(0x14fa02, slot(44), gp[edx]);
            gp[edi] = flags.logic(0, 4);
        }
        flags.logic(gp[edi], 4);
        write(0x14fa0a, slot(36), gp[edi]);
        return !flags.zf;
    }
    bool blocked() {
        gp[edx] = read(0x14fa1c, objects);
        gp[edx] = rows(0x14fa22, gp[edx]);
        gp[ecx] = gp[esi];
        do {
            gp[eax] = gp[ecx];
            gp[ecx] = flags.logic(gp[ecx] & 0xffff, 4);
            gp[ecx] *= sizeof(ObjectHeader) / 4;
            gp[ecx] = read(0x14fa3b, gp[edx] + gp[ecx] * 4 + offsetof(ObjectHeader, object));
            gp[ecx] = read(0x14fa3f, gp[ecx] + 0x14);
        } while (!equal(gp[ecx], none));
        if (equal(gp[eax], gp[esi])) {
            push(0x14fa4b, 1);
            gp[eax] = gp[esi];
            call(0x14fa4f, 0xbcdf0);
            if (!flags.logic(gp[eax], 4)) return false;
            gp[eax] = gp[esi];
            call(0x14fa5a, 0xe65a0);
        } else {
            push(0x14fa61, 2);
            call(0x14fa63, 0xbcdf0);
            if (!flags.logic(gp[eax], 4)) return false;
            byte(ecx, read(0x14fa6c, gp[eax] + 0x34c, 1));
            flags.logic(gp[ecx], 1);
            byte(eax, !flags.cf && !flags.zf);
        }
        return result();
    }
    void remember_unit() {
        gp[ecx] = read(0x14fa7b, gp[edi] + offsetof(Player, unit));
        gp[eax] = flags.logic(gp[ecx] & 0xffff, 4);
        gp[edx] = gp[eax] * (sizeof(ObjectHeader) / 4);
        gp[eax] = read(0x14fa88, objects);
        gp[eax] = rows(0x14fa8d, gp[eax]);
        gp[eax] = read(0x14fa90, gp[eax] + gp[edx] * 4 + offsetof(ObjectHeader, object));
        gp[eax] = flags.plus(gp[eax], 48, 4);
        write(0x14fa97, slot(20), gp[ecx]);
        vector(0x14fa9b, 0x14fa9d, 0x14faa0, gp[eax], ecx, edx, eax);
        write(0x14faa3, slot(24), gp[ecx]);
        write(0x14faa7, slot(28), gp[edx]);
        write(0x14faab, slot(32), gp[eax]);
    }
    void check_remaining() {
        gp[esi] = slot(32);
        write(0x14fad3, slot(15), 0, 1);
        write(0x14fad8, slot(36), gp[ebx]);
        write(0x14fadc, slot(44), gp[edx]);
        write(0x14fae0, slot(40), gp[edx]);
        call(0x14fae4, 0x6ca40);
        if (result()) {
            do {
                gp[ecx] = read(0x14faf0, slot(32));
                word(eax, read(0x14faf4, gp[ecx] + offsetof(Player, flags), 2));
                if (!flags.logic(gp[eax] & 2, 1) && flags.logic(gp[eax] & 1, 1) &&
                    equal(read(0x14fb00, gp[ecx] + offsetof(Player, unit)), none)) {
                    gp[ebx] = read(0x14fb06, slot(40));
                    push(0x14fb0a, gp[ebx]);
                    call(0x14fb0b, 0x151da0);
                    if (result()) {
                        gp[edx] = read(0x14fb14, slot(16));
                        push(0x14fb18, gp[edx]);
                        gp[esi] = slot(24);
                        call(0x14fb1d, 0x151490);
                        result();
                    }
                    if (flags.zf) write(0x14fb26, slot(15), 1, 1);
                }
                gp[esi] = slot(32);
                call(0x14fb2f, 0x6ca40);
            } while (result());
            byte(eax, read(0x14fb38, slot(15), 1));
            if (result()) return;
        }
        gp[eax] = read(0x14fb40, player_context);
        write(0x14fb45, gp[eax] + 0x9e, 0, 1);
    }
    void select_players() {
        push(0x14f9ba, gp[ebx]);
        gp[ebx] = read(0x14f9bb, players);
        push(0x14f9c1, gp[ebp]);
        gp[ebp] = flags.logic(none, 4);
        write(0x14f9c5, slot(16), gp[ebp]);
        push(0x14f9c9, gp[edi]);
        while (next_player()) {
            gp[esi] = read(0x14fa14, gp[edi] + offsetof(Player, unit));
            if (equal(gp[esi], none)) continue;
            if (blocked()) {
                gp[ecx] = read(0x14fab4, player_context);
                write(0x14faba, gp[ecx] + 0x9c, 6, 2);
            } else remember_unit();
        }
        flags.minus(read(0x14fac8, slot(20)), gp[edx], 4);
        gp[edi] = pop(0x14facc);
        if (!flags.zf) check_remaining();
        gp[ebp] = pop(0x14fb4c);
        gp[ebx] = pop(0x14fb4d);
    }
    void selection() {
        gp[eax] = read(0x14f8f0, session);
        gp[esp] = flags.minus(gp[esp], 36, 4);
        push(0x14f8f8, gp[esi]);
        gp[esi] = read(0x14f8f9, player_context);
        gp[ecx] = read(0x14f8ff, gp[esi] + 0xa0);
        flags.logic(gp[ecx], 4);
        write(0x14f907, gp[esi] + 0x9c, 0, 2);
        if (greater()) {
            if (flags.logic(gp[eax], 4)) {
                byte(edx, read(0x14f916, gp[eax] + 5, 1));
                flags.logic(gp[edx], 1);
            }
            if (flags.zf) {
                gp[ecx] = flags.increment(gp[ecx], 4, true);
                write(0x14f91e, gp[esi] + 0xa0, gp[ecx]);
            }
        }
        byte(ecx, read(0x14f924, gp[esi] + 0x9e, 1));
        if (flags.logic(gp[ecx], 1)) {
            check_context();
            if (equal(read(0x14f9ac, gp[esi] + 0x9c, 2), 0, 2)) select_players();
        }
        gp[esi] = pop(0x14fb4e);
        return_to(0x14fb52, 36, 0);
    }
    void run() {
        static_assert(last(entry) != 0);
        if constexpr (entry == 0xe8a30) movement();
        if constexpr (entry == 0xe8f10) interrupt();
        if constexpr (entry == 0x13b590) cluster();
        if constexpr (entry == 0x14f8f0) selection();
    }
};

inline bool reference() {
    static const bool original = [] {
        const auto *p = std::getenv("HALO2_REFERENCE_FRAME_CONTROL_PROJECTION");
        return p && *p;
    }();
    return original;
}
inline bool verifying() {
    static const bool verify = [] {
        const auto *p = std::getenv("HALO2_VERIFY_FRAME_CONTROL_PROJECTION");
        return p && *p;
    }();
    return verify;
}
struct Summary : tick::Tally {
    std::atomic<std::uint64_t> hits{}, calls{}, resumed{};
    ~Summary() {
        std::fprintf(stderr, "TU1.5 control projection verified %llu calls, %llu accesses, "
            "%llu stores, %llu children, %llu continuations\n", (unsigned long long)calls.load(),
            (unsigned long long)accesses.load(), (unsigned long long)stores.load(),
            (unsigned long long)children.load(), (unsigned long long)resumed.load());
    }
};
inline Summary &summary() { static Summary value; return value; }

template<Word entry, class State, class Replay, class Services>
Word run(State &s, Replay replay, Services routes) {
    Word *cursor;
    if (reference() || !player::admissible(s, cursor, entry, last(entry))) return none;
    using Owner = Control<entry, State, Services>;
    try {
        if (!verifying()) Owner{s, cursor, nullptr, routes}.run();
        else {
            auto &stats = summary();
            tick::execute(s, cursor, true, stats.hits, stats.calls, stats, replay,
                [&](State &v, Word *pc, tick::Trace<State> *trace) {
                    return Owner{v, pc, trace, routes};
                });
        }
        return 0;
    } catch (player::Resume resume) {
        if (verifying()) ++summary().resumed;
        return resume.pc;
    }
}
} // namespace halo2::native_frame_control_projection
