#pragma once
#include "physics/runtime/native_tu15_update_shape_base.hpp"
#include "physics/runtime/native_tu15_frame_stores.hpp"
#include "physics/runtime/native_tu15_frame_wake_tree.hpp"
#include "gameplay/units/native_tu15_biped_impulse_body.hpp"

namespace halo2::native_update_common::actions {

template<Word Entry, class State, class Route>
struct EffectImpulse : ShapeCalls<Entry, State, Route> {
    using Base = ShapeCalls<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags;
    using Base::call; using Base::pop; using Base::leave;
    using Base::x; using Base::indirect;

    static_assert(Entry == 0xb98b0 || Entry == 0x1cd7f0);
    enum Argument : Word {
        index = 0x13c, point = 0x140, linear = 0x144, angular = 0x148,
        result_owner = 0x14c, result_linear = 0x150, result_angular = 0x154
    };
    using Field = native_frame_stores::Field;
    static constexpr Word objects = 0x4ecbd0, tags = 0x4f0414, components = 0x52be5c;

    Word slot(Word pc, Word offset) { return f.read(pc, g[esp]+offset); }
    void save(Word pc, Word offset, Word value) { f.store(pc, g[esp]+offset, value); }
    void publish(Word base, std::initializer_list<Field> fields) {
        native_frame_stores::publish(f, base, fields);
    }
    Word tag_index(Word handle) { return flags.shift(flags.logic(handle & 0xffff, 4), 4, 4); }
    bool nonzero(Word value) { flags.logic(value, 4); return !flags.zf; }
    void low(unsigned reg, Word value) { s.set(reg, value, 1, 0); }

    // Reserve two output vectors. The result owner aliases the fifth
    // input argument. Read it again after the component has run.
    Word receive() {
        g[esp] = flags.minus(g[esp], 24, 4);
        g[eax] = g[esp]+12;
        f.push(0xb98b7, g[eax]);
        g[eax] = slot(0xb98b8, 48);
        g[ecx] = g[esp]+4;
        f.push(0xb98c0, g[ecx]);
        g[ecx] = slot(0xb98c1, 48);
        g[edx] = g[esp]+52;
        f.push(0xb98c9, g[edx]);
        g[edx] = slot(0xb98ca, 48);
        f.push(0xb98ce, g[eax]);
        g[eax] = slot(0xb98cf, 48);
        f.push(0xb98d3, g[ecx]);
        g[ecx] = slot(0xb98d4, 48);
        f.push(0xb98d8, g[edx]);
        f.push(0xb98d9, g[eax]);
        f.push(0xb98da, g[ecx]);
        call(0xb98db, 0x1cd7f0);
        flags.logic(g[eax]&255, 1);
        if (!flags.zf) publish_motion();
        g[esp] = flags.plus(g[esp], 24, 4);
        return leave(0xb994e, 20);
    }

    void publish_motion() {
        f.push(0xb98e4, g[esi]);
        f.push(0xb98e5, g[edi]);
        g[edi] = slot(0xb98e6, 52);
        g[eax] = flags.logic(g[edi]&0xffff, 4);
        g[edx] = g[eax]*3;
        g[eax] = f.read(0xb98f4, objects);
        g[ecx] = f.read(0xb98f9, g[eax]+0x44);
        g[esi] = f.read(0xb98fc, g[ecx]+g[edx]*4+8);
        const Word state = g[esi]+0xc1;
        f.store(0xb9900, state, flags.logic(f.read(0xb9900, state, 1)&0xfe, 1), 1);
        g[eax] = g[edi];
        call(0xb9909, 0xb9390);
        g[eax] = g[edi];
        if (!native_frame_wake_tree::transfer_port(f, 0xb9910u, 0xb9915u, g[eax]))
            call(0xb9910, 0xbda50);
        const Fields first(s.memory, g[esp]+8, 8);
        g[eax] = f.field(0xb9915, first, 0);
        g[ecx] = f.field(0xb9919, first, 4);
        g[edx] = g[esi]+0x88;
        f.store(0xb9923, g[edx], g[eax]);
        g[eax] = slot(0xb9925, 16);
        f.store(0xb9929, g[edx]+4, g[ecx]);
        g[ecx] = slot(0xb992c, 20);
        g[esi] = flags.plus(g[esi], 0x94, 4);
        f.store(0xb9936, g[edx]+8, g[eax]);
        const Fields last(s.memory, g[esp]+24, 8);
        g[edx] = f.field(0xb9939, last, 0);
        g[eax] = f.field(0xb993d, last, 4);
        publish(g[esi], {{0xb9941,0,4,g[ecx]}, {0xb9943,4,4,g[edx]}});
        g[edi] = pop(0xb9946);
        f.store(0xb9947, g[esi]+8, g[eax]);
        g[esi] = pop(0xb994a);
    }

    void copy_vector(Word pc, Word offset) {
        const Word input = g[eax];
        g[ecx] = f.read(pc, input);
        save(pc+2, offset, g[ecx]);
        const Fields tail(s.memory, input+4, 8);
        g[ecx] = f.field(pc+6, tail, 0);
        g[eax] = f.field(pc+9, tail, 4);
        save(pc+12, offset+4, g[ecx]);
        save(pc+16, offset+8, g[eax]);
    }

    // The root can differ from the receiver. Scale each present vector
    // by the ratio of tag masses only above the source's lower bound.
    void scale_vector(Word pc, Word offset) {
        for (Word i=0; i<3; ++i, pc+=16, offset+=4) {
            x[1] = f.scalar(pc, g[esp]+offset);
            x[1] = moves::mul_ss(x[1], x[0]);
            f.write_scalar(pc+10, g[esp]+offset, x[1]);
        }
    }
    void scale() {
        g[eax] = f.read(0x1cd8ac, g[edi]);
        g[ecx] = f.read(0x1cd8ae, tags);
        g[eax] = tag_index(g[eax]);
        g[eax] = f.read(0x1cd8bc, g[eax]+g[ecx]+8);
        x[0] = f.scalar(0x1cd8c0, g[eax]+0x14);
        flags.scalar_compare(x[0], f.scalar(0x1cd8c5, 0x46a180), false);
        if (flags.cf || flags.zf) return;
        g[edx] = f.read(0x1cd8d2, g[edx]);
        g[edx] = tag_index(g[edx]);
        g[ecx] = f.read(0x1cd8dd, g[edx]+g[ecx]+8);
        x[0] = f.scalar(0x1cd8e1, g[ecx]+0x14);
        x[0] = _mm_div_ss(x[0], f.scalar(0x1cd8e6, g[eax]+0x14));
        g[eax] = slot(0x1cd8eb, linear);
        if (nonzero(g[eax])) scale_vector(0x1cd8f6, 24);
        g[eax] = slot(0x1cd926, angular);
        if (nonzero(g[eax])) scale_vector(0x1cd931, 36);
    }

    bool component() {
        g[ecx] = g[ebp];
        call(0x1cd82e, 0xbcfb0);
        g[ebx] = g[eax];
        g[eax] = flags.logic(g[eax]&0xffff, 4);
        g[edx] = g[eax]*3;
        g[eax] = slot(0x1cd83d, linear);
        flags.logic(g[eax], 4);
        g[edx] = f.read(0x1cd846, g[esi]+g[edx]*4+8);
        if (!flags.zf) copy_vector(0x1cd84c, 24);
        g[eax] = slot(0x1cd860, angular);
        if (nonzero(g[eax])) copy_vector(0x1cd86b, 36);
        g[eax] = f.read(0x1cd87f, g[edx]+0xb4);
        flags.minus(g[eax], none, 4);
        if (flags.zf) return false;
        g[ecx] = f.read(0x1cd88e, components);
        g[eax] = flags.logic(g[eax]&0xffff, 4);
        g[esi] = g[eax]*5;
        g[eax] = f.read(0x1cd89c, g[ecx]+0x44);
        g[esi] = flags.shift(g[esi], 5, 4);
        g[esi] = flags.plus(g[esi], g[eax], 4);
        flags.minus(g[ebx], g[ebp], 4);
        if (!flags.zf) scale();
        call(0x1cd961, 0x1d9ec0);
        flags.logic(g[eax]&255, 1);
        if (flags.zf) call(0x1cd96a, 0x1d9f10);
        return true;
    }

    void select_rows() {
        g[eax] = slot(0x1cd96f, index);
        flags.minus(g[eax], none, 4);
        if (!flags.zf) {
            flags.minus(g[ebx], g[ebp], 4);
            if (flags.zf) {
                f.push(0x1cd97f, g[eax]);
                g[ecx] = g[ebx];
                call(0x1cd982, 0x186ad0);
                flags.minus(g[eax], none, 4);
                if (!flags.zf) {
                    publish(g[esp], {{0x1cd98c,20,4,1}, {0x1cd994,52,4,g[eax]}});
                    return;
                }
            }
        }
        g[ecx] = f.read(0x1cd99a, g[esi]+0x74);
        g[eax] = flags.logic(0, 4);
        flags.logic(g[ecx], 4);
        if (!flags.zf && flags.sf==flags.of) {
            do {
                save(0x1cd9a3, 52+4*g[eax], g[eax]);
                g[eax] = flags.increment(g[eax], 4, false);
                flags.minus(g[eax], g[ecx], 4);
            } while (flags.sf!=flags.of);
        }
        save(0x1cd9ac, 20, g[ecx]);
    }

    bool accepted() {
        g[edi] = slot(0x1cd9c2, 52+4*g[ebx]);
        g[edx] = f.read(0x1cd9c6, g[esi]+0x70);
        g[ebp] = flags.shift(g[edi]*3, 5, 4);
        g[eax] = f.read(0x1cd9cf, g[edx]+g[ebp]+0x40);
        low(ecx, f.read(0x1cd9d3, g[eax]+0x40, 1));
        flags.logic(g[ecx]&255, 1);
        if (!flags.zf) return false;
        g[eax] = f.read(0x1cd9de, g[eax]+0x3c);
        g[edx] = f.read(0x1cd9e1, g[eax]);
        g[ecx] = g[eax];
        indirect(0x1cd9e5, 0x1cd9e8, g[edx]+0x18);
        flags.minus(g[eax], 6, 4);
        return !flags.zf;
    }

    bool separate(Word pc, unsigned reg) {
        g[reg] = f.read(pc, g[esi]+4);
        g[reg] = flags.right(g[reg], 1, 4, false);
        flags.logic(g[reg]&1, 1);
        return !flags.zf;
    }
    void apply_linear() {
        g[eax] = slot(0x1cd9f1, point);
        if (nonzero(g[eax])) {
            g[ecx] = slot(0x1cd9fc, linear);
            if (!nonzero(g[ecx])) return;
            if (!separate(0x1cda07, ecx)) {
                g[edx] = g[esp]+24;
                g[ecx] = g[esi];
                call(0x1cda17, 0x1d9410);
                g[ebx] = slot(0x1cda1c, 48);
                return;
            }
        }
        g[eax] = slot(0x1cda22, linear);
        if (nonzero(g[eax])) {
            g[edx] = g[esp]+24;
            g[ecx] = g[edi];
            call(0x1cda33, 0x1d92c0);
        }
    }
    void apply_angular() {
        g[eax] = slot(0x1cda38, angular);
        if (nonzero(g[eax]) && !separate(0x1cda43, edx)) {
            g[eax] = g[esp]+36;
            g[ecx] = g[edi];
            g[edx] = g[esi];
            call(0x1cda55, 0x1d9360);
        }
    }

    template<bool Linear>
    void read_motion(Word body) {
        constexpr Word off = Linear ? 0x40 : 0x50;
        constexpr Word pc = Linear ? 0x1cdaa2 : 0x1cdaf1;
        constexpr unsigned first = Linear ? edx : ecx;
        const Fields vector(s.memory, body+off, 12);
        x[0] = _mm_set_ss(fp::f(f.field(pc, vector, 8)));
        x[1] = _mm_set_ss(fp::f(f.field(pc+5, vector, 4)));
        g[first] = f.field(pc+10, vector, 0);
        g[eax] = flags.plus(body, off, 4);
        g[eax] = slot(pc+16, Linear ? result_linear : result_angular);
        publish(g[eax], {{pc+23,0,4,g[first]}, {pc+25,4,4,fp::u(_mm_cvtss_f32(x[1]))},
                        {pc+30,8,4,fp::u(_mm_cvtss_f32(x[0]))}});
    }

    // A child may replace the body, deactivate it, or change the row
    // selected for feedback. Resolve both motion vectors independently.
    void feedback() {
        low(eax, f.read(0x1cda5a, g[esi]+0x18, 1));
        flags.logic(g[eax]&255, 1);
        bool valid = flags.sf==flags.of;
        if (valid) {
            g[edx] = f.read(0x1cda61, g[esi]+0x74);
            g[ecx] = g[eax]&255;
            flags.minus(g[ecx], g[edx], 4);
            valid = flags.sf!=flags.of;
        }
        if (valid) s.set(eax, g[eax]&255, 2, 0);
        else g[eax] = flags.logic(none, 4);
        g[edx] = signed_word(g[eax]);
        flags.minus(g[edx], g[edi], 4);
        if (!flags.zf) return;
        g[ecx] = slot(0x1cda7f, result_owner);
        g[eax] = f.read(0x1cda86, g[esi]+8);
        f.store(0x1cda89, g[ecx], g[eax]);
        g[edx] = f.read(0x1cda8b, g[esi]+0x70);
        g[eax] = f.read(0x1cda8e, g[edx]+g[ebp]+0x40);
        low(ecx, f.read(0x1cda92, g[eax]+0x40, 1));
        flags.logic(g[ecx]&255, 1);
        g[ecx] = f.read(0x1cda97, 0x474d04);
        if (flags.zf) {
            g[eax] = f.read(0x1cda9f, g[eax]+0x3c);
            read_motion<true>(g[eax]);
        } else {
            g[edx] = slot(0x1cdac7, result_linear);
            g[eax] = g[ecx];
            g[edi] = f.read(0x1cdad0, g[eax]);
            f.store(0x1cdad2, g[edx], g[edi]);
            g[edi] = f.read(0x1cdad4, g[eax]+4);
            f.store(0x1cdad7, g[edx]+4, g[edi]);
            g[eax] = f.read(0x1cdada, g[eax]+8);
            f.store(0x1cdadd, g[edx]+8, g[eax]);
        }
        g[edx] = f.read(0x1cdae0, g[esi]+0x70);
        g[ebp] = f.read(0x1cdae3, g[edx]+g[ebp]+0x40);
        low(eax, f.read(0x1cdae7, g[ebp]+0x40, 1));
        flags.logic(g[eax]&255, 1);
        if (flags.zf) {
            g[eax] = f.read(0x1cdaee, g[ebp]+0x3c);
            read_motion<false>(g[eax]);
        } else {
            g[eax] = f.read(0x1cdb16, g[ecx]);
            g[edx] = slot(0x1cdb18, result_angular);
            f.store(0x1cdb1f, g[edx], g[eax]);
            g[eax] = f.read(0x1cdb21, g[ecx]+4);
            f.store(0x1cdb24, g[edx]+4, g[eax]);
            g[ecx] = f.read(0x1cdb27, g[ecx]+8);
            f.store(0x1cdb2a, g[edx]+8, g[ecx]);
        }
        f.store(0x1cdb2d, g[esp]+19, 1, 1);
    }

    void apply_rows() {
        select_rows();
        g[eax] = slot(0x1cd9b0, 20);
        g[ebx] = flags.logic(0, 4);
        flags.logic(g[eax], 4);
        save(0x1cd9b8, 48, g[ebx]);
        if (flags.zf || flags.sf!=flags.of) return;
        do {
            if (accepted()) {
                apply_linear();
                apply_angular();
                feedback();
            }
            g[eax] = slot(0x1cdb32, 20);
            g[ebx] = flags.increment(g[ebx], 4, false);
            flags.minus(g[ebx], g[eax], 4);
            save(0x1cdb39, 48, g[ebx]);
        } while (flags.sf!=flags.of);
    }

    Word resolve() {
        g[esp] = flags.minus(g[esp], 0x124, 4);
        g[eax] = f.read(0x1cd7f6, objects);
        f.push(0x1cd7fb, g[ebp]);
        g[ebp] = slot(0x1cd7fc, 0x12c);
        f.push(0x1cd803, g[esi]);
        g[esi] = f.read(0x1cd804, g[eax]+0x44);
        g[eax] = flags.logic(g[ebp]&0xffff, 4);
        g[ecx] = g[eax]*3;
        f.push(0x1cd811, g[edi]);
        g[edi] = f.read(0x1cd812, g[esi]+g[ecx]*4+8);
        g[ecx] = f.read(0x1cd816, g[edi]+0xb4);
        low(eax, flags.logic(0, 1));
        flags.minus(g[ecx], none, 4);
        f.store(0x1cd821, g[esp]+15, g[eax]&255, 1);
        if (!flags.zf) {
            f.push(0x1cd82b, g[ebx]);
            if (component()) apply_rows();
            low(eax, f.read(0x1cdb43, g[esp]+19, 1));
            g[ebx] = pop(0x1cdb47);
        }
        g[edi] = pop(0x1cdb48);
        g[esi] = pop(0x1cdb49);
        g[ebp] = pop(0x1cdb4a);
        g[esp] = flags.plus(g[esp], 0x124, 4);
        return leave(0x1cdb51, 32);
    }
    Word run() {
        if constexpr (Entry == 0xb98b0) return receive();
        else return resolve();
    }
};
} // namespace halo2::native_update_common::actions
