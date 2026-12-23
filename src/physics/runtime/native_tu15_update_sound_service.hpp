#pragma once
#include "physics/runtime/native_tu15_update_service.hpp"

namespace halo2::native_update_common::actions {
using moves::add_ss;

// TU1.5 attached sound and effect services. The allocation headers and
// effect records keep their original 32-bit layout in the owner's arena.
template<Word Entry, class State, class Route>
struct SoundService : Service<Entry, State, Route> {
    using Base = Service<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags; using Base::call;
    using Base::pop; using Base::leave; using Base::tag; using Base::tag_offset; using Base::object_offset;
    decltype((s.xmm)) x = s.xmm;
    struct Block { Word size, output, next, previous; };
    struct Allocation {
        std::byte prefix[0x28];
        Word data, size, available, first, last;
        std::uint8_t external, recycle, unused, debug;
    };
    static_assert(sizeof(Block) == 16 && sizeof(Allocation) == 64);

    bool allocate_block() {
        if (!flags.zf) {
            f.push(0x1910d6, g[edi]);
            g[eax] = g[ebx];
            call(0x1910d9, 0x191480);
            if (flags.logic(g[eax], 4)) return true;
            f.push(0x1910e2, g[esi]);
            f.push(0x1910e3, g[ebp]);
            f.push(0x1910e4, g[ebx]);
            call(0x1910e5, 0x1913f0);
            if (flags.logic(g[eax], 4)) return true;
            f.push(0x1910ee, g[esi]);
            f.push(0x1910ef, g[ebp]);
        }
        f.push(0x1910f0, g[ebx]);
        f.push(0x1910f1, g[edi]);
        call(0x1910f2, 0x191350);
        return flags.logic(g[eax], 4);
    }

    Word allocate() {
        f.push(0x1910a0, g[ebx]);
        f.push(0x1910a1, g[ebp]);
        g[ebp] = f.read(0x1910a2, g[esp] + 20);
        f.push(0x1910a6, g[esi]);
        f.push(0x1910a7, g[edi]);
        g[edi] = g[ecx];
        s.set(ecx, f.read(0x1910aa, g[edi] + offsetof(Allocation, debug), 1), 1);
        g[esi] = g[eax];
        g[eax] = flags.logic(g[ecx], 1) ? 2 * sizeof(Block) : sizeof(Block);
        g[ecx] = f.read(0x1910bd, g[esp] + 24);
        g[ebx] = g[eax] + g[ecx];
        if (flags.logic(g[ebx] & 15, 1))
            g[ebx] = flags.increment(flags.logic(g[ebx] | 15, 4), 4, false);
        s.set(eax, f.read(0x1910cd, g[edi] + offsetof(Allocation, recycle), 1), 1);
        flags.logic(g[eax], 1);
        f.push(0x1910d2, g[esi]);
        f.push(0x1910d3, g[ebp]);
        if (!allocate_block()) {
            f.reached(0);
            g[edi] = pop(0x191122);
            g[esi] = pop(0x191123);
            g[ebp] = pop(0x191124);
            s.set(eax, flags.logic(0, 1), 1);
            return leave(0x191127, 12, ebx);
        }
        f.reached(1);
        s.set(ecx, f.read(0x1910fb, g[edi] + offsetof(Allocation, external), 1), 1);
        g[edx] = flags.logic(0, 4);
        flags.logic(g[ecx], 1);
        g[ecx] = f.read(0x191102, g[esp] + 20);
        g[edx] = flags.logic(flags.increment(!flags.zf, 4, true) & g[ecx], 4);
        f.store(0x19110c, g[eax] + offsetof(Block, output), g[edx]);
        g[edx] = f.read(0x19110f, g[eax]);
        const Word remaining = g[edi] + offsetof(Allocation, available);
        f.store(0x191111, remaining, flags.minus(f.read(0x191111, remaining), g[edx], 4));
        g[edi] = pop(0x191114);
        g[esi] = pop(0x191115);
        g[eax] = flags.plus(g[eax], sizeof(Block), 4);
        g[ebp] = pop(0x191119);
        f.store(0x19111a, g[ecx], g[eax]);
        s.set(eax, 1, 1);
        return leave(0x19111e, 12, ebx);
    }

    void write_debug_header() {
        g[esi] = flags.plus(g[esi], sizeof(Block), 4);
        flags.logic(g[eax], 1);
        f.push(0x191395, g[ebx]);
        g[ebx] = flags.logic(g[esi] - Word(sizeof(Block)), 4);
        if (!flags.zf) {
            {
                const Fields args(s.memory, g[esp] + 28, 8);
                g[eax] = f.field(0x19139d, args, 0);
                g[ecx] = f.field(0x1913a1, args, 4);
            }
            f.store(0x1913a5, g[ebx], 0x68656164);
            f.store(0x1913ab, g[ebx] + 4, g[eax]);
            f.store(0x1913ae, g[ebx] + 8, g[ecx]);
            call(0x1913b1, 0x33b590);
            f.store(0x1913b6, g[ebx] + 12, g[eax]);
        }
        g[ebx] = pop(0x1913b9);
    }

    bool space_available() {
        const Fields arena(s.memory, g[ebp], sizeof(Allocation));
        g[edi] = f.field(0x191357, arena, offsetof(Allocation, last));
        g[eax] = flags.logic(0, 4);
        if (flags.logic(g[edi], 4)) {
            s.set(edx, f.template field<1>(0x191365, arena, offsetof(Allocation, debug)), 1);
            g[ecx] = flags.logic(g[edx], 1) ? g[edi] - Word(sizeof(Block)) : g[edi];
            g[esi] = flags.plus(f.read(0x191371, g[edi]), g[ecx], 4);
        } else g[esi] = f.field(0x191360, arena, offsetof(Allocation, data));
        // The preceding block and stack may be serviced by other banks.
        // Reacquire arena fields after each unrelated memory call.
        const Fields bounds(s.memory, g[ebp] + offsetof(Allocation, data), 8);
        g[edx] = f.field(0x191375, bounds, 0);
        g[ecx] = flags.plus(f.field(0x191378, bounds, 4), g[edx], 4);
        g[edx] = flags.plus(f.read(0x19137d, g[esp] + 20), g[esi], 4);
        flags.minus(g[edx], g[ecx], 4);
        if (!flags.cf && !flags.zf) return false;
        s.set(eax, f.read(0x191387, g[ebp] + offsetof(Allocation, debug), 1), 1);
        return true;
    }

    Word append() {
        f.push(0x191350, g[ebp]);
        g[ebp] = f.read(0x191351, g[esp] + 8);
        f.push(0x191355, g[esi]);
        f.push(0x191356, g[edi]);
        if (!space_available()) {
            f.reached(0);
            return leave(0x1913e4, 16, edi, esi, ebp);
        }
        if (flags.logic(g[eax], 1)) write_debug_header();
        flags.logic(g[edi], 4);
        g[edx] = f.read(0x1913bc, g[esp] + 20);
        f.store(0x1913c0, g[esi], g[edx]);
        f.store(0x1913c2, g[esi] + offsetof(Block, next), 0);
        f.store(0x1913c9, g[esi] + offsetof(Block, previous), g[edi]);
        if (flags.zf) {
            f.reached(1);
            g[edi] = pop(0x1913ce);
            f.store(0x1913cf, g[ebp] + offsetof(Allocation, first), g[esi]);
            f.store(0x1913d2, g[ebp] + offsetof(Allocation, last), g[esi]);
            g[eax] = g[esi];
            return leave(0x1913d7, 16, esi, ebp);
        }
        f.reached(2);
        f.store(0x1913dc, g[edi] + offsetof(Block, next), g[esi]);
        f.store(0x1913df, g[ebp] + offsetof(Allocation, last), g[esi]);
        g[eax] = g[esi];
        return leave(0x1913e4, 16, edi, esi, ebp);
    }

    Word queue_effect() {
        g[esp] = flags.minus(g[esp], 0xa4, 4);
        x[0] = f.scalar(0x179546, 0x46a0d0);
        f.push(0x17954e, g[esi]);
        g[eax] = flags.logic(0, 4);
        f.push(0x179551, g[edi]);
        g[ecx] = 24;
        g[edi] = g[esp] + 8;
        const Word direction = (s.other_flags & 1024) ? -4u : 4;
        while (g[ecx]) {
            f.store(0x17955b, g[edi], g[eax]);
            g[edi] += direction;
            --g[ecx];
        }
        g[esi] = f.read(0x17955d, g[esp] + 8);
        g[eax] = flags.logic(none, 4);
        f.store(0x179564, g[esp] + 0x20, none, 2);
        f.store(0x179569, g[esp] + 0x18, none);
        f.store(0x17956d, g[esp] + 0x14, none);
        f.store(0x179571, g[esp] + 0x1c, none, 2);
        g[ecx] = flags.logic(0, 4);
        g[eax] = 0xff808080;
        f.store(0x17957d, g[esp] + 0x5c, g[eax]);
        f.store(0x179581, g[esp] + 0x60, g[eax]);
        g[eax] = f.read(0x179585, g[esp] + 0xb0);
        f.store(0x17958c, g[esp] + 0x38, g[ecx]);
        f.store(0x179590, g[esp] + 0x64, g[ecx]);
        g[ecx] = f.read(0x179594, g[esp] + 0xb4);
        f.store(0x17959b, g[esp] + 12, g[eax]);
        g[eax] = f.read(0x17959f, g[esp] + 0xb8);
        g[esi] = flags.logic(g[esi] | 7, 4);
        f.store(0x1795a9, g[esp] + 0x3c, g[ecx]);
        s.set(ecx, f.read(0x1795ad, g[esp] + 0xbc, 2), 2);
        f.store(0x1795b5, g[esp] + 8, g[esi]);
        f.store(0x1795b9, g[esp] + 0x40, g[eax]);
        g[esi] = g[esp] + 0x68;
        g[eax] = g[edx];
        f.write_scalar(0x1795c3, g[esp] + 0x48, x[0]);
        f.write_scalar(0x1795c9, g[esp] + 0x4c, x[0]);
        f.store(0x1795cf, g[esp] + 16, g[edx]);
        f.store(0x1795d3, g[esp] + 0x44, g[ecx], 2);
        call(0x1795d8, 0xbbe00);
        g[eax] = g[esp] + 0x74;
        g[ecx] = g[esi];
        call(0x1795e3, 0x1791c0);
        g[edx] = g[eax];
        g[eax] = g[esp] + 8;
        f.push(0x1795ee, g[eax]);
        f.store(0x1795ef, g[esp] + 0x28, g[edx]);
        f.store(0x1795f3, g[esp] + 0x2c, 2);
        call(0x1795fb, 0x178e30);
        g[edi] = pop(0x179600);
        g[esi] = pop(0x179601);
        return f.finish(0x179608, 0xa4, 16, Fields(s.memory, g[esp] + 0xa4, 4));
    }

    bool attached_effect() {
        struct Attachment { Word type, effect; };
        const Fields list(s.memory, g[edx], g[eax] <= 512 ? g[eax] * sizeof(Attachment) : sizeof(Attachment));
        do {
            const Word row = g[ecx] * sizeof(Attachment);
            if (!flags.minus(f.template field<1>(0x17e090, list, row), 2, 1)) {
                g[eax] = f.field(0x17e09d, list, row + offsetof(Attachment, effect));
                return true;
            }
            g[ecx] = flags.increment(g[ecx], 4, false);
            flags.minus(g[ecx], g[eax], 4);
        } while (flags.sf != flags.of);
        return false;
    }

    bool valid_effect() {
        if (flags.sf == flags.of) return false;
        {
            const Fields table(s.memory, g[edx] + 0x24, 36);
            g[ecx] = f.field(0x17e0bc, table, 0);
            g[ebx] = f.field(0x17e0bf, table, 32);
        }
        g[ecx] = flags.product(g[ecx], g[esi]);
        const Fields effect(s.memory, g[ecx] + g[ebx], 0x5c);
        s.set(edx, f.template field<2>(0x17e0c5, effect, 0), 2);
        g[ecx] = flags.plus(g[ecx], g[ebx], 4);
        if (!flags.logic(g[edx], 2)) return false;
        g[edx] = signed_word(g[edx]);
        g[esi] = flags.right(g[eax], 16, 4, true);
        if (flags.minus(g[edx], g[esi], 4)) return false;
        g[edx] = f.field(0x17e0dc, effect, 0x58);
        g[ecx] = f.field(0x17e0df, effect, 0x48);
        return true;
    }

    Word refresh_effect() {
        f.object_table(0x17e060);
        g[eax] = object_offset(g[eax]);
        g[ecx] = f.body(0x17e071, g[edx], g[eax]);
        {
            const Fields refs(s.memory, g[ecx] + 0x11c, 4);
            g[eax] = signed_word(f.template field<2>(0x17e075, refs, 0));
            g[edx] = flags.plus(signed_word(f.template field<2>(0x17e07c, refs, 2)), g[ecx], 4);
        }
        g[eax] = flags.right(g[eax], 3, 4, false);
        g[ecx] = flags.logic(0, 4);
        if (!flags.logic(g[eax], 4) || flags.sf != flags.of) return leave(0x17e0f2, 0);
        f.push(0x17e08e, g[ebx]);
        if (!attached_effect()) return leave(0x17e09b, 0, ebx);
        if (flags.minus(g[eax], none, 4)) {
            g[edx] = f.read(0x17e0a6, 0x4f720c);
            g[ecx] = f.read(0x17e0ac, g[edx] + 0x38);
            f.push(0x17e0af, g[esi]);
            g[esi] = flags.logic(g[eax] & 0xffff, 4);
            flags.minus(g[esi], g[ecx], 4);
            if (valid_effect()) {
                f.reached(1);
                f.push(0x17e0e2, 0);
                f.push(0x17e0e4, 0);
                f.push(0x17e0e6, g[edx]);
                f.push(0x17e0e7, g[ecx]);
                g[ecx] = flags.logic(none, 4);
                call(0x17e0eb, 0x17b1f0);
            } else f.reached(0);
            g[esi] = pop(0x17e0f0);
        }
        return leave(0x17e0f1, 0, ebx);
    }

    Word attach_sound() {
        g[eax] = flags.logic(none, 4);
        if (!flags.minus(g[esi], none, 4)) return leave(0x18bdef, 8);
        g[edx] = f.read(0x18bd88, 0x4f9b5c);
        call(0x18bd8e, 0x16e6a0);
        if (!flags.minus(g[eax], none, 4)) return leave(0x18bdef, 8);
        g[edx] = f.read(0x18bd98, g[edx] + 0x44);
        g[ecx] = g[edx] + object_offset(g[eax]) * 8;
        f.store(0x18bda9, g[ecx] + 12, g[esi]);
        g[edx] = flags.logic(0, 4);
        f.store(0x18bdae, g[ecx] + 2, 3, 1);
        f.store(0x18bdb2, g[ecx] + 4, 0, 2);
        f.store(0x18bdb6, g[ecx] + 5, flags.logic(f.read(0x18bdb6, g[ecx] + 5, 1) | 1, 1), 1);
        if (flags.minus(g[edi], none, 4)) {
            f.reached(1);
            g[edx] = f.read(0x18bdbf, g[esp] + 8);
            f.store(0x18bdc3, g[ecx] + 3, 1, 1);
            f.store(0x18bdc7, g[ecx] + 20, g[edx]);
            s.set(edx, f.read(0x18bdca, g[esp] + 4, 2), 2);
            f.store(0x18bdcf, g[ecx] + 16, g[edi]);
            f.store(0x18bdd2, g[ecx] + 6, g[edx], 2);
            return leave(0x18bdd6, 8);
        }
        f.reached(0);
        f.store(0x18bdd9, g[ecx] + 6, none, 2);
        f.store(0x18bddf, g[ecx] + 3, 0, 1);
        f.store(0x18bde2, g[ecx] + 16, 0);
        f.store(0x18bde5, g[ecx] + 20, none, 1);
        f.store(0x18bde9, g[ecx] + 22, none, 2);
        return leave(0x18bdef, 8);
    }

    Word find_group() {
        g[eax] = flags.logic(none, 4);
        if (!flags.minus(g[ecx], none, 4)) return leave(0x170027, 0);
        g[edx] = f.read(0x16ffe8, moves::animation::globals::tag_instances);
        g[ecx] = tag_offset(g[ecx]);
        flags.logic(g[edi], 4);
        g[ecx] = tag(0x16fff9, g[edx], g[ecx]);
        if (flags.zf) {
            g[edx] = f.read(0x16ffff, g[ecx] + 0x50);
            if (!flags.logic(g[edx], 4) || flags.sf != flags.of) return leave(0x170027, 0);
            g[eax] = flags.logic(0, 4);
            return leave(0x170008, 0);
        }
        f.push(0x170009, g[esi]);
        g[esi] = f.read(0x17000a, g[ecx] + 0x50);
        g[edx] = flags.logic(0, 4);
        if (!flags.logic(g[esi], 4) || flags.sf != flags.of) return leave(0x170026, 0, esi);
        g[ecx] = f.read(0x170013, g[ecx] + 0x54);
        constexpr Word stride = 0x38;
        const Fields list(s.memory, g[ecx], g[esi] < 72 ? g[esi] * stride : stride);
        do {
            if (!flags.minus(f.field(0x170016, list, g[ecx] - list.base), g[edi], 4)) {
                f.reached(1);
                g[eax] = g[edx];
                return leave(0x170026, 0, esi);
            }
            g[edx] = flags.increment(g[edx], 4, false);
            g[ecx] = flags.plus(g[ecx], stride, 4);
            flags.minus(g[edx], g[esi], 4);
        } while (flags.sf != flags.of);
        f.reached(0);
        return leave(0x170022, 0, esi);
    }

    struct Choice { std::byte payload[24]; Word weight; };
    static_assert(sizeof(Choice) == 28);
    static constexpr Word stride = sizeof(Choice), weight = offsetof(Choice, weight);
    __m128 value(Word pc, const Fields &list, Word offset) {
        return _mm_set_ss(fp::f(f.field(pc, list, offset)));
    }

    // Preserve TU1.5's four-way addition order. The first lane in each
    // group is the left operand, including for unequal NaN payloads.
    void accumulate_weights() {
        if (flags.sf == flags.of) {
            g[esi] = flags.increment(flags.right(g[edx] - 4, 2, 4, false), 4, false);
            g[ecx] = g[ebx] + weight + stride;
            g[edi] = g[esi] * 4;
            do {
                const Fields block(s.memory, g[ecx] - stride, 3 * stride + 4);
                x[2] = value(0x170b90, block, 0);
                x[2] = add_ss(x[2], x[1]);
                x[2] = add_ss(x[2], value(0x170b99, block, stride));
                x[2] = add_ss(x[2], value(0x170b9d, block, 2 * stride));
                x[2] = add_ss(x[2], value(0x170ba2, block, 3 * stride));
                g[ecx] = flags.plus(g[ecx], 4 * stride, 4);
                g[esi] = flags.increment(g[esi], 4, true);
                x[1] = x[2];
            } while (!flags.zf);
            f.write_scalar(0x170bb0, g[esp] + 8, x[1]);
        }
        flags.minus(g[edi], g[edx], 4);
        if (flags.sf != flags.of) {
            g[ecx] = flags.product(g[edi], stride);
            g[esi] = g[ebx] + g[ecx] + weight;
            g[ecx] = flags.minus(g[edx], g[edi], 4);
            do {
                x[1] = add_ss(x[1], f.scalar(0x170bc7, g[esi]));
                g[esi] = flags.plus(g[esi], stride, 4);
                g[ecx] = flags.increment(g[ecx], 4, true);
            } while (!flags.zf);
            f.write_scalar(0x170bd1, g[esp] + 8, x[1]);
        }
    }

    void threshold() {
        auto &st = s.fp;
        g[esi] = f.read(0x170bd7, 0x4f3cd8);
        g[ecx] = flags.product(f.read(0x170bdd, g[esi]), 0x19660d);
        g[ecx] = flags.plus(g[ecx], 0x3c6ef35f, 4);
        f.store(0x170beb, g[esi], g[ecx]);
        g[ecx] = flags.logic(flags.right(g[ecx], 16, 4, false), 4);
        f.store(0x170bf2, g[esp] + 12, g[ecx]);
        st.push(static_cast<long double>(fp::si(f.read(0x170bf6, g[esp] + 12))));
        if (flags.sf != flags.of)
            st.st(0) = fp::add(st.st(0), fp::ext(fp::f(f.read(0x170bfc, 0x46a0c8))));
        st.st(0) = fp::mul(st.st(0), fp::ext(fp::f(f.read(0x170c02, 0x46a160))));
        g[ecx] = flags.logic(0, 4);
        flags.logic(g[edx], 4);
        st.st(0) = fp::mul(st.st(0), fp::ext(fp::f(f.read(0x170c0c, g[esp] + 8))));
        f.store(0x170c10, g[esp] + 8, fp::u(fp::spill(st.st(0))));
        st.pop();
    }

    Word choose_variant() {
        g[esp] = flags.minus(g[esp], 8, 4);
        g[eax] = none;
        if (!g[edx]) return f.finish(0x170b50, 8, 0, Fields(s.memory, g[esp] + 8, 4));
        if (g[edx] == 1) {
            g[eax] = 0;
            return f.finish(0x170b5b, 8, 0, Fields(s.memory, g[esp] + 8, 4));
        }
        flags.minus(g[edx], 1, 4);
        if (flags.sf != flags.of) return f.finish(0x170c4c, 8, 0, Fields(s.memory, g[esp] + 8, 4));
        x[0] = _mm_setzero_ps();
        f.push(0x170b65, g[esi]);
        f.push(0x170b66, g[edi]);
        g[edi] = flags.logic(0, 4);
        flags.minus(g[edx], 4, 4);
        x[1] = x[0];
        f.write_scalar(0x170b6f, g[esp] + 8, x[1]);
        accumulate_weights();
        threshold();
        x[1] = f.scalar(0x170c16, g[esp] + 8);
        g[esi] = g[ebx] + weight;
        // No view may straddle the random seed and stack writes above.
        const Fields options(s.memory, g[esi], g[edx] <= 146 ? (g[edx] - 1) * stride + 4 : 4);
        do {
            x[2] = value(0x170c20, options, g[esi] - options.base);
            x[2] = add_ss(x[2], x[0]);
            x[0] = x[2];
            flags.scalar_compare(x[0], x[1], false);
            if (!flags.cf) break;
            g[edi] = g[edx] - 1;
            if (!flags.minus(g[ecx], g[edi], 4)) break;
            g[ecx] = flags.increment(g[ecx], 4, false);
            g[esi] = flags.plus(g[esi], stride, 4);
            flags.minus(g[ecx], g[edx], 4);
        } while (flags.sf != flags.of);
        f.reached(g[ecx] != 0);
        g[eax] = g[ecx];
        g[edi] = pop(0x170c47);
        g[esi] = pop(0x170c48);
        return f.finish(0x170c4c, 8, 0, Fields(s.memory, g[esp] + 8, 4));
    }

    Word run() {
        if constexpr (Entry == 0x1910a0) return allocate();
        if constexpr (Entry == 0x191350) return append();
        if constexpr (Entry == 0x179540) return queue_effect();
        if constexpr (Entry == 0x17e060) return refresh_effect();
        if constexpr (Entry == 0x18bd80) return attach_sound();
        if constexpr (Entry == 0x16ffe0) return find_group();
        if constexpr (Entry == 0x170b40) return choose_variant();
    }
};
} // namespace halo2::native_update_common::actions
