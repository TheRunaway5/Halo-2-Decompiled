#pragma once

#include "physics/runtime/native_tu15_observed_contact_frame.hpp"
#include <type_traits>

namespace halo2::native_update_queries {
using namespace native_tu15_contact;


// These four TU1.5 providers use absolute instruction and return sites.
// Keep the register state visible even on a rejected memory access or call.
template<class State> struct Update : Frame<State, 0> {
    using Base = Frame<State, 0>;
    using Base::s;
    using Base::gp;
    using Base::flags;
    using Base::at;
    using Base::read;
    using Base::store;
    using Base::push;
    using Base::pop;
    using Base::finish;
    using Base::indirect;

    void invalidate_slot() {
        at(0x1e27f0); gp[0] = gp[1];
        store(0x1e27f2, gp[0] + 0x7c, 2, 0xffff);
        finish(0x1e27f8, 0);
    }

    // The high three bytes of EAX still carry the object pointer on exit.
    void unit_slot() {
        gp[1] = read(0xc1600, 0x4ecbd0);
        gp[2] = read(0xc1606, gp[1] + 0x44);
        at(0xc1609); gp[0] = flags.logic(gp[0] & 0xffff, 4);
        at(0xc160e); gp[0] *= 3;
        gp[0] = read(0xc1611, gp[2] + gp[0] * 4 + 8);
        at(0xc1615); gp[1] = flags.logic(0, 4);
        flags.minus(read(0xc1617, gp[0] + 0x112, 2), ~0u, 2);
        at(0xc161f); s.set(1, !flags.zf, 1, 0);
        at(0xc1622); s.set(0, gp[1], 1, 0);
        finish(0xc1624, 0);
    }

    template<Word Site, Word Result> void type_result() {
        at(Site); gp[0] = Result;
        finish(Site + 5, 0);
    }

    void zero_result() {
        at(0xa3850); gp[0] = flags.logic(0, 4);
        finish(0xa3852, 0);
    }

    void valid_pair() {
        flags.minus(read(0xb8760, gp[0]), ~0u, 4);
        at(0xb8763);
        if (!flags.zf) {
            flags.minus(read(0xb8765, gp[0] + 6, 2), ~0u, 2);
            at(0xb876a);
            if (!flags.zf) {
                at(0xb876c); gp[0] = 1;
                return finish(0xb8771, 0);
            }
        }
        at(0xb8772); gp[0] = flags.logic(0, 4);
        finish(0xb8774, 0);
    }

    void root_link() {
        at(0x186c10); gp[0] = gp[1];
        gp[1] = read(0x186c12, gp[0] + 0xc);
        at(0x186c15); flags.logic(gp[1], 4);
        at(0x186c17);
        if (!flags.zf) {
            at(0x186c19);
            do {
                at(0x186c20); gp[0] = gp[1];
                gp[1] = read(0x186c22, gp[0] + 0xc);
                at(0x186c25); flags.logic(gp[1], 4);
                at(0x186c27);
            } while (!flags.zf);
        }
        finish(0x186c29, 0);
    }

    void init_link() {
        at(0x2e8fc0); gp[0] = gp[1];
        gp[1] = read(0x2e8fc2, gp[4] + 4);
        store(0x2e8fc6, gp[0] + 6, 2, 1);
        store(0x2e8fcc, gp[0] + 8, 4, 0);
        store(0x2e8fd3, gp[0] + 0xc, 4, gp[1]);
        store(0x2e8fd6, gp[0], 4, 0x4613a0);
        finish(0x2e8fdc, 4);
    }

    void next_index() {
        gp[0] = read(0x306200, gp[4] + 4);
        gp[2] = read(0x306204, gp[1] + 0x10);
        at(0x306207); gp[0] = flags.increment(gp[0], 4, false);
        at(0x306208); flags.minus(gp[0], gp[2], 4);
        at(0x30620a);
        if (flags.sf == flags.of) {
            at(0x30620c); gp[0] = flags.logic(~0u, 4);
        }
        finish(0x30620f, 4);
    }

    void table_word() {
        gp[0] = read(0x306220, gp[1] + 0xc);
        gp[1] = read(0x306223, gp[4] + 4);
        gp[0] = read(0x306227, gp[0] + gp[1] * 8);
        finish(0x30622a, 8);
    }

    // The child receives a 16-byte aligned temporary object. Both the
    // unaligned incoming stack and its saved EBP are observable.
    template <class Construct, class Typed = std::nullptr_t>
    void invoke_aligned(Construct &construct, Typed typed = nullptr) {
        // An intercepted store can change every later input. Keep all
        // subsequent reads physical from the first declined write.
        auto pending = [&](Word pc, Word value) {
            if constexpr (!std::is_same_v<Typed, std::nullptr_t>) {
                if (typed->put(s, pc, gp[4] - 4, value)) {
                    gp[4] -= 4;
                    return;
                }
            }
            push(pc, value);
        };
        auto argument = [&]<unsigned Offset>(Word pc, std::integral_constant<unsigned, Offset>) {
            if constexpr (!std::is_same_v<Typed, std::nullptr_t>) {
                if (typed->valid) {
                    typed->cursor = pc;
                    return typed->template input<Offset>();
                }
            }
            return read(pc, gp[5] + Offset);
        };
        pending(0x2e9640, gp[5]);
        at(0x2e9641);
        gp[5] = gp[4];
        at(0x2e9643);
        gp[4] = flags.logic(gp[4] & ~15u, 4);
        at(0x2e9646);
        gp[4] = flags.minus(gp[4], 0x40, 4);
        gp[0] = argument(0x2e9649, std::integral_constant<unsigned, 0x14>{});
        gp[2] = argument(0x2e964c, std::integral_constant<unsigned, 0x10>{});
        pending(0x2e964f, gp[0]);
        gp[0] = argument(0x2e9650, std::integral_constant<unsigned, 0xc>{});
        pending(0x2e9653, gp[2]);
        gp[2] = argument(0x2e9654, std::integral_constant<unsigned, 8>{});
        pending(0x2e9657, gp[0]);
        gp[0] = read(0x2e9658, gp[1] + 0x10);
        if constexpr (!std::is_same_v<Typed, std::nullptr_t>)
            typed->code = gp[0];
        pending(0x2e965b, gp[2]);
        pending(0x2e965c, gp[0]);
        at(0x2e965d);
        gp[1] = gp[4] + 0x14;
        pending(0x2e9661, 0x2e9666);
        construct(s);
        at(0x2e9666);
        gp[4] = gp[5];
        pop(0x2e9668, 5);
        finish(0x2e9669, 16);
    }

    template<class Dispatch> void dispatch_record(Dispatch &dispatch) {
        at(0x305b60); gp[4] = flags.minus(gp[4], 16, 4);
        gp[0] = read(0x305b63, gp[4] + 0x18);
        gp[2] = read(0x305b67, gp[0] + 8);
        store(0x305b6a, gp[4] + 8, 4, gp[2]);
        gp[2] = read(0x305b6e, gp[1] + 0xc);
        store(0x305b71, gp[4] + 0xc, 4, gp[0]);
        gp[0] = read(0x305b75, gp[0] + 4);
        store(0x305b78, gp[4], 4, gp[2]);
        at(0x305b7b); gp[1] = gp[2];
        gp[2] = read(0x305b7d, gp[4] + 0x1c);
        push(0x305b81, gp[2]);
        at(0x305b82); gp[2] = gp[4] + 4;
        push(0x305b86, gp[2]);
        gp[2] = read(0x305b87, gp[4] + 0x1c);
        store(0x305b8b, gp[4] + 0xc, 4, gp[0]);
        gp[0] = read(0x305b8f, gp[1]);
        push(0x305b91, gp[2]);
        indirect(0x305b92, 0x305b95, gp[0] + 0x24, dispatch);
        at(0x305b95); gp[4] = flags.plus(gp[4], 16, 4);
        finish(0x305b98, 12);
    }

    // Detach references first. The callback can replace either of the two
    // pointers, so fetch the secondary registration only after it returns.
    template<class Remove, class Unregister> void detach(Remove &remove, Unregister &unregister) {
        push(0x315cb0, gp[6]);
        at(0x315cb1); gp[6] = gp[1];
        gp[1] = read(0x315cb3, gp[6] + 8);
        at(0x315cb6); flags.logic(gp[1], 4);
        at(0x315cb8);
        if (!flags.zf) {
            push(0x315cba, gp[6]);
            push(0x315cbb, 0x315cc0);
            remove(s);
            gp[0] = read(0x315cc0, gp[6] + 0x44);
            s.set(1, read(0x315cc3, gp[0] + 0x29, 1), 1, 0);
            at(0x315cc6); flags.logic(gp[1] & 0xff, 1);
            at(0x315cc8);
            if (flags.zf) {
                flags.minus(read(0x315cca, gp[0] + 0x24), ~0u, 4);
                at(0x315cce);
                if (!flags.zf) {
                    gp[1] = read(0x315cd0, gp[6] + 8);
                    push(0x315cd3, gp[0]);
                    push(0x315cd4, 0x315cd9);
                    unregister(s);
                }
            }
        }
        pop(0x315cd9, 6);
        finish(0x315cda, 0);
    }

    // The original repeats the search from slot zero. Duplicates, observed
    // reads and mutations by the release call preclude using the outer index.
    void find_member() {
        gp[2] = read(0x3165fb, gp[6] + 0x10c);
        at(0x316601); gp[0] = flags.logic(0, 4);
        at(0x316603); flags.logic(gp[2], 4);
        at(0x316605);
        if (!flags.zf && flags.sf == flags.of) {
            gp[1] = read(0x316607, gp[6] + 0x108);
            at(0x31660d);
            do {
                flags.minus(read(0x316610, gp[1]), gp[7], 4);
                at(0x316612);
                if (flags.zf) {
                    at(0x31665a); gp[2] = gp[0];
                    return at(0x31665c);
                }
                at(0x316614); gp[0] = flags.increment(gp[0], 4, false);
                at(0x316615); gp[1] = flags.plus(gp[1], 4, 4);
                at(0x316618); flags.minus(gp[0], gp[2], 4);
                at(0x31661a);
            } while (flags.sf != flags.of);
        }
        at(0x31661c); gp[2] = flags.logic(~0u, 4);
    }

    template<class Retain, class Dispatch> void release_member(Retain &retain, Dispatch &dispatch) {
        gp[0] = read(0x31661f, gp[6] + 0x10c);
        at(0x316625); gp[0] = flags.increment(gp[0], 4, true);
        store(0x316626, gp[6] + 0x10c, 4, gp[0]);
        at(0x31662c); gp[1] = gp[0];
        gp[0] = read(0x31662e, gp[6] + 0x108);
        gp[1] = read(0x316634, gp[0] + gp[1] * 4);
        store(0x316637, gp[0] + gp[2] * 4, 4, gp[1]);
        const auto count = read(0x31663a, gp[7] + 6, 2);
        w(s.memory, s.observe, 0x31663a, gp[7] + 6, 2, flags.increment(count, 2, true));
        flags.minus(read(0x31663e, gp[7] + 6, 2), 0, 2);
        at(0x316643);
        if (!flags.zf) return;
        push(0x316645, gp[7]);
        push(0x316646, 0x31664b);
        retain(s);
        at(0x31664b); gp[4] = flags.plus(gp[4], 4, 4);
        at(0x31664e); flags.logic(gp[0] & 0xff, 1);
        at(0x316650);
        if (!flags.zf) {
            store(0x316652, gp[7] + 6, 2, 1);
            return at(0x316658);
        }
        gp[2] = read(0x31665e, gp[7]);
        push(0x316660, 1);
        at(0x316662); gp[1] = gp[7];
        indirect(0x316664, 0x316666, gp[2], dispatch);
    }

    template<class Retain, class Dispatch> void remove_member(Retain &retain, Dispatch &dispatch) {
        push(0x3165d0, gp[3]);
        push(0x3165d1, gp[6]);
        at(0x3165d2); gp[6] = gp[1];
        gp[0] = read(0x3165d4, gp[6] + 0x10c);
        at(0x3165da); gp[3] = flags.logic(0, 4);
        at(0x3165dc); flags.logic(gp[0], 4);
        at(0x3165de);
        if (!flags.zf && flags.sf == flags.of) {
            push(0x3165e4, gp[7]);
            gp[7] = read(0x3165e5, gp[4] + 0x10);
            at(0x3165e9);
            do {
                gp[0] = read(0x3165f0, gp[6] + 0x108);
                flags.minus(read(0x3165f6, gp[0] + gp[3] * 4), gp[7], 4);
                at(0x3165f9);
                if (flags.zf) {
                    find_member();
                    release_member(retain, dispatch);
                }
                gp[0] = read(0x316666, gp[6] + 0x10c);
                at(0x31666c); gp[3] = flags.increment(gp[3], 4, false);
                at(0x31666d); flags.minus(gp[3], gp[0], 4);
                at(0x31666f);
            } while (flags.sf != flags.of);
            pop(0x316675, 7);
        }
        pop(0x316676, 6);
        pop(0x316677, 3);
        finish(0x316678, 4);
    }
};
} // namespace halo2::native_update_queries
