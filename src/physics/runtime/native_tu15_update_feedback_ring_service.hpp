#pragma once
#include "physics/runtime/native_tu15_frame_stores.hpp"
#include "physics/runtime/native_tu15_update_service.hpp"

namespace halo2::native_update_common::actions {
using moves::add_ss;

// Spatial feedback keeps 32 records, indexed by signed shorts. The
// definition and cursors are live across each distance or clock callback.
template<Word Entry, class State, class Route>
struct FeedbackRingService : Service<Entry, State, Route> {
    static_assert(Entry == 0x1d2940);
    using Base = Service<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags; using Base::call;
    decltype((s.xmm)) x = s.xmm;
    struct Record {
        std::int16_t kind, priority, count, reserved;
        float point[3];
        Word timestamp;
    };
    static_assert(sizeof(Record) == 24 && offsetof(Record, point) == 8);
    static constexpr Word globals = 0x5020a8, head = 60, end = 62, records = 64;
    static constexpr Word now = 4, expire = 8, vacancy = 12, chosen = 16, replace = 20;
    static constexpr Word index = 24, repeat = 28, notify = 29, nearby = 30;

    Word local(Word distance) const { return g[ebp] - distance; }
    Word short_at(Word pc, Word address) { return signed_word(f.read(pc, address, 2)); }
    Word cursor(Word pc) { return short_at(pc, local(index)); }
    Word next(Word value) { return flags.logic(flags.plus(value, 1, 4) & 31, 4); }
    Word offset(Word pc) { return flags.product(cursor(pc), sizeof(Record)); }

    void initialize() {
        f.push(0x1d2977, 0x3f800000);
        call(0x1d297c, 0x1494f0);
        g[ecx] = flags.minus(f.read(0x1d2981, local(now)), g[eax], 4);
        f.store(0x1d2986, local(repeat), g[ecx]);
        f.push(0x1d2989, 0x3f800000);
        call(0x1d298e, 0x1494f0);
        g[edx] = flags.minus(f.read(0x1d2993, local(now)), g[eax], 4);
        f.store(0x1d2998, local(replace), g[edx]);
        f.push(0x1d299b, 0x40400000);
        call(0x1d29a0, 0x1494f0);
        g[ecx] = flags.minus(f.read(0x1d29a5, local(replace)), g[eax], 4);
        const native_frame_stores::Field initial[]{{0x1d29aa,24,4,g[ecx]}, {0x1d29ad,16,4,0},
                                                   {0x1d29b4,3,1,1}, {0x1d29b8,20,2,0xffff}};
        native_frame_stores::publish(f, local(32), initial);
        g[edx] = f.read(0x1d29be, globals);
        s.set(eax, f.read(0x1d29c4, g[edx] + head, 2), 2);
        f.store(0x1d29c8, local(index), g[eax], 2);
    }
    void proximity() {
        f.store(0x1d29f1, local(nearby), 0, 1);
        {
            const Fields params(s.memory, local(index), 42);
            g[edx] = signed_word(f.template field<2>(0x1d29f5, params, index + 16));
            g[eax] = signed_word(f.template field<2>(0x1d29f9, params, 0));
        }
        g[eax] = flags.product(g[eax], sizeof(Record));
        g[ecx] = f.read(0x1d2a00, globals);
        g[eax] = short_at(0x1d2a06, g[ecx] + g[eax] + records);
        if (flags.minus(g[edx], g[eax], 4)) return;
        g[ecx] = offset(0x1d2a0f);
        g[edx] = f.read(0x1d2a16, globals);
        g[ecx] += g[edx] + records + 8;
        g[eax] = f.read(0x1d2a20, g[ebp] + 12);
        call(0x1d2a23, 0x24530);
        x[1] = f.scalar(0x1d2a28, 0x46a0d0);
        flags.scalar_compare(x[1], x[0], false);
        if (!flags.cf && !flags.zf) f.store(0x1d2a35, local(nearby), 1, 1);
    }
    void discard() {
        g[eax] = offset(0x1d2a4f);
        g[ecx] = f.read(0x1d2a56, globals);
        f.store(0x1d2a5c, g[ecx] + g[eax] + records, none, 2);
        g[edx] = cursor(0x1d2a63);
        g[eax] = f.read(0x1d2a67, globals);
        g[ecx] = short_at(0x1d2a6c, g[eax] + head);
        if (!flags.minus(g[edx], g[ecx], 4)) {
            g[edx] = next(cursor(0x1d2a74));
            g[eax] = f.read(0x1d2a7e, globals);
            f.store(0x1d2a83, g[eax] + head, g[edx], 2);
        } else {
            s.set(ecx, f.read(0x1d2a89, local(index), 2), 2);
            f.store(0x1d2a8d, local(vacancy), g[ecx], 2);
        }
    }
    void reset_point() {
        g[edx] = f.read(0x1d2ae3, g[ebp] + 12);
        g[eax] = flags.plus(f.read(0x1d2ae6, local(chosen)), 8, 4);
        g[ecx] = f.read(0x1d2aec, g[edx]);
        f.store(0x1d2aee, g[eax], g[ecx]);
        g[ecx] = f.read(0x1d2af0, g[edx] + 4);
        f.store(0x1d2af3, g[eax] + 4, g[ecx]);
        g[edx] = f.read(0x1d2af6, g[edx] + 8);
        f.store(0x1d2af9, g[eax] + 8, g[edx]);
        g[eax] = flags.logic(0, 4);
    }
    void average() {
        g[ecx] = f.read(0x1d2b05, local(chosen));
        g[edx] = short_at(0x1d2b08, g[ecx] + 4);
        x[0] = _mm_cvtsi32_ss(x[0], std::int32_t(g[edx]));
        x[1] = f.scalar(0x1d2b10, 0x46a0d0);
        x[1] = _mm_div_ss(x[1], x[0]);
        f.write_scalar(0x1d2b1c, local(36), x[1]);
        x[0] = f.scalar(0x1d2b21, 0x46a0d0);
        x[0] = _mm_sub_ss(x[0], f.scalar(0x1d2b29, local(36)));
        f.write_scalar(0x1d2b2e, local(40), x[0]);
        // The first component has a shorter addressing mode than Y and Z.
        constexpr Word starts[]{0x1d2b33, 0x1d2b58, 0x1d2b7e};
        for (Word i = 0; i < 3; ++i) {
            const Word pc = starts[i];
            {
                const Fields saved(s.memory, local(40), 28);
                g[eax] = f.field(pc, saved, 24);
                x[0] = _mm_set_ss(fp::f(f.field(pc + 3, saved, 0)));
            }
            x[0] = mul_ss(x[0], f.scalar(pc + 8, g[eax] + 8 + 4*i));
            {
                const Fields saved(s.memory, local(36), 52);
                g[ecx] = f.field(pc + 13, saved, 48);
                x[1] = _mm_set_ss(fp::f(f.field(pc + 16, saved, 0)));
            }
            x[1] = mul_ss(x[1], f.scalar(pc + 21, g[ecx] + 4*i));
            x[0] = add_ss(x[0], x[1]);
            const Word destination_pc = pc + (i ? 30 : 29);
            g[edx] = f.read(destination_pc, local(chosen));
            f.write_scalar(destination_pc + 3, g[edx] + 8 + 4*i, x[0]);
        }
    }
    void merge() {
        g[eax] = offset(0x1d2aa2);
        g[ecx] = f.read(0x1d2aa9, globals);
        g[edx] = g[ecx] + g[eax] + records;
        f.store(0x1d2ab3, local(chosen), g[edx]);
        g[eax] = f.read(0x1d2ab6, local(chosen));
        g[ecx] = flags.plus(short_at(0x1d2ab9, g[eax] + 4), 1, 4);
        g[edx] = f.read(0x1d2ac0, local(chosen));
        f.store(0x1d2ac3, g[edx] + 4, g[ecx], 2);
        g[eax] = f.read(0x1d2ac7, local(chosen));
        g[ecx] = f.read(0x1d2aca, g[eax] + 20);
        g[edx] = flags.logic(0, 4);
        flags.minus(g[ecx], f.read(0x1d2acf, local(repeat)), 4);
        s.set(edx, flags.sf != flags.of, 1);
        f.store(0x1d2ad5, local(notify), g[edx], 1);
        g[eax] = f.read(0x1d2ad8, local(chosen));
        g[ecx] = f.read(0x1d2adb, g[eax] + 20);
        flags.minus(g[ecx], f.read(0x1d2ade, local(replace)), 4);
        if (flags.sf != flags.of) reset_point();
        else average();
    }
    void scan() {
        for (;;) {
            g[edx] = cursor(0x1d29dc);
            g[eax] = f.read(0x1d29e0, globals);
            g[ecx] = short_at(0x1d29e5, g[eax] + end);
            if (!flags.minus(g[edx], g[ecx], 4)) return;
            proximity();
            g[eax] = offset(0x1d2a39);
            g[ecx] = f.read(0x1d2a40, globals);
            g[edx] = f.read(0x1d2a46, g[ecx] + g[eax] + records + 20);
            flags.minus(g[edx], f.read(0x1d2a4a, local(expire)), 4);
            if (flags.zf || flags.sf != flags.of) discard();
            else {
                g[edx] = f.read(0x1d2a96, local(nearby), 1);
                if (flags.logic(g[edx], 4)) {
                    merge();
                    return;
                }
            }
            g[ecx] = next(cursor(0x1d29ce));
            f.store(0x1d29d8, local(index), g[ecx], 2);
        }
    }

    void allocate() {
        g[eax] = short_at(0x1d2bb5, local(vacancy));
        if (flags.minus(g[eax], none, 4)) {
            s.set(ecx, f.read(0x1d2c17, local(vacancy), 2), 2);
            f.store(0x1d2c1b, local(index), g[ecx], 2);
            return;
        }
        g[ecx] = f.read(0x1d2bbe, globals);
        s.set(edx, f.read(0x1d2bc4, g[ecx] + end, 2), 2);
        f.store(0x1d2bc8, local(index), g[edx], 2);
        g[eax] = f.read(0x1d2bcc, globals);
        g[ecx] = next(short_at(0x1d2bd1, g[eax] + end));
        g[edx] = f.read(0x1d2bdb, globals);
        f.store(0x1d2be1, g[edx] + end, g[ecx], 2);
        g[eax] = f.read(0x1d2be5, globals);
        g[ecx] = short_at(0x1d2bea, g[eax] + end);
        g[edx] = f.read(0x1d2bee, globals);
        g[eax] = short_at(0x1d2bf4, g[edx] + head);
        if (!flags.minus(g[ecx], g[eax], 4)) {
            g[ecx] = f.read(0x1d2bfc, globals);
            g[edx] = next(short_at(0x1d2c02, g[ecx] + head));
            g[eax] = f.read(0x1d2c0c, globals);
            f.store(0x1d2c11, g[eax] + head, g[edx], 2);
        }
    }
    void append() {
        allocate();
        g[edx] = offset(0x1d2c1f);
        g[eax] = f.read(0x1d2c26, globals);
        g[ecx] = g[eax] + g[edx] + records;
        f.store(0x1d2c2f, local(chosen), g[ecx]);
        g[edx] = f.read(0x1d2c32, local(chosen));
        s.set(eax, f.read(0x1d2c35, g[ebp] + 16, 2), 2);
        f.store(0x1d2c39, g[edx], g[eax], 2);
        g[ecx] = f.read(0x1d2c3c, local(chosen));
        s.set(edx, f.read(0x1d2c3f, g[ebp] + 20, 2), 2);
        f.store(0x1d2c43, g[ecx] + 2, g[edx], 2);
        g[eax] = f.read(0x1d2c47, local(chosen));
        f.store(0x1d2c4a, g[eax] + 4, 1, 2);
        {
            const Fields saved(s.memory, local(chosen), 32);
            g[ecx] = f.field(0x1d2c50, saved, chosen + 12);
            g[edx] = f.field(0x1d2c53, saved, 0);
        }
        g[edx] = flags.plus(g[edx], 8, 4);
        g[eax] = f.read(0x1d2c59, g[ecx]);
        f.store(0x1d2c5b, g[edx], g[eax]);
        g[eax] = f.read(0x1d2c5d, g[ecx] + 4);
        f.store(0x1d2c60, g[edx] + 4, g[eax]);
        g[ecx] = f.read(0x1d2c63, g[ecx] + 8);
        f.store(0x1d2c66, g[edx] + 8, g[ecx]);
        {
            const Fields saved(s.memory, local(chosen), 16);
            g[edx] = f.field(0x1d2c69, saved, 0);
            g[eax] = f.field(0x1d2c6c, saved, chosen - now);
        }
        f.store(0x1d2c6f, g[edx] + 20, g[eax]);
    }
    void update() {
        call(0x1d2957, 0x149150);
        f.store(0x1d295c, local(now), g[eax]);
        g[edx] = 0; g[eax] = 0; g[ecx] = flags.logic(0, 4);
        g[edx] = short_at(0x1d296b, g[ebp] + 20);
        flags.logic(g[edx], 4);
        if (flags.zf || flags.sf != flags.of) return;
        initialize();
        scan();
        if (!flags.minus(f.read(0x1d2bab, local(chosen)), 0, 4)) append();
        g[ecx] = f.read(0x1d2c72, local(notify), 1);
        if (!flags.logic(g[ecx], 4)) return;
        g[edx] = f.read(0x1d2c7a, local(chosen));
        f.push(0x1d2c7d, g[edx]); f.push(0x1d2c7e, 1); f.push(0x1d2c80, 3);
        g[eax] = f.read(0x1d2c82, g[ebp] + 8);
        f.push(0x1d2c85, g[eax]); f.push(0x1d2c86, none);
        call(0x1d2c88, 0x203d80);
    }
    Word run() {
        f.push(0x1d2940, g[ebp]); g[ebp] = g[esp];
        g[esp] = flags.minus(g[esp], 52, 4);
        g[eax] = f.read(0x1d2946, globals);
        g[ecx] = f.read(0x1d294b, g[eax] + 1, 1);
        if (flags.logic(g[ecx], 4)) update();
        g[esp] = g[ebp];
        return this->leave(0x1d2c8f, 20, ebp);
    }
};
} // namespace halo2::native_update_common::actions
