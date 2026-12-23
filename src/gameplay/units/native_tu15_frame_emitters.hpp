#pragma once
#include "gameplay/units/native_tu15_effect_runtime_call.hpp"
#include "physics/runtime/native_tu15_frame_object_velocity.hpp"

namespace halo2::native_effect_combat {
using namespace native_object_tick_detail::boundary;
using native_effect_runtime::Word;
using native_effect_runtime::none;

// The scalar interval counter and the x87 range sampler have different
// rounding points. The sample is still extended on return to its caller.
template<Word Entry, class Base>
struct Emitter : Base {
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
    using Base::extended;
    static constexpr Word table = 0x4f7214;

    void sample() {
        namespace fp = physics_world_runtime_detail;
        auto& x = s.xmm;
        push(0x17ed80, gp[ecx]);
        this->byte(eax, 0x17ed81, gp[esp] + 12);
        push(0x17ed85, gp[esi]);
        set_low_byte(gp[ecx], gp[eax]);
        gp[esi] = flags.shift(1, low_byte(gp[ecx]), 4);
        spill(0x17ed8f, 4, x[1]);
        flags.logic(gp[edx] & gp[esi], 4);
        gp[esi] = pop(0x17ed97);
        if (!flags.zf) {
            x[0] = _mm_mul_ss(x[2], x[1]);
            spill(0x17eda1, 0, x[0]);
        }
        x[0] = this->local(0x17eda6, 8);
        gp[ecx] = flags.logic(0, 4);
        gp[ecx] = flags.increment(low_byte(gp[eax]), 1, false) & 255;
        gp[eax] = flags.shift(1, gp[ecx], 4);
        x[0] = _mm_sub_ss(x[0], x[1]);
        spill(0x17edbd, 12, x[0]);
        flags.logic(gp[edx] & gp[eax], 4);
        if (!flags.zf) {
            x[0] = _mm_mul_ss(x[0], x[2]);
            spill(0x17edcb, 12, x[0]);
        }
        gp[ecx] = load(0x17edd1, 0x4f3cd8);
        gp[eax] = load(0x17edd7, gp[ecx] + 4);
        gp[eax] = flags.product(gp[eax], 0x19660d);
        gp[eax] = flags.plus(gp[eax], 0x3c6ef35f, 4);
        store(0x17ede5, gp[ecx] + 4, 4, gp[eax]);
        gp[eax] = flags.right(gp[eax], 16, 4, false);
        flags.logic(gp[eax], 4);
        save(0x17eded, 8, gp[eax]);
        s.fp.push(static_cast<long double>(std::bit_cast<std::int32_t>(slot(0x17edf1, 8))));
        if (this->less()) s.fp.st(0) = fp::add(s.fp.st(0), extended(0x17edf7, 0x46a0c8));
        s.fp.st(0) = fp::mul(s.fp.st(0), extended(0x17edfd, 0x46a160));
        s.fp.st(0) = fp::mul(s.fp.st(0), extended(0x17ee03, gp[esp] + 12));
        s.fp.st(0) = fp::add(s.fp.st(0), extended(0x17ee07, gp[esp]));
        gp[ecx] = pop(0x17ee0a);
        finish(0x17ee0b, 8);
    }

    // TU1.5 uses LAHF + TEST after UCOMISS. Preserve the unordered case
    // and the high byte of EAX even on a later interrupted store.
    bool positive_time() {
        flags.scalar_compare(s.xmm[0], s.xmm[2], true);
        const Word high = (flags.bits() | 2) & 255;
        gp[eax] = (gp[eax] & 0xffff00ff) | (high << 8);
        flags.logic(high & 0x44, 1);
        return flags.pf;
    }
    void intervals() {
        auto& x = s.xmm;
        gp[ecx] = load(0x17eed0, table);
        gp[edx] = load(0x17eed6, gp[ecx] + 68);
        gp[eax] = this->index(gp[eax]) * 9;
        gp[ecx] = gp[edx] + gp[eax] * 8;
        gp[eax] = load(0x17eee4, gp[ecx] + 4);
        gp[edx] = load(0x17eee7, 0x4f0414);
        gp[eax] = flags.shift(this->index(gp[eax]), 4, 4);
        gp[eax] = load(0x17eef5, gp[edx] + gp[eax] + 8);
        x[0] = scalar(0x17eef9, gp[eax] + 4);
        push(0x17eefe, gp[ebx]);
        this->byte(ebx, 0x17eeff, gp[eax] + 2);
        gp[edx] = flags.logic(0, 4);
        flags.logic(gp[ebx] & 1, 1);
        gp[ebx] = pop(0x17ef07);
        if (!flags.zf) {
            x[1] = _mm_mul_ss(scalar(0x17ef0a, gp[ecx] + 20), x[0]);
            x[0] = x[1];
        }
        x[1] = scalar(0x17ef16, 0x46a0d0);
        x[2] = _mm_setzero_ps();
        x[1] = _mm_div_ss(x[1], x[0]);
        x[0] = this->local(0x17ef25, 4);
        const Word remaining = gp[ecx] + 36;
        if (positive_time()) {
            do {
                flags.scalar_compare(x[0], scalar(0x17ef34, remaining), false);
                if (flags.cf) {
                    x[1] = _mm_sub_ss(scalar(0x17ef54, remaining), x[0]);
                    store(0x17ef5d, remaining, 4, std::bit_cast<Word>(_mm_cvtss_f32(x[1])));
                    break;
                }
                x[0] = _mm_sub_ss(x[0], scalar(0x17ef3a, remaining));
                gp[edx] = flags.increment(gp[edx], 4, false);
                const bool more = positive_time();
                store(0x17ef47, remaining, 4, std::bit_cast<Word>(_mm_cvtss_f32(x[1])));
                if (!more) {
                    this->word(eax, gp[edx]);
                    finish(0x17ef51, 4);
                    return;
                }
            } while (true);
        }
        this->word(eax, gp[edx]);
        finish(0x17ef65, 4);
    }

    void release_chain() {
        push(0x1806a0, gp[esi]);
        gp[ecx] = gp[eax];
        push(0x1806a3, gp[edi]);
        gp[edi] = load(0x1806a4, 0x4f7220);
        gp[edx] = load(0x1806aa, gp[edi] + 68);
        gp[ecx] = flags.shift(this->index(gp[ecx]), 6, 4);
        gp[esi] = load(0x1806b6, gp[edx] + gp[ecx] + 60);
        child(0x1806ba, 0x1806f0);
        flags.minus(gp[esi], none, 4);
        while (!flags.zf) {
            gp[ecx] = load(0x1806c4, gp[edi] + 68);
            gp[eax] = gp[esi];
            gp[esi] = flags.shift(this->index(gp[esi]), 6, 4);
            gp[esi] = load(0x1806d2, gp[ecx] + gp[esi] + 60);
            child(0x1806d6, 0x1806f0);
            flags.minus(gp[esi], none, 4);
        }
        gp[edi] = pop(0x1806e0);
        gp[esi] = pop(0x1806e1);
        finish(0x1806e2);
    }
    void remove() {
        push(0x43810, gp[esi]);
        gp[esi] = this->index(slot(0x43811, 8));
        gp[eax] = load(0x4381b, 0x4d4fb8 + gp[esi] * 4);
        flags.minus(gp[eax], none, 4);
        gp[esi] = 0x4d4fb8 + gp[esi] * 4;
        if (!flags.zf) {
            child(0x4382e, 0x1806a0);
            store(0x43833, gp[esi], 4, none);
        }
        gp[esi] = pop(0x43839);
        finish(0x4383a, 4);
    }
    // Collect up to four attachment matrices before allocating any
    // new points. The object and marker name are caller-owned handles.
    void markers() {
        gp[ecx] = load(0x17efb4, gp[esi] + 8);
        push(0x17efb7, gp[ebx]);
        gp[ebx] = load(0x17efb8, 0x4ecbd0);
        gp[ebx] = load(0x17efbe, gp[ebx] + 68);
        gp[eax] = this->index(gp[ecx]) * 3;
        gp[eax] = load(0x17efcb, gp[ebx] + 8 + gp[eax] * 4);
        gp[eax] = load(0x17efcf, gp[eax]);
        gp[eax] = flags.shift(this->index(gp[eax]), 4, 4);
        gp[edx] = load(0x17efd9, gp[edx] + gp[eax] + 8);
        gp[eax] = this->signed_short(read(0x17efdd, gp[esi] + 12, 2));
        gp[edx] = load(0x17efe1, gp[edx] + 0x98);
        gp[eax] *= 3;
        gp[eax] = load(0x17efea, gp[edx] + gp[eax] * 8 + 8);
        push(0x17efee, 4);
        push(0x17eff0, gp[eax]);
        push(0x17eff1, gp[ecx]);
        set_low_byte(gp[ecx], flags.logic(0, 1));
        gp[ebx] = gp[esp] + 0x6c;
        child(0x17eff8, 0xbad60);
        gp[ebx] = gp[eax];
    }
    bool has_markers() {
        flags.logic(gp[ebx] & 0xffff, 2);
        return !flags.zf && !this->less();
    }
    void parameters() {
        auto& x = s.xmm;
        gp[eax] = load(0x17f008, gp[edi] + 12);
        gp[edx] = read(0x17f00b, gp[edi] + 2, 2);
        x[1] = scalar(0x17f00f, gp[edi] + 8);
        x[2] = scalar(0x17f014, gp[esi] + 20);
        push(0x17f019, 1);
        push(0x17f01b, gp[eax]);
        child(0x17f01c, 0x17ed80);
        this->single(0x17f021, gp[esp] + 0x44);
        this->word(eax, read(0x17f025, gp[edi] + 2, 2));
        const auto parameter = [&](Word pc, Word mask, Word field, Word output) {
            flags.logic(gp[eax] & mask, 1);
            x[0] = scalar(pc, gp[edi] + field);
            spill(pc + 5, output, x[0]);
            if (!flags.zf) {
                x[1] = scalar(pc + 13, gp[esi] + 20);
                x[1] = _mm_mul_ss(x[1], x[0]);
                spill(pc + 22, output, x[1]);
            }
        };
        parameter(0x17f02b, 8, 16, 0x28);
        parameter(0x17f049, 16, 20, 0x30);
    }
    // A stationary attachment may already own the desired point. Use
    // the exact comparison order, including a caller-set direction flag.
    bool skip_point() {
        gp[ecx] = slot(0x17f090, 24);
        gp[ebp] = load(0x17f094, gp[ecx]);
        flags.minus(gp[ebp], none, 4);
        if (flags.zf) {
            gp[eax] = 1;
            gp[ebp] = flags.logic(0, 4);
            save(0x17f199, 28, 1);
            return false;
        }
        gp[edx] = load(0x17f09f, 0x4f7210);
        gp[eax] = load(0x17f0a5, gp[edx] + 68);
        gp[ebp] = flags.plus(this->offset(gp[ebp], 56), gp[eax], 4);
        flags.logic(gp[ebp], 4);
        gp[eax] = slot(0x17f0b5, 0x228);
        save(0x17f0bc, 28, gp[eax]);
        if (!flags.zf) {
            gp[esi] = flags.plus(slot(0x17f0c2, 20), 0x60, 4);
            gp[ecx] = 3;
            gp[edi] = gp[ebp] + 28;
            gp[edx] = flags.logic(0, 4);
            const Word step = (s.other_flags & 1024) ? Word(-4) : 4;
            do {
                flags.minus(load(0x17f0d3, gp[esi]), load(0x17f0d3, gp[edi]), 4);
                gp[esi] += step;
                gp[edi] += step;
                --gp[ecx];
            } while (flags.zf && gp[ecx]);
            if (flags.zf) {
                this->byte(eax, 0x17f0d7, gp[esp] + 0x22c);
                if (!this->low()) {
                    gp[esi] = slot(0x17f388, 16);
                    return true;
                }
            }
            gp[esi] = slot(0x17f0e6, 16);
        }
        gp[eax] = 1;
        return false;
    }

    void location() {
        gp[eax] = flags.logic(none, 4);
        flags.minus(read(0x17f182, 0x474c24, 2), 0xffff, 2);
        gp[esi] = gp[ebx] + 20;
        if (flags.zf) {
            store(0x17f18e, gp[esi], 4, none);
        } else {
            gp[ecx] = load(0x17f1a2, 0x4ecc0c);
            gp[edx] = gp[edi];
            gp[eax] = flags.logic(0, 4);
            child(0x17f1ac, 0x14cdb0);
            flags.minus(gp[eax], none, 4);
            store(0x17f1b4, gp[esi], 4, gp[eax]);
            if (!flags.zf) {
                gp[edx] = load(0x17f1b8, 0x4ecc18);
                gp[ecx] = load(0x17f1be, gp[edx] + 48);
                gp[eax] = this->signed_short(read(0x17f1c1, gp[ecx] + gp[eax] * 8, 2));
            } else gp[eax] = flags.logic(none, 4);
        }
        this->word(edx, read(0x17f1ca, 0x474c24, 2));
        store(0x17f1d1, gp[esi] + 4, 2, gp[eax]);
        gp[eax] = slot(0x17f1d5, 16);
        store(0x17f1d9, gp[esi] + 6, 2, gp[edx]);
        gp[eax] = load(0x17f1dd, gp[eax] + 8);
        push(0x17f1e0, 0);
        gp[ecx] = gp[esp] + 0x50;
        if (!native_frame_object_velocity::transfer_port(*this, 0x17f1e6u, 0x17f1ebu))
            child(0x17f1e6, 0xbc200);
    }

    void velocity() {
        auto& x = s.xmm;
        x[1] = this->local(0x17f1eb, 0x34);
        x[0] = this->local(0x17f1f1, 0x48);
        x[3] = this->local(0x17f1f7, 0x58);
        gp[eax] = slot(0x17f1fd, 28);
        flags.minus(read(0x17f201, gp[esp] + 32, 2), gp[eax] & 0xffff, 2);
        x[2] = x[1];
        x[2] = _mm_mul_ss(x[2], this->local(0x17f209, 0x4c));
        x[3] = _mm_mul_ss(x[3], x[0]);
        x[2] = _mm_add_ss(x[2], x[3]);
        x[3] = this->local(0x17f217, 0x5c);
        this->write_scalar(0x17f21d, gp[ebx] + 40, x[2]);
        x[2] = x[1];
        x[2] = _mm_mul_ss(x[2], this->local(0x17f225, 0x50));
        x[1] = _mm_mul_ss(x[1], this->local(0x17f22b, 0x54));
        x[3] = _mm_mul_ss(x[3], x[0]);
        x[2] = _mm_add_ss(x[2], x[3]);
        this->write_scalar(0x17f239, gp[ebx] + 44, x[2]);
        x[2] = this->local(0x17f23e, 0x60);
        x[2] = _mm_mul_ss(x[2], x[0]);
        x[1] = _mm_add_ss(x[1], x[2]);
        this->write_scalar(0x17f24c, gp[ebx] + 48, x[1]);
    }

    // Blend between adjacent emissions using the same scalar operations.
    // The world projection service can change the temporary point and
    // every register, including the factors used by the velocity blend.
    void interpolate() {
        auto& x = s.xmm;
        x[3] = _mm_cvtsi32_ss(x[3], std::bit_cast<std::int32_t>(slot(0x17f257, 36)));
        x[4] = scalar(0x17f25d, 0x46a0d0);
        gp[ecx] = this->signed_short(gp[eax] & 0xffff);
        x[0] = _mm_cvtsi32_ss(x[0], std::bit_cast<std::int32_t>(gp[ecx]));
        x[3] = _mm_div_ss(x[3], x[0]);
        x[0] = scalar(0x17f270, gp[ebp] + 12);
        x[4] = _mm_sub_ss(x[4], x[3]);
        x[0] = _mm_mul_ss(x[0], x[4]);
        x[1] = x[3];
        x[1] = _mm_mul_ss(x[1], scalar(0x17f280, gp[ebx] + 12));
        x[0] = _mm_add_ss(x[0], x[1]);
        x[1] = scalar(0x17f289, gp[edi]);
        this->write_scalar(0x17f28d, gp[ebx] + 12, x[0]);
        const auto component = [&](Word pc, Word field) {
            x[0] = scalar(pc, gp[ebp] + field);
            x[0] = _mm_mul_ss(x[0], x[4]);
            x[1] = _mm_mul_ss(x[1], x[3]);
            x[0] = _mm_add_ss(x[0], x[1]);
        };
        component(0x17f292, 28);
        x[1] = scalar(0x17f2a3, gp[ebx] + 32);
        spill(0x17f2a8, 56, x[0]);
        component(0x17f2ae, 32);
        x[1] = scalar(0x17f2bf, gp[ebx] + 36);
        spill(0x17f2c4, 60, x[0]);
        component(0x17f2ca, 36);
        gp[edx] = gp[esp] + 56;
        spill(0x17f2df, 64, x[0]);
        child(0x17f2e5, 0x11e600);
        gp[edx] = slot(0x17f2ea, 56);
        gp[eax] = slot(0x17f2ee, 60);
        gp[ecx] = slot(0x17f2f2, 64);
        x[1] = scalar(0x17f2f6, gp[ebx] + 40);
        store(0x17f2fb, gp[edi], 4, gp[edx]);
        store(0x17f2fd, gp[edi] + 4, 4, gp[eax]);
        store(0x17f300, gp[edi] + 8, 4, gp[ecx]);
        component(0x17f303, 40);
        x[1] = scalar(0x17f314, gp[ebx] + 44);
        this->write_scalar(0x17f319, gp[ebx] + 40, x[0]);
        x[0] = scalar(0x17f31e, gp[ebp] + 44);
        x[0] = _mm_mul_ss(x[0], x[4]);
        x[1] = _mm_mul_ss(x[1], x[3]);
        x[3] = _mm_mul_ss(x[3], scalar(0x17f32b, gp[ebx] + 48));
        x[0] = _mm_add_ss(x[0], x[1]);
        this->write_scalar(0x17f334, gp[ebx] + 44, x[0]);
        x[0] = scalar(0x17f339, gp[ebp] + 48);
        x[0] = _mm_mul_ss(x[0], x[4]);
        x[0] = _mm_add_ss(x[0], x[3]);
        this->write_scalar(0x17f346, gp[ebx] + 48, x[0]);
    }
    void emit() {
        auto& x = s.xmm;
        gp[edx] = load(0x17f102, 0x4f7210);
        child(0x17f108, 0x16e6a0);
        flags.minus(gp[eax], none, 4);
        save(0x17f110, 68, gp[eax]);
        if (flags.zf) return;
        x[0] = _mm_setzero_ps();
        gp[ebx] = this->offset(gp[eax], 56);
        gp[eax] = gp[edx];
        gp[edi] = load(0x17f12a, gp[eax] + 68);
        gp[edx] = slot(0x17f12d, 44);
        gp[ebx] = flags.plus(gp[ebx], gp[edi], 4);
        gp[edi] = load(0x17f133, 0x4f3cd8);
        store(0x17f139, gp[ebx] + 2, 1, 3);
        store(0x17f13d, gp[ebx] + 3, 1, 255);
        this->write_scalar(0x17f141, gp[ebx] + 4, x[0]);
        this->write_scalar(0x17f146, gp[ebx] + 8, x[0]);
        gp[ecx] = load(0x17f14b, gp[esi] + 20);
        gp[esi] = slot(0x17f14e, 20);
        push(0x17f152, gp[edx]);
        store(0x17f153, gp[ebx] + 12, 4, gp[ecx]);
        push(0x17f156, 0);
        gp[ecx] = gp[esi] + 60;
        gp[edi] = flags.plus(gp[edi], 4, 4);
        gp[eax] = gp[esp] + 96;
        child(0x17f162, 0x148e20);
        gp[esi] = flags.plus(gp[esi], 96, 4);
        gp[ecx] = load(0x17f16a, gp[esi]);
        gp[edi] = gp[ebx] + 28;
        gp[eax] = gp[edi];
        store(0x17f171, gp[eax], 4, gp[ecx]);
        gp[edx] = load(0x17f173, gp[esi] + 4);
        store(0x17f176, gp[eax] + 4, 4, gp[edx]);
        gp[ecx] = load(0x17f179, gp[esi] + 8);
        store(0x17f17c, gp[eax] + 8, 4, gp[ecx]);
        location();
        velocity();
        if (this->less()) interpolate();

        gp[ecx] = slot(0x17f34b, 24);
        gp[edx] = load(0x17f34f, gp[ecx]);
        gp[eax] = slot(0x17f351, 40);
        store(0x17f355, gp[ebx] + 52, 4, gp[edx]);
        gp[edx] = slot(0x17f358, 16);
        const Word count = gp[edx] + 48 + gp[eax] * 2;
        const Word value = flags.increment(read(0x17f35c, count, 2), 2, false);
        store(0x17f35c, count, 2, value);
        gp[eax] = slot(0x17f361, 68);
        store(0x17f365, gp[ecx], 4, gp[eax]);
        gp[esi] = gp[edx];
    }

    void emit_markers() {
        gp[eax] = gp[ebx] & 0xffff;
        gp[ecx] = gp[esp] + 96;
        gp[edx] = gp[esi] + 56;
        save(0x17f078, 36, 0);
        save(0x17f080, 16, gp[ecx]);
        save(0x17f084, 20, gp[edx]);
        save(0x17f088, 44, gp[eax]);
        push(0x17f08c, gp[ebp]);
        do {
            if (!skip_point()) {
                flags.minus(read(0x17f0ef, gp[esp] + 28, 2), gp[eax] & 0xffff, 2);
                save(0x17f0f4, 32, gp[eax]);
                if (!this->less()) {
                    save(0x17f0fe, 36, gp[eax]);
                    do {
                        emit();
                        gp[eax] = slot(0x17f369, 32);
                        gp[edx] = slot(0x17f36d, 36);
                        gp[eax] = flags.increment(gp[eax], 4, false);
                        gp[edx] = flags.increment(gp[edx], 4, false);
                        flags.minus(gp[eax] & 0xffff, read(0x17f373, gp[esp] + 28, 2), 2);
                        save(0x17f378, 32, gp[eax]);
                        save(0x17f37c, 36, gp[edx]);
                    } while (flags.zf || this->less());
                }
            }
            gp[edi] = slot(0x17f38c, 40);
            gp[edx] = slot(0x17f390, 24);
            gp[ecx] = slot(0x17f394, 20);
            gp[eax] = slot(0x17f398, 48);
            gp[edi] = flags.increment(gp[edi], 4, false);
            gp[edx] = flags.plus(gp[edx], 4, 4);
            gp[ecx] = flags.plus(gp[ecx], 112, 4);
            gp[eax] = flags.increment(gp[eax], 4, true);
            save(0x17f3a4, 40, gp[edi]);
            save(0x17f3a8, 24, gp[edx]);
            save(0x17f3ac, 20, gp[ecx]);
            save(0x17f3b0, 48, gp[eax]);
        } while (!flags.zf);
        gp[ebp] = pop(0x17f3ba);
    }
    void update() {
        gp[esp] = flags.minus(gp[esp], 0x214, 4);
        gp[ecx] = load(0x17ef76, table);
        gp[edx] = load(0x17ef7c, gp[ecx] + 68);
        gp[eax] = this->index(gp[eax]) * 9;
        push(0x17ef87, gp[esi]);
        gp[esi] = gp[edx] + gp[eax] * 8;
        gp[eax] = load(0x17ef8b, gp[esi] + 4);
        gp[edx] = load(0x17ef8e, 0x4f0414);
        gp[eax] = flags.shift(this->index(gp[eax]), 4, 4);
        flags.minus(read(0x17ef9c, gp[esp] + 0x21c, 2), 0, 2);
        push(0x17efa5, gp[edi]);
        gp[edi] = load(0x17efa6, gp[edx] + gp[eax] + 8);
        save(0x17efaa, 8, gp[esi]);
        if (!flags.zf) {
            markers();
            if (has_markers()) {
                parameters();
                if (has_markers()) emit_markers();
            }
            gp[ebx] = pop(0x17f3bb);
        }
        gp[edi] = pop(0x17f3bc);
        gp[esi] = pop(0x17f3bd);
        gp[esp] = flags.plus(gp[esp], 0x214, 4);
        finish(0x17f3c4, 8);
    }

    void execute() {
        if constexpr (Entry == 0x17ed80) sample();
        else if constexpr (Entry == 0x17eed0) intervals();
        else if constexpr (Entry == 0x17ef70) update();
        else if constexpr (Entry == 0x1806a0) release_chain();
        else if constexpr (Entry == 0x43810) remove();
        else static_assert(Entry == 0);
    }
};
} // namespace halo2::native_effect_combat
