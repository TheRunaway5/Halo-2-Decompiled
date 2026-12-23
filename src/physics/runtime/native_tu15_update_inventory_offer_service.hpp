#pragma once
#include "physics/runtime/native_tu15_frame_stores.hpp"
#include "physics/runtime/native_tu15_update_service.hpp"

namespace halo2::native_update_common::actions {

template<Word Entry, class State, class Route>
struct InventoryOfferService : Service<Entry, State, Route> {
    static_assert(Entry == 0xcf5a0);
    using Base = Service<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags; using Base::call;
    using Base::leave; using Base::pop;
    static constexpr Word success = 19, unit = 20, item = 24, previous = 28;
    static constexpr Word primary_action = 32, secondary_action = 64;
    static constexpr Word receiver = 100, candidate = 104, mode = 108;
    static Word widen(Word value) { return Word(std::int8_t(value)); }
    bool test(Word value) { return flags.logic(value, 1) != 0; }
    Word read(Word pc, Word offset, Word width = 4) { return f.read(pc, g[esp] + offset, width); }
    void write(Word pc, Word offset, Word value, Word width = 4) { f.store(pc, g[esp] + offset, value, width); }

    // The same 32-byte TU action packet is built at two different stack
    // offsets. Stop each contiguous write at a register or object update.
    template<Word Size>
    void clear(Word pc, Word offset) {
        native_frame_stores::Field fields[Size];
        for (Word i = 0; i < Size; ++i) fields[i] = {pc + 4*i, std::uint16_t(4*i), 4, 0};
        native_frame_stores::publish(f, g[esp] + offset, fields);
    }
    void command(Word pc, Word offset, Word code, bool immediate) {
        write(pc, offset, code);
        write(pc + 8, offset + 4, 1, 1);
        if (immediate) write(pc + 13, offset + 5, 1, 1);
    }
    bool finish_request() {
        test(g[eax]);
        write(0xcf7d2, receiver, g[eax], 1);
        if (flags.zf) return false;
        g[edi] = read(0xcf7dc, candidate);
        return true;
    }
    bool prepare_primary() {
        g[eax] = f.read(0xcf662, 0x4ecbd0);
        g[ecx] = f.read(0xcf667, g[eax] + 0x44);
        g[edx] = f.read(0xcf66a, g[ecx] + g[esi] + 8);
        s.set(ecx, widen(f.read(0xcf66e, g[edx] + 0x212, 1)), 2);
        g[eax] = g[ebp];
        call(0xcf678, 0xce230);
        if (!flags.minus(g[eax], none, 4)) return false;
        call(0xcf686, 0x106710);
        if (!test(g[eax])) return false;
        g[eax] = g[edi];
        call(0xcf695, 0x106710);
        if (!test(g[eax])) return false;
        flags.minus(g[ebx], 6, 2);
        write(0xcf6a6, receiver, 1, 1);
        if (!flags.zf) return true;
        g[eax] = flags.logic(0, 4);
        clear<8>(0xcf6b3, secondary_action);
        g[edi] = g[esp] + secondary_action; g[eax] = g[ebp];
        command(0xcf6d9, secondary_action, 19, false);
        call(0xcf6e6, 0xe8e50);
        return finish_request();
    }
    void replace_secondary() {
        g[ecx] = g[esp] + previous;
        f.push(0xcf72d, g[ecx]); f.push(0xcf72e, g[esi]); f.push(0xcf72f, g[ebp]);
        call(0xcf730, 0xcfc90);
        if (test(g[eax])) {
            s.set(eax, read(0xcf739, previous + 1, 1), 1);
            if (test(g[eax])) {
                f.push(0xcf741, 1); f.push(0xcf743, 1);
                g[ebx] = g[ebp];
                call(0xcf747, 0xcf9c0);
                test(g[eax]);
                s.set(ebx, read(0xcf74e, mode, 2), 2);
                if (!flags.zf) return;
            }
        }
        f.push(0xcf755, g[ebp]); g[ecx] = 19;
        call(0xcf75b, 0xe8e10);
    }
    bool prepare_secondary() {
        f.object_table(0xcf6f0);
        g[eax] = f.read(0xcf6f9, g[edx] + g[esi] + 8);
        s.set(ecx, widen(f.read(0xcf6fd, g[eax] + 0x213, 1)), 2);
        g[eax] = g[ebp];
        call(0xcf707, 0xce230);
        g[esi] = g[eax];
        if (flags.minus(g[esi], none, 4)) {
            g[eax] = g[edi]; call(0xcf715, 0x106710);
            if (test(g[eax])) { g[eax] = g[esi]; call(0xcf720, 0x106710); test(g[eax]); }
            if (flags.zf) replace_secondary();
        }
        if (flags.minus(g[ebx], 4, 2)) {
            g[edi] = read(0xcf7dc, candidate);
            return true;
        }
        g[eax] = g[ebp];
        call(0xcf768, 0xce340);
        if (flags.minus(g[eax], none, 4)) {
            g[edx] = flags.logic(0, 4);
            clear<7>(0xcf774, secondary_action);
            g[edi] = g[esp] + secondary_action; g[eax] = g[ebp];
            write(0xcf796, secondary_action + 28, g[edx]);
            command(0xcf79a, secondary_action, 9, false);
            call(0xcf7a7, 0xe8e50);
        } else if (flags.minus(g[esi], none, 4)) {
            f.push(0xcf7b3, 1); f.push(0xcf7b5, 0);
            g[ebx] = g[ebp]; call(0xcf7b9, 0xcf9c0);
            s.set(ebx, read(0xcf7be, mode, 2), 2);
        } else {
            f.push(0xcf7c5, g[ebp]); g[ecx] = 9;
            call(0xcf7cb, 0xe8e10);
        }
        return finish_request();
    }
    bool prepare() {
        s.set(ebx, read(0xcf61b, mode, 2), 2);
        flags.minus(g[ebx], 2, 2);
        write(0xcf624, receiver, 1, 1);
        if (flags.zf) {
            f.push(0xcf62b, g[ebp]); call(0xcf62c, 0xcf4d0);
            g[esi] = flags.logic(0, 4);
            return true;
        }
        const Word kind = g[ebx] & 0xffff;
        if (kind == 3 || kind == 4) {
            flags.minus(kind, kind, 2);
            if (!prepare_secondary()) return false;
        } else if (kind >= 5 && kind <= 7) {
            flags.minus(kind, kind, 2);
            if (!prepare_primary()) return false;
        }
        const Word selected = g[ebx] & 0xffff;
        if (selected >= 5 && selected <= 7) {
            flags.minus(selected, selected, 2);
            g[esi] = 1;
        } else g[esi] = flags.logic(0, 4);
        return true;
    }

    void set_primary() {
        g[edi] = read(0xcf876, unit);
        s.set(ecx, widen(f.read(0xcf87a, g[edi] + 0x212, 1)), 2);
        f.push(0xcf882, 0); f.push(0xcf884, g[ecx]); f.push(0xcf885, none); f.push(0xcf887, g[ebp]);
        call(0xcf888, 0xd0390);
        flags.minus(g[esi], 1, 2);
        f.store(0xcf891, g[edi] + 0x216, g[eax], 1);
        if (!flags.zf) return;
        s.set(edx, widen(g[eax]), 2);
        if (flags.minus(g[edx] & 0xffff, g[ebx] & 0xffff, 2)) return;
        g[eax] = flags.logic(0, 4);
        clear<8>(0xcf8ac, primary_action);
        command(0xcf8cc, primary_action, 8, true);
        g[edi] = g[esp] + primary_action; g[eax] = g[ebp];
        call(0xcf956, 0xe8e50);
    }
    void set_secondary() {
        g[eax] = read(0xcf912, unit);
        g[ecx] = flags.logic(0, 4);
        clear<7>(0xcf918, secondary_action);
        f.store(0xcf934, g[eax] + 0x217, g[ebx], 1);
        write(0xcf93a, secondary_action + 28, g[ecx]);
        command(0xcf93e, secondary_action, 18, true);
        g[edi] = g[esp] + secondary_action; g[eax] = g[ebp];
        call(0xcf956, 0xe8e50);
    }
    template<class Branch>
    void select(Branch branch) {
        s.set(esi, read(0xcf867, mode, 2), 2);
        g[eax] = signed_word(g[esi]);
        switch (branch(f.read(0xcf86f, 0xcf99c + 4*g[eax]), s.image)) {
        case 0xcf876: set_primary(); break;
        case 0xcf8e4:
            g[ecx] = read(0xcf8e4, unit);
            f.store(0xcf8e8, g[ecx] + 0x216, g[ebx], 1);
            f.push(0xcf8ee, g[ebp]); g[ecx] = 8;
            call(0xcf8f4, 0xe8e10);
            break;
        case 0xcf8fb:
            g[edx] = read(0xcf8fb, unit);
            f.push(0xcf8ff, g[ebp]); g[ecx] = 18;
            f.store(0xcf905, g[edx] + 0x217, g[ebx], 1);
            call(0xcf90b, 0xe8e10);
            break;
        case 0xcf912: set_secondary(); break;
        default: throw std::runtime_error("Required original solver dispatch target unavailable");
        }
        g[edx] = read(0xcf95b, unit);
        g[eax] = f.read(0xcf95f, g[edx] + 0x13c);
        if (flags.minus(g[eax], none, 4)) call(0xcf96a, 0x154c20);
        if (flags.minus(g[esi], 1, 2) && flags.minus(g[esi], 7, 2)) {
            g[eax] = read(0xcf97b, item);
            g[edx] = f.read(0xcf97f, g[eax]);
            g[ecx] = g[ebp];
            call(0xcf983, 0xb2c60);
        }
        write(0xcf988, success, 1, 1);
    }

    bool accept() {
        s.set(eax, read(0xcf7fb, receiver, 1), 1);
        if (!test(g[eax])) return false;
        g[eax] = g[esp] + receiver;
        f.push(0xcf80b, g[eax]); f.push(0xcf80c, g[edi]); f.push(0xcf80d, g[ebp]);
        call(0xcf80e, 0xcfc90);
        if (!test(g[eax])) return false;
        g[ecx] = signed_word(g[esi]);
        s.set(eax, read(0xcf81e, receiver + g[ecx], 1), 1);
        if (!test(g[eax])) return false;
        g[eax] = g[ebp]; call(0xcf82c, 0xcfb00);
        g[ebx] = g[eax];
        flags.minus(g[ebx], none, 2);
        write(0xcf837, receiver, g[ebx]);
        if (flags.zf) return false;
        g[edx] = read(0xcf841, item);
        if (flags.minus(f.read(0xcf845, g[edx] + 20), none, 4)) {
            g[ebx] = read(0xcf84b, candidate);
            call(0xcf84f, 0xbbac0);
            g[ebx] = read(0xcf854, receiver);
        }
        g[ecx] = read(0xcf858, candidate);
        f.push(0xcf85c, g[ebp]);
        g[eax] = flags.logic(none, 4);
        g[edx] = g[ebx];
        call(0xcf862, 0xd0f60);
        return true;
    }
    bool available() {
        g[ecx] = flags.right(f.read(0xcf5d6, g[edx] + 4), 7, 4, false);
        s.set(ecx, flags.logic(g[ecx] & 1, 1), 1);
        write(0xcf5df, item, g[edx]); write(0xcf5e3, unit, g[eax]);
        write(0xcf5e7, success, 0, 1); write(0xcf5ec, receiver, g[ecx], 1);
        if (!flags.zf) return false;
        s.set(edx, f.read(0xcf5f6, g[edx] + 0x12c, 1), 1);
        s.set(edx, flags.logic(g[edx] & 1, 1), 1);
        write(0xcf5ff, receiver, g[edx], 1);
        if (!flags.zf) return false;
        f.push(0xcf609, none); f.push(0xcf60b, g[ebp]);
        g[edx] = g[edi];
        call(0xcf60e, 0xcfb80);
        return test(g[eax]);
    }
    template<class Branch>
    Word run(Branch branch) {
        g[esp] = flags.minus(g[esp], 80, 4);
        g[eax] = f.read(0xcf5a3, 0x4ecbd0);
        g[ecx] = f.read(0xcf5a8, g[eax] + 0x44);
        f.push(0xcf5ab, g[ebx]); f.push(0xcf5ac, g[ebp]);
        g[ebp] = read(0xcf5ad, 92);
        f.push(0xcf5b1, g[esi]); f.push(0xcf5b2, g[edi]);
        g[edi] = read(0xcf5b3, candidate);
        g[eax] = flags.logic(g[edi] & 0xffff, 4);
        g[edx] = g[eax]*3;
        g[edx] = f.body(0xcf5c1, g[ecx], g[edx]);
        g[eax] = flags.logic(g[ebp] & 0xffff, 4);
        g[esi] = flags.shift(g[eax]*3, 2, 4);
        g[eax] = f.read(0xcf5d2, g[ecx] + g[esi] + 8);
        if (available() && prepare() && accept()) select(branch);
        s.set(eax, read(0xcf98d, success, 1), 1);
        g[edi] = pop(0xcf991); g[esi] = pop(0xcf992);
        g[ebp] = pop(0xcf993); g[ebx] = pop(0xcf994);
        g[esp] = flags.plus(g[esp], 80, 4);
        return leave(0xcf998, 12);
    }
};

template<class State, class Reference, class Route, class Branch>
Word accept_inventory_offer(State &s, Reference reference, Route route, Branch branch) {
    return execute<0xcf5a0>(s, reference, [&](moves::Frame<State> &frame) {
        return InventoryOfferService<0xcf5a0, State, Route>{{{frame, route}}}.run(branch);
    });
}
} // namespace halo2::native_update_common::actions
