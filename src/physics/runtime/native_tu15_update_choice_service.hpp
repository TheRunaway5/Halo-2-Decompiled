#pragma once
#include "physics/runtime/native_tu15_update_service.hpp"

namespace halo2::native_update_common::actions {
using moves::add_ss;

// 170930 builds the array consumed by the weighted choice in 170B40.
// The source can retry once with the secondary key cleared if it found
// no usable records. Only a nonempty random list consumes a seed.
template<Word Entry, class State, class Route>
struct ChoiceService : Service<Entry, State, Route> {
    static_assert(Entry == 0x170930);
    using Base = Service<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags; using Base::pop;
    decltype((s.xmm)) x = s.xmm;
    struct Choice {
        Word name, index, key, selector, resource, data, weight;
    };
    struct Variant {
        Word prefix;
        std::uint8_t name, selector;
        std::uint16_t key;
        Word reserved, resource, data, probability;
    };
    static_assert(sizeof(Choice) == 28 && sizeof(Variant) == 24);
    static constexpr Word out_count = 0x40, randomize = 0x3c, selector = 0x38, key = 0x34;
    static constexpr Word first = 0x2c, requested = 0x30, again = 0x24;

    void random_threshold() {
        auto &st = s.fp;
        g[esi] = f.read(0x1709ac, 0x4f3cd8);
        g[ecx] = flags.product(f.read(0x1709b2, g[esi]), 0x19660d);
        g[ecx] = flags.plus(g[ecx], 0x3c6ef35f, 4);
        f.store(0x1709c0, g[esi], g[ecx]);
        g[ecx] = flags.logic(flags.right(g[ecx], 16, 4, false), 4);
        f.store(0x1709c7, g[esp] + 32, g[ecx]);
        st.push(static_cast<long double>(fp::si(f.read(0x1709cb, g[esp] + 32))));
        if (flags.sf != flags.of)
            st.st(0) = fp::add(st.st(0), fp::ext(fp::f(f.read(0x1709d1, 0x46a0c8))));
        st.st(0) = fp::mul(st.st(0), fp::ext(fp::f(f.read(0x1709d7, 0x46a160))));
        g[esi] = f.read(0x1709dd, g[eax] + 12);
        g[ebp] = flags.logic(0, 4);
        flags.logic(g[esi], 4);
        f.store(0x1709e4, g[esp] + 32, fp::u(fp::spill(st.st(0))));
        st.pop();
        x[1] = x[3];
    }

    bool threshold_crossed() {
        g[ecx] = f.read(0x1709ed, g[eax] + 16);
        x[2] = f.scalar(0x1709f0, g[esp] + 32);
        const Word count = g[esi] <= 4096 / sizeof(Variant) ? g[esi] : 1;
        const Fields choices(s.memory, g[ecx], count * sizeof(Variant));
        do {
            const Word offset = g[ecx] - choices.base + offsetof(Variant, probability);
            x[0] = _mm_set_ss(fp::f(f.field(0x170a00, choices, offset)));
            x[0] = add_ss(x[0], x[1]);
            flags.scalar_compare(x[0], x[2], false);
            if (!flags.cf && !flags.zf) return true;
            g[ebp] = flags.increment(g[ebp], 4, false);
            g[ecx] = flags.plus(g[ecx], sizeof(Variant), 4);
            flags.minus(g[ebp], g[esi], 4);
            x[1] = x[0];
        } while (flags.sf != flags.of);
        return false;
    }

    void random_variant() {
        random_threshold();
        if (flags.zf || flags.sf != flags.of) {
            g[ebp] = tick::sx8(f.read(0x170a4e, g[eax] + 4, 1));
            return;
        }
        if (!threshold_crossed()) {
            g[ebp] = tick::sx8(f.read(0x170a19, g[eax] + 4, 1));
            return;
        }
        {
            const Fields selected(s.memory, g[ecx], sizeof(Variant));
            g[esi] = f.field(0x170a1f, selected, offsetof(Variant, data));
            g[ebp] = tick::sx8(f.template field<1>(0x170a22, selected, offsetof(Variant, name)));
            g[ebx] = f.field(0x170a26, selected, offsetof(Variant, resource));
        }
        f.store(0x170a29, g[esp] + 16, g[esi]);
        {
            const Fields keys(s.memory, g[ecx], sizeof(Variant));
            g[esi] = f.template field<2>(0x170a2d, keys, offsetof(Variant, key));
            s.set(ecx, f.template field<1>(0x170a31, keys, offsetof(Variant, selector)), 1);
        }
        f.store(0x170a34, g[esp] + 28, g[esi]);
        f.store(0x170a38, g[esp] + 15, g[ecx], 1);
    }

    bool match_variant() {
        g[ebx] = f.read(0x170a54, g[eax] + 12);
        g[ecx] = flags.logic(0, 4);
        if (!flags.logic(g[ebx], 4) || flags.sf != flags.of) return false;
        g[esi] = f.read(0x170a61, g[eax] + 16);
        do {
            g[ebp] = f.read(0x170a64, g[esi] + offsetof(Variant, key), 2);
            if (!flags.minus(g[ebp], f.read(0x170a68, g[esp] + key), 4)) {
                g[ebp] = f.read(0x170a6e, g[esi] + offsetof(Variant, selector), 1);
                if (!flags.minus(g[ebp], f.read(0x170a72, g[esp] + selector), 4)) {
                    const Fields selected(s.memory, g[esi], sizeof(Variant));
                    g[ecx] = f.field(0x170a82, selected, offsetof(Variant, data));
                    g[ebp] = tick::sx8(f.template field<1>(0x170a85, selected, offsetof(Variant, name)));
                    g[ebx] = f.field(0x170a89, selected, offsetof(Variant, resource));
                    f.store(0x170a8c, g[esp] + 16, g[ecx]);
                    return true;
                }
            }
            g[ecx] = flags.increment(g[ecx], 4, false);
            g[esi] = flags.plus(g[esi], sizeof(Variant), 4);
            flags.minus(g[ecx], g[ebx], 4);
        } while (flags.sf != flags.of);
        return false;
    }

    bool select_variant() {
        g[ecx] = f.read(0x170971, g[esp] + key);
        g[eax] = f.read(0x170975, g[esi] + 12);
        g[esi] = f.read(0x170978, g[esp] + 24);
        f.store(0x17097c, g[esp] + 28, g[ecx]);
        s.set(ecx, f.read(0x170980, g[esp] + selector, 1), 1);
        f.store(0x170984, g[esp] + 15, g[ecx], 1);
        s.set(ecx, f.read(0x170988, g[esp] + randomize, 1), 1);
        g[eax] = flags.plus(g[eax], g[esi], 4);
        g[ebx] = flags.logic(none, 4);
        flags.logic(g[ecx], 1);
        f.store(0x170993, g[esp] + 16, 0);
        if (!flags.zf) {
            g[ecx] = f.read(0x1709a1, g[eax] + 12);
            if (flags.logic(g[ecx], 4) && flags.sf == flags.of) {
                f.reached(1);
                random_variant();
                return true;
            }
        }
        {
            const Fields keys(s.memory, g[esp] + key, 8);
            g[ecx] = f.field(0x170a3e, keys, 0);
            if (!flags.logic(g[ecx], 4)) {
                g[ecx] = f.field(0x170a46, keys, 4);
                flags.logic(g[ecx], 4);
            }
        }
        if (!flags.zf) {
            f.reached(2);
            return match_variant();
        }
        f.reached(0);
        g[ebp] = tick::sx8(f.read(0x170a4e, g[eax] + 4, 1));
        return true;
    }

    // The count and output can alias. Each component therefore resolves
    // its destination from the current counter after the previous store.
    void append() {
        g[ecx] = f.read(0x170a90, g[edx]);
        flags.minus(g[ecx], f.read(0x170a92, g[esp] + out_count), 4);
        if (flags.sf == flags.of) return;
        g[ecx] = flags.product(g[ecx], sizeof(Choice));
        g[esi] = f.read(0x170a9b, g[esp] + 20);
        f.store(0x170a9f, g[edi] + g[ecx] + offsetof(Choice, name), g[ebp]);
        g[ecx] = flags.product(f.read(0x170aa2, g[edx]), sizeof(Choice));
        f.store(0x170aa7, g[edi] + g[ecx] + offsetof(Choice, index), g[esi]);
        g[ecx] = f.read(0x170aab, g[edx]);
        g[esi] = f.read(0x170aad, g[esp] + 28);
        g[ecx] = flags.product(g[ecx], sizeof(Choice));
        f.store(0x170ab4, g[edi] + g[ecx] + offsetof(Choice, key), g[esi]);
        g[esi] = f.read(0x170ab8, g[edx]);
        g[ecx] = f.read(0x170aba, g[esp] + 15, 1);
        g[esi] = flags.product(g[esi], sizeof(Choice));
        f.store(0x170ac2, g[edi] + g[esi] + offsetof(Choice, selector), g[ecx]);
        g[ecx] = f.read(0x170ac6, g[edx]);
        g[esi] = f.read(0x170ac8, g[esp] + 16);
        g[ecx] = flags.product(g[ecx], sizeof(Choice));
        f.store(0x170acf, g[edi] + g[ecx] + offsetof(Choice, resource), g[ebx]);
        g[ecx] = flags.product(f.read(0x170ad3, g[edx]), sizeof(Choice));
        f.store(0x170ad8, g[edi] + g[ecx] + offsetof(Choice, data), g[esi]);
        g[ecx] = f.read(0x170adc, g[edx]);
        g[eax] = f.read(0x170ade, g[eax] + 8);
        g[ecx] = flags.product(g[ecx], sizeof(Choice));
        f.store(0x170ae4, g[edi] + g[ecx] + offsetof(Choice, weight), g[eax]);
        f.store(0x170ae8, g[edx], flags.increment(f.read(0x170ae8, g[edx]), 4, false));
    }

    void scan() {
        f.store(0x17095a, g[esp] + 24, g[ecx]);
        do {
            g[eax] = f.read(0x170960, g[esp] + requested);
            if ((!flags.minus(g[eax], none, 4) || !flags.minus(g[eax], g[ecx], 4)) && select_variant())
                append();
            {
                const Fields cursor(s.memory, g[esp] + 20, 8);
                g[esi] = f.field(0x170aea, cursor, 4);
                g[ecx] = f.field(0x170aee, cursor, 0);
            }
            g[esi] = flags.plus(g[esi], 32, 4);
            f.store(0x170af5, g[esp] + 24, g[esi]);
            g[esi] = f.read(0x170af9, g[esp] + first);
            g[eax] = f.read(0x170afd, g[esi] + 8);
            g[ecx] = flags.increment(g[ecx], 4, false);
            flags.minus(g[ecx], g[eax], 4);
            f.store(0x170b03, g[esp] + 20, g[ecx]);
        } while (flags.sf != flags.of);
        g[eax] = f.read(0x170b0d, g[esp] + again);
    }

    Word run() {
        x[3] = _mm_setzero_ps();
        g[esp] = flags.minus(g[esp], 28, 4);
        f.push(0x170936, g[ebx]);
        f.push(0x170937, g[ebp]);
        g[eax] = 1;
        f.push(0x17093d, g[esi]);
        do {
            g[esi] = f.read(0x170940, g[esp] + first);
            g[ebx] = f.read(0x170944, g[esi] + 8);
            g[ecx] = flags.logic(0, 4);
            g[eax] = flags.increment(g[eax], 4, true);
            flags.minus(g[ebx], g[ecx], 4);
            f.store(0x17094c, g[esp] + again, g[eax]);
            f.store(0x170950, g[esp] + 20, g[ecx]);
            if (!flags.zf && flags.sf == flags.of) scan();
            if (!flags.minus(f.read(0x170b11, g[edx]), 0, 4)) {
                g[ecx] = f.read(0x170b16, g[esp] + selector);
                if (flags.logic(g[ecx], 4)) {
                    f.reached(3);
                    g[eax] = flags.increment(g[eax], 4, false);
                    f.store(0x170b1f, g[esp] + selector, 0);
                }
            }
        } while (flags.logic(g[eax], 4));
        const Fields frame(s.memory, g[esp], 44);
        g[esi] = f.pop(0x170b2f, frame);
        g[ebp] = f.pop(0x170b30, frame);
        g[ebx] = f.pop(0x170b31, frame);
        return f.finish(0x170b35, 28, 24, frame);
    }
};
} // namespace halo2::native_update_common::actions
