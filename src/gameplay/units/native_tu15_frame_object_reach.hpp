#pragma once
#include "physics/runtime/native_tu15_frame_object_position.hpp"

#include "gameplay/units/native_tu15_effect_runtime_call.hpp"
#include "physics/runtime/native_tu15_frame_collision_ray.hpp"
#include "physics/runtime/native_tu15_scalar_sse.hpp"

namespace halo2::native_effect_combat {
using namespace native_object_tick_detail::boundary;
using native_effect_runtime::Word;
using native_effect_runtime::none;
using native_scalar_sse::add_scalar;
using native_scalar_sse::mul_scalar;

template<Word Entry, class Base>
struct Reach : Base {
    using Base::Base;
    using Base::s;
    using Base::gp;
    using Base::flags;
    using Base::read;
    using Base::load;
    using Base::scalar;
    using Base::store;
    using Base::slot;
    using Base::save;
    using Base::spill;
    using Base::push;
    using Base::pop;
    using Base::finish;
    using Base::child;
    using Base::local;
    using Base::byte;
    using Base::signed_short;
    using Base::low;

    // The aim comparator ranks the adjusted score first, then the two
    // secondary scores, two distances, a flag and the original datum.
    // Compare both directions to retain ties on unordered values.
    void penalties(Word pc, Word bit) {
        for (auto [row,lane] : {std::pair{edx,1}, std::pair{ecx,0}}) {
            flags.logic(read(pc, gp[row] + 88, 1) & bit, 1);
            if (flags.zf) s.xmm[lane] = _mm_sub_ss(s.xmm[lane], s.xmm[2]);
            pc += 9;
        }
    }
    bool greater(__m128 left, __m128 right) {
        flags.scalar_compare(left, right, false);
        return !flags.cf && !flags.zf;
    }
    void earlier() {
        gp[esi] = pop(0x1af3b0);
        gp[eax] = flags.logic(none, 4);
        gp[ebx] = pop(0x1af3b4);
        finish(0x1af3b5);
    }
    void later() {
        gp[esi] = pop(0x1af3d2);
        gp[ebx] = pop(0x1af3d3);
        finish(0x1af3d4);
    }
    void order() {
        auto& x = s.xmm;
        gp[edx] = slot(0x1af2e0, 4);
        gp[ecx] = slot(0x1af2e4, 8);
        x[1] = scalar(0x1af2e8, gp[edx] + 76);
        x[0] = scalar(0x1af2ed, gp[ecx] + 76);
        push(0x1af2f2, gp[ebx]);
        push(0x1af2f3, gp[esi]);
        gp[esi] = load(0x1af2f4, 0x52be40);
        flags.logic(gp[esi], 4);
        gp[eax] = 1;
        if (!flags.zf) {
            gp[ebx] = load(0x1af303, gp[esi] + 20);
            flags.logic(gp[ebx] & 32, 1);
            x[2] = scalar(0x1af309, 0x46a0cc);
            if (!flags.zf) penalties(0x1af313, 1);
            flags.logic(gp[ebx] & 16, 1);
            if (!flags.zf) {
                set_low_byte(gp[ebx], 2);
                penalties(0x1af32c, 2);
            }
        }
        if (greater(x[1], x[0])) return earlier();
        if (greater(x[0], x[1])) return later();
        const auto compare = [&](Word pc, Word first, Word second, Word at) {
            x[0] = scalar(pc, gp[first] + at);
            return greater(x[0], scalar(pc + 5, gp[second] + at));
        };
        for (auto [pc,at] : {std::pair{0x1af34cu,80u}, std::pair{0x1af362u,84u}}) {
            if (compare(pc, edx, ecx, at)) return earlier();
            if (compare(pc + 11, ecx, edx, at)) return later();
        }
        for (auto [pc,at] : {std::pair{0x1af378u,68u}, std::pair{0x1af38eu,72u}}) {
            if (compare(pc, ecx, edx, at)) return earlier();
            if (compare(pc + 11, edx, ecx, at)) return later();
        }
        byte(ebx, 0x1af3a4, gp[edx] + 40);
        if (!low(ebx)) {
            flags.minus(read(0x1af3ab, gp[ecx] + 40, 1), 0, 1);
            if (!flags.zf) return earlier();
            flags.logic(0, 1);
        } else {
            byte(ebx, 0x1af3ba, gp[ecx] + 40);
            if (!low(ebx)) return later();
        }
        gp[eax] = load(0x1af3c1, gp[edx]);
        gp[ecx] = load(0x1af3c3, gp[ecx]);
        gp[eax] = this->index(gp[eax]);
        gp[ecx] = this->index(gp[ecx]);
        gp[eax] = flags.minus(gp[eax], gp[ecx], 4);
        later();
    }

    // The marker can lie on the world BSP or an instanced section. Both
    // lookups return a local plane. Transform all four coefficients for
    // the instance before projecting the pickup position.
    void local_plane(Word pc) {
        gp[ecx] = signed_short(read(pc, gp[ebp] + 0x134, 2));
        gp[edx] = load(pc + 7, gp[eax] + 44);
        gp[edx] = signed_short(read(pc + 10, gp[edx] + gp[ecx] * 8, 2));
        push(pc + 14, gp[eax]);
        gp[eax] = gp[esp] + 20;
        child(pc + 19, 0x14ce30);
    }
    void plane() {
        auto& x = s.xmm;
        this->word(ecx, read(0xfcf18, gp[ebp] + 0x132, 2));
        flags.minus(gp[ecx] & 0xffff, 0xffff, 2);
        if (flags.zf) {
            gp[eax] = load(0xfcf25, 0x4ecc10);
            local_plane(0xfcf2a);
            x[3] = local(0xfcf42, 28);
            x[2] = local(0xfcf48, 24);
            x[1] = local(0xfcf4e, 20);
            x[0] = local(0xfcf54, 16);
            return;
        }
        gp[eax] = load(0xfcf5f, 0x4ecc18);
        gp[edx] = load(0xfcf64, gp[eax] + 0x144);
        gp[edi] = flags.product(signed_short(gp[ecx] & 0xffff), 88);
        gp[ecx] = signed_short(read(0xfcf70, gp[edx] + gp[edi] + 52, 2));
        gp[edi] = flags.plus(gp[edi], gp[edx], 4);
        gp[ecx] = flags.product(gp[ecx], 200);
        gp[edx] = load(0xfcf7d, gp[eax] + 0x13c);
        gp[eax] = gp[edx] + gp[ecx] + 112;
        local_plane(0xfcf87);

        const auto coefficient = [&](Word pc, Word offset) { return scalar(pc, gp[edi] + offset); };
        x[3] = local(0xfcf9f, 16);
        x[4] = local(0xfcfa5, 24);
        x[2] = local(0xfcfab, 20);
        x[0] = coefficient(0xfcfb1, 28);
        x[1] = coefficient(0xfcfb6, 4);
        x[6] = coefficient(0xfcfbb, 8);
        x[0] = mul_scalar(x[0], x[4]);
        x[1] = mul_scalar(x[1], x[3]);
        x[0] = add_scalar(x[0], x[1]);
        x[1] = coefficient(0xfcfcc, 16);
        x[1] = mul_scalar(x[1], x[2]);
        x[6] = mul_scalar(x[6], x[3]);
        x[0] = add_scalar(x[0], x[1]);
        x[1] = coefficient(0xfcfdd, 32);
        x[1] = mul_scalar(x[1], x[4]);
        x[5] = x[2];
        x[1] = add_scalar(x[1], x[6]);
        x[6] = coefficient(0xfcfed, 20);
        x[6] = mul_scalar(x[6], x[2]);
        x[2] = coefficient(0xfcff6, 36);
        x[2] = mul_scalar(x[2], x[4]);
        x[4] = coefficient(0xfcfff, 24);
        x[4] = mul_scalar(x[4], x[5]);
        x[2] = add_scalar(x[2], x[4]);
        x[4] = coefficient(0xfd00c, 12);
        x[4] = mul_scalar(x[4], x[3]);
        x[3] = coefficient(0xfd015, 48);
        x[2] = add_scalar(x[2], x[4]);
        x[4] = coefficient(0xfd01e, 44);
        x[3] = mul_scalar(x[3], x[2]);
        x[1] = add_scalar(x[1], x[6]);
        x[4] = mul_scalar(x[4], x[1]);
        x[3] = add_scalar(x[3], x[4]);
        x[4] = coefficient(0xfd033, 40);
        x[4] = mul_scalar(x[4], x[0]);
        x[3] = add_scalar(x[3], x[4]);
        x[4] = coefficient(0xfd040, 0);
        x[4] = mul_scalar(x[4], local(0xfd044, 28));
        x[3] = add_scalar(x[3], x[4]);
    }

    void project() {
        auto& x = s.xmm;
        x[4] = local(0xfd04e, 136);
        x[5] = local(0xfd057, 132);
        x[5] = mul_scalar(x[5], x[1]);
        x[6] = mul_scalar(x[4], x[2]);
        x[6] = add_scalar(x[6], x[5]);
        x[5] = local(0xfd06f, 128);
        x[7] = mul_scalar(x[0], x[5]);
        x[6] = add_scalar(x[6], x[7]);
        x[6] = _mm_sub_ss(x[6], x[3]);
        x[3] = scalar(0xfd087, 0x46a12c);
        x[3] = _mm_sub_ss(x[3], x[6]);
        store(0xfd093, gp[esp] + 15, 1, 0);
        byte(ecx, 0xfd098, gp[esp] + 15);
        x[0] = mul_scalar(x[0], x[3]);
        x[1] = mul_scalar(x[1], x[3]);
        x[1] = add_scalar(x[1], local(0xfd0a4, 132));
        x[2] = mul_scalar(x[2], x[3]);
        gp[edi] = pop(0xfd0b1);
        x[0] = add_scalar(x[0], x[5]);
        x[2] = add_scalar(x[2], x[4]);
        gp[eax] = flags.logic(0, 4);
        this->write_scalar(0xfd0bc, gp[esi], x[0]);
        this->write_scalar(0xfd0c0, gp[esi] + 4, x[1]);
        this->write_scalar(0xfd0c5, gp[esi] + 8, x[2]);
    }
    bool marker() {
        push(0xfcefa, gp[ebx]);
        push(0xfcefb, 1);
        push(0xfcefd, 0xc0000c1);
        push(0xfcf02, gp[edi]);
        set_low_byte(gp[ecx], flags.logic(0, 1));
        gp[ebx] = gp[esp] + 48;
        child(0xfcf09, 0xbad60);
        flags.logic(gp[eax] & 0xffff, 2);
        gp[ebx] = pop(0xfcf11);
        return !flags.zf;
    }
    void point() {
        gp[esp] = flags.minus(gp[esp], 132, 4);
        push(0xfcec6, gp[ebp]);
        push(0xfcec7, gp[esi]);
        gp[esi] = gp[eax];
        push(0xfceca, gp[edi]);
        gp[edi] = gp[ecx];
        gp[ecx] = load(0xfcecd, 0x4ecbd0);
        gp[edx] = load(0xfced3, gp[ecx] + 68);
        gp[eax] = this->index(gp[edi]) * 3;
        gp[ebp] = load(0xfcee0, gp[edx] + gp[eax] * 4 + 8);
        byte(eax, 0xfcee4, gp[ebp] + 0x12c);
        set_low_byte(gp[eax], flags.right(low_byte(gp[eax]), 5, 1, false));
        flags.logic(gp[eax] & 1, 1);
        store(0xfceef, gp[esp] + 15, 1, 1);
        const bool use_marker = !flags.zf && marker();
        if (use_marker) {
            plane();
            project();
        } else {
            gp[eax] = gp[edi];
            if (!native_frame_object_position::transfer_live(s, 0xfd0dau, 0xfd0dfu, gp[eax], gp[esi]))
                child(0xfd0da, 0xbbe00);
            byte(ecx, 0xfd0df, gp[esp] + 15);
            gp[edi] = pop(0xfd0e3);
            gp[eax] = flags.logic(0, 4);
        }
        low(ecx);
        gp[esi] = pop(use_marker ? 0xfd0cc : 0xfd0e8);
        set_low_byte(gp[eax], flags.zf);
        gp[ebp] = pop(use_marker ? 0xfd0d0 : 0xfd0ec);
        gp[esp] = flags.plus(gp[esp], 132, 4);
        finish(use_marker ? 0xfd0d7 : 0xfd0f3);
    }

    void origins() {
        gp[ecx] = gp[esp] + 0x8c;
        push(0xc6972, gp[ecx]);
        gp[edx] = gp[esp] + 0x80;
        push(0xc697a, gp[edx]);
        gp[ecx] = gp[esp] + 0x3c;
        gp[eax] = gp[edi];
        store(0xc6981, gp[esp] + 0x118, 2, 0xffff);
        child(0xc698b, 0xe1b40);
        gp[eax] = slot(0xc6990, 52);
        gp[ecx] = slot(0xc6994, 56);
        gp[edx] = slot(0xc6998, 60);
        save(0xc699c, 96, gp[edx]);
        auto& height = s.xmm[0];
        height = local(0xc69a0, 96);
        height = add_scalar(height, local(0xc69a6, 124));
        save(0xc69ac, 88, gp[eax]);
        save(0xc69b0, 92, gp[ecx]);
        gp[eax] = gp[esp] + 16;
        gp[ecx] = gp[esi];
        spill(0xc69ba, 96, height);
        child(0xc69c0, 0xfcec0);
    }

    // The two center rays use the same filter and different heights.
    // Keep the argument pushes interleaved with the vector calculation
    // so a failed read leaves the exact partial call frame.
    template<bool Raised>
    bool blocked() {
        auto& v = s.xmm[0];
        constexpr Word from = Raised ? 88 : 52;
        constexpr Word delta = Raised ? 4 : 128;
        v = local(Raised ? 0xc69c5 : 0xc6a21, 16);
        v = _mm_sub_ss(v, local(Raised ? 0xc69cb : 0xc6a27, from));
        gp[eax] = gp[esp] + 0xec;
        push(Raised ? 0xc69d8 : 0xc6a34, gp[eax]);
        push(Raised ? 0xc69d9 : 0xc6a35, gp[esi]);
        spill(Raised ? 0xc69da : 0xc6a36, delta + 8, v);
        v = local(Raised ? 0xc69e0 : 0xc6a3f, 28);
        v = _mm_sub_ss(v, local(Raised ? 0xc69e6 : 0xc6a45, from + 12));
        push(Raised ? 0xc69ec : 0xc6a4b, gp[edi]);
        gp[ecx] = gp[esp] + delta + 12;
        push(Raised ? 0xc69f1 : 0xc6a53, gp[ecx]);
        gp[edx] = gp[esp] + from + 16;
        spill(Raised ? 0xc69f6 : 0xc6a58, delta + 20, v);
        v = local(Raised ? 0xc69fc : 0xc6a61, 40);
        v = _mm_sub_ss(v, local(Raised ? 0xc6a02 : 0xc6a67, from + 24));
        push(Raised ? 0xc6a08 : 0xc6a6d, gp[edx]);
        constexpr Word mask = 0x14800001;
        push(Raised ? 0xc6a09 : 0xc6a6e, mask);
        spill(Raised ? 0xc6a0e : 0xc6a73, delta + 32, v);
        constexpr Word site = Raised ? 0xc6a14 : 0xc6a7c;
        constexpr Word target = 0x16c620;
        this->call(site, site + 5, target, [&](auto &state) {
            // Both rays retain the origin, displacement and output in
            // EDX, ECX and EAX through the final component store.
            this->in_child = true;
            const auto &g = state.gp;
            const native_frame_collision_ray::Arguments args{
                g[esp], mask, g[edx], g[ecx], g[edi], g[esi], g[eax]};
            if (!native_frame_collision_ray::Scope::invoke(state, site, args, this->trace != nullptr))
                this->route(state, target, site);
            this->in_child = false;
        });
        // Contacts::child resumes at the original return PC whenever a
        // child enables tracing or changes the instruction policy.
        if (!native_move_contacts::admitted<Entry, 0xc6dc1>(s, this->cursor))
            throw typename Base::Resume{site + 5};
        return low();
    }

    void lateral_axis() {
        auto& x = s.xmm;
        gp[eax] = load(0xc6a89, 0x474d10);
        x[1] = local(0xc6a8e, 20);
        x[1] = _mm_sub_ss(x[1], local(0xc6a94, 56));
        x[3] = scalar(0xc6a9a, gp[eax] + 8);
        x[4] = scalar(0xc6a9f, gp[eax] + 4);
        x[0] = local(0xc6aa4, 24);
        x[0] = _mm_sub_ss(x[0], local(0xc6aaa, 60));
        x[2] = local(0xc6ab0, 16);
        x[2] = _mm_sub_ss(x[2], local(0xc6ab6, 52));
        x[4] = mul_scalar(x[4], x[0]);
        x[0] = mul_scalar(x[0], scalar(0xc6ac0, gp[eax]));
        x[3] = mul_scalar(x[3], x[1]);
        x[1] = mul_scalar(x[1], scalar(0xc6ac8, gp[eax]));
        x[3] = _mm_sub_ss(x[3], x[4]);
        spill(0xc6ad0, 4, x[3]);
        x[3] = scalar(0xc6ad6, gp[eax] + 8);
        x[3] = mul_scalar(x[3], x[2]);
        x[0] = _mm_sub_ss(x[0], x[3]);
        spill(0xc6ae3, 8, x[0]);
        x[0] = scalar(0xc6ae9, gp[eax] + 4);
        x[0] = mul_scalar(x[0], x[2]);
        x[0] = _mm_sub_ss(x[0], x[1]);
        gp[eax] = gp[esp] + 4;
        spill(0xc6afa, 12, x[0]);
        child(0xc6b00, 0x30bd0);
        flags.scalar_compare(x[0], scalar(0xc6b05, 0x46a0e8), true);
        const Word high = (flags.bits() | 2) & 255;
        gp[eax] = (gp[eax] & 0xffff00ff) | (high << 8);
        flags.logic(high & 0x44, 1);
        if (!flags.pf) {
            gp[eax] = load(0xc6b12, 0x474d18);
            gp[ecx] = load(0xc6b17, gp[eax]);
            gp[edx] = load(0xc6b19, gp[eax] + 4);
            gp[eax] = load(0xc6b1c, gp[eax] + 8);
            save(0xc6b1f, 4, gp[ecx]);
            save(0xc6b23, 8, gp[edx]);
            save(0xc6b27, 12, gp[eax]);
        }
    }

    // Derive the two offset pairs at each eye height and the two pickup
    // endpoints. Offsets have different signs and magnitudes. The SSE
    // operation order is visible at faults and when input values are NaNs.
    void endpoints() {
        auto& x = s.xmm;
        x[6] = scalar(0xc6b2b, 0x44a98c);
        x[3] = local(0xc6b33, 4);
        x[5] = local(0xc6b39, 52);
        x[4] = local(0xc6b3f, 8);
        x[0] = mul_scalar(x[3], x[6]);
        x[1] = add_scalar(x[0], x[5]);
        spill(0xc6b53, 64, x[1]);
        x[1] = mul_scalar(x[4], x[6]);
        x[2] = x[1];
        x[2] = add_scalar(x[2], local(0xc6b63, 56));
        spill(0xc6b69, 68, x[2]);
        x[2] = local(0xc6b6f, 12);
        x[2] = mul_scalar(x[2], x[6]);
        x[6] = x[2];
        x[6] = add_scalar(x[6], local(0xc6b7c, 60));
        spill(0xc6b82, 72, x[6]);
        x[6] = scalar(0xc6b88, 0x46a44c);
        x[3] = mul_scalar(x[3], x[6]);
        x[4] = mul_scalar(x[4], x[6]);
        x[7] = add_scalar(x[3], x[5]);
        x[5] = x[4];
        x[5] = add_scalar(x[5], local(0xc6ba2, 56));
        spill(0xc6ba8, 80, x[5]);
        x[5] = local(0xc6bae, 12);
        x[5] = mul_scalar(x[5], x[6]);
        x[6] = x[5];
        x[6] = add_scalar(x[6], local(0xc6bbb, 60));
        spill(0xc6bc1, 84, x[6]);

        x[6] = local(0xc6bc7, 88);
        x[0] = add_scalar(x[0], x[6]);
        spill(0xc6bd1, 100, x[0]);
        x[0] = local(0xc6bd7, 92);
        x[1] = add_scalar(x[1], x[0]);
        spill(0xc6be1, 104, x[1]);
        x[1] = local(0xc6be7, 96);
        x[2] = add_scalar(x[2], x[1]);
        x[5] = add_scalar(x[5], x[1]);
        x[1] = local(0xc6bf5, 4);
        spill(0xc6bfb, 108, x[2]);
        x[3] = add_scalar(x[3], x[6]);
        x[6] = local(0xc6c05, 24);
        x[4] = add_scalar(x[4], x[0]);
        x[0] = scalar(0xc6c0f, 0x46a12c);
        spill(0xc6c17, 116, x[4]);
        x[4] = local(0xc6c1d, 16);
        x[2] = mul_scalar(x[1], x[0]);
        x[2] = add_scalar(x[2], x[4]);
        spill(0xc6c2e, 112, x[3]);
        spill(0xc6c34, 28, x[2]);
        x[2] = local(0xc6c3a, 8);
        spill(0xc6c40, 120, x[5]);
        x[5] = local(0xc6c46, 20);
        x[3] = mul_scalar(x[2], x[0]);
        x[3] = add_scalar(x[3], x[5]);
        spill(0xc6c57, 76, x[7]);
        spill(0xc6c5d, 32, x[3]);
        x[3] = local(0xc6c63, 12);
        gp[ecx] = gp[esp] + 0x90;
        x[7] = x[3];
        push(0xc6c73, gp[ecx]);
        x[7] = mul_scalar(x[7], x[0]);
        x[7] = add_scalar(x[7], x[6]);
        x[1] = mul_scalar(x[1], x[0]);
        x[2] = mul_scalar(x[2], x[0]);
        x[3] = mul_scalar(x[3], x[0]);
        push(0xc6c88, gp[edi]);
        x[4] = _mm_sub_ss(x[4], x[1]);
        x[5] = _mm_sub_ss(x[5], x[2]);
        x[6] = _mm_sub_ss(x[6], x[3]);
        store(0xc6c95, gp[esp] + 0xbc, 2, 0xffff);
        spill(0xc6c9f, 44, x[7]);
        spill(0xc6ca5, 48, x[4]);
        spill(0xc6cab, 52, x[5]);
        spill(0xc6cb1, 56, x[6]);
    }

    // Clamp each pickup endpoint against geometry. The first ray has its
    // result and object arguments in place when endpoints() returns.
    template<bool First>
    void clamp_endpoint() {
        if constexpr (!First) {
            gp[edx] = gp[esp] + 0x90;
            push(0xc6cf7, gp[edx]);
            push(0xc6cf8, gp[edi]);
        }
        push(First ? 0xc6cb7 : 0xc6cf9, 0x24800001);
        gp[edx] = gp[esi];
        gp[ecx] = gp[esp] + (First ? 40 : 52);
        gp[eax] = gp[esp] + 28;
        child(First ? 0xc6cc6 : 0xc6d08, 0x16cea0);
        if (!low()) return;
        constexpr Word pc = First ? 0xc6ccf : 0xc6d11;
        constexpr Word at = First ? 28 : 40;
        constexpr Word a = First ? edx : eax;
        constexpr Word b = First ? eax : ecx;
        constexpr Word c = First ? ecx : edx;
        gp[a] = slot(pc, 152);
        gp[b] = slot(pc + 7, 156);
        gp[c] = slot(pc + 14, 160);
        save(pc + 21, at, gp[a]);
        save(pc + 25, at + 4, gp[b]);
        save(pc + 29, at + 8, gp[c]);
    }
    bool side_blocked(Word pc, Word out, Word start, Word end) {
        gp[out] = gp[esp] + 0xec;
        push(pc + 7, gp[out]);
        push(pc + 8, gp[edi]);
        push(pc + 9, 0x14800001);
        gp[edx] = gp[esi];
        gp[ecx] = gp[esp] + end + 12;
        gp[eax] = gp[esp] + start + 12;
        child(pc + 24, 0x16cea0);
        return low();
    }
    void test_sides() {
        lateral_axis();
        endpoints();
        clamp_endpoint<true>();
        clamp_endpoint<false>();
        if (side_blocked(0xc6d32, eax, 100, 28) &&
            side_blocked(0xc6d53, ecx, 112, 40) &&
            side_blocked(0xc6d74, edx, 64, 28) &&
            side_blocked(0xc6d95, eax, 76, 40))
            set_low_byte(gp[ebx], flags.logic(0, 1));
    }
    void object_type(Word pc, Word handle) {
        gp[eax] = this->index(handle);
        gp[ecx] = gp[eax] * 3;
        byte(ecx, pc, gp[edx] + gp[ecx] * 4 + 3);
        gp[eax] = 1;
    }
    void pickup() {
        gp[eax] = load(0xc6920, 0x4ecbd0);
        gp[edx] = load(0xc6925, gp[eax] + 68);
        object_type(0xc6932, gp[edi]);
        gp[esp] = flags.minus(gp[esp], 0x144, 4);
        gp[eax] = flags.shift(1, low_byte(gp[ecx]), 4);
        push(0xc6943, gp[ebx]);
        set_low_byte(gp[ebx], 1);
        flags.logic(gp[eax] & 1, 1);
        if (!flags.zf) {
            object_type(0xc6958, gp[esi]);
            gp[eax] = flags.shift(1, low_byte(gp[ecx]), 4);
            flags.logic(gp[eax] & 0x1c, 1);
            if (!flags.zf) {
                origins();
                if (blocked<true>() && blocked<false>()) test_sides();
            }
        }
        set_low_byte(gp[eax], low_byte(gp[ebx]));
        gp[ebx] = pop(0xc6dba);
        gp[esp] = flags.plus(gp[esp], 0x144, 4);
        finish(0xc6dc1);
    }
    void execute() {
        if constexpr (Entry == 0x1af2e0) order();
        else if constexpr (Entry == 0xfcec0) point();
        else {
            static_assert(Entry == 0xc6920);
            pickup();
        }
    }
};
} // namespace halo2::native_effect_combat
