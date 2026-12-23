#pragma once

// Refresh the unit's cached animation keys and the three movement
// variants at 115AF0. Only copied symbol operands can change namespace.
#include "physics/runtime/native_tu15_update_common.hpp"

namespace halo2::native_update_common::channels {
struct Cache {
    std::byte flags;
    std::byte reserved[0x97];
    Word previous;
    std::byte state[0x60];
    Word primary, secondary, arm[2], grip[2], base, variants[3];
};
struct Graph {
    std::byte reserved[0x74];
    Word mode, key, action;
};
static_assert(offsetof(Cache, primary) == 0xfc && offsetof(Cache, variants) == 0x118);
static_assert(offsetof(Graph, action) == 0x7c);
constexpr Word dual_mode = 0x400054b, arm_offsets = 0xb00054a, grip = 0x400060b;
enum class Activity { none, first, second };
enum Outcome : unsigned { absent, ordinary, initial, alternate, from_table, dual, single, active, inactive };

// The verifier's replay bank is unrelated to the caller's symbol lease.
// Capture the actual results, including a possible rebind between calls.
struct Symbols {
    struct Copy { Word pc, source, value; };
    std::array<Copy, 8> copies;
    unsigned recorded{}, consumed{};
    Word replay(Word pc, Word source) {
        if (consumed >= recorded || copies[consumed].pc != pc || copies[consumed].source != source)
            throw std::logic_error("TU1.5 animation symbol replay differs");
        return copies[consumed++].value;
    }
};

template<class State, class Route, class Branch, class Symbol>
struct Refresh : Calls<0x115af0, State, Route> {
    using Base = Calls<0x115af0, State, Route>;
    using Base::s;
    using Base::g;
    using Base::f;
    using Base::flags;
    using Base::call;
    Branch branch;
    Symbol symbol;
    Symbols &symbols;

    Word lookup(Word site, Word source) {
        if (f.cursor) *f.cursor = site;
        const Word result = symbol(s.memory, site, source);
        if (f.trace) {
            if (symbols.recorded == symbols.copies.size()) throw std::logic_error("Extra TU1.5 animation query");
            symbols.copies[symbols.recorded++] = {site, source, result};
        }
        return result;
    }
    void compare(Word value) { flags.minus(g[ecx], value, 4); }
    bool greater() const { return !flags.zf && flags.sf == flags.of; }
    bool less() const { return flags.sf != flags.of; }
    bool subtract(Word value) {
        g[ecx] = flags.minus(g[ecx], value, 4);
        return flags.zf;
    }
    Activity detached() {
        flags.minus(f.read(0x115b79, g[edx] + 20), moves::none, 4);
        return flags.zf ? Activity::first : Activity::none;
    }
    Activity table() {
        f.reached(from_table);
        g[edx] = f.read(0x115bcf, 0x115e10 + g[ecx], 1);
        const Word target = f.read(0x115bd6, 0x115e04 + g[edx] * 4);
        switch (branch(target, s.image)) {
        case 0x115b83: return Activity::first;
        case 0x115c68: return Activity::second;
        case 0x115c75: return Activity::none;
        default: throw std::runtime_error("Required original solver dispatch target unavailable");
        }
    }
    // Signed comparisons and destructive subtracts both feed the ABI
    // of the first graph lookup. Keep the original flags in every arm.
    Activity select() {
        using enum Activity;
        if (flags.zf) return second;
        if (less()) {
            compare(0x900000e);
            if (flags.zf) return first;
            if (less()) {
                compare(0x5000049);
                if (flags.zf) return detached();
                if (less()) {
                    if (subtract(0x400000c)) return first;
                    return subtract(0x3e) ? detached() : none;
                }
                compare(0x700005c);
                if (less()) return none;
                compare(0x700005d);
                if (!greater()) return first;
                compare(0x800001e);
                return flags.zf ? first : none;
            }
            compare(0x90006b2);
            if (flags.zf) return first;
            if (greater()) {
                if (subtract(0xa00000f)) return first;
                return subtract(5) ? second : none;
            }
            subtract(0x9000015);
            compare(11);
            return !flags.cf && !flags.zf ? none : table();
        }
        compare(0xb00005a);
        if (!greater()) {
            compare(0xb000059);
            if (!less()) return first;
            compare(0xb000018);
            if (flags.zf) return second;
            if (greater()) return subtract(0xb00001b) || subtract(0x13) ? second : none;
            compare(0xa000019);
            if (less()) return none;
            compare(0xa00001a);
            if (!greater()) return second;
            compare(0xa00002d);
            return flags.zf ? second : none;
        }
        compare(0xc00005b);
        if (greater()) return subtract(0xd000032) || subtract(3) ? second : none;
        if (flags.zf) return first;
        compare(0xc000033);
        if (less()) return none;
        compare(0xc000034);
        if (!greater()) return second;
        compare(0xc000058);
        return flags.zf ? first : none;
    }

    bool begin() {
        g[eax] = f.read(0x115af0, g[esp] + 4);
        f.object_table(0x115af4);
        g[esp] = flags.minus(g[esp], 16, 4);
        g[eax] = flags.logic(g[eax] & 0xffff, 4);
        f.push(0x115b05, g[ebp]);
        g[eax] *= 3;
        g[edx] = f.body(0x115b09, g[edx], g[eax]);
        g[ebp] = signed_word(f.read(0x115b0d, g[edx] + 0x12a, 2));
        f.push(0x115b14, g[edi]);
        g[edi] = signed_word(f.read(0x115b15, g[edx] + 0x33e, 2));
        g[edi] = flags.plus(g[edi], g[edx], 4);
        g[ebp] = flags.plus(g[ebp], g[edx], 4);
        if (flags.zf) { f.reached(absent); return false; }
        g[ecx] = f.read(0x115b26, g[edi] + offsetof(Cache, previous));
        f.push(0x115b2c, g[ebx]);
        g[ebx] = f.read(0x115b2d, g[ebp] + offsetof(Graph, mode));
        f.store(0x115b30, g[esp] + 16, g[ecx]);
        g[ecx] = f.read(0x115b34, g[ebp] + offsetof(Graph, action));
        g[eax] = flags.logic(moves::none, 4);
        compare(0xa000017);
        f.push(0x115b40, g[esi]);
        g[esi] = f.read(0x115b41, g[ebp] + offsetof(Graph, key));
        f.store(0x115b44, g[esp] + 16, g[eax]);
        switch (select()) {
        case Activity::first:
            f.reached(initial);
            g[eax] = 0xc000026;
            f.store(0x115b88, g[esp] + 16, 0xe000028);
            break;
        case Activity::second:
            f.reached(alternate);
            g[eax] = 0xb000027;
            f.store(0x115c6d, g[esp] + 16, 0xd000029);
            break;
        case Activity::none: f.reached(ordinary); break;
        }
        return true;
    }
    void primary_keys() {
        f.push(0x115c75, g[esi]);
        g[ecx] = g[esp] + 28;
        f.push(0x115c7a, g[ecx]);
        f.push(0x115c7b, g[ebp]);
        g[ecx] = g[ebx];
        call(0x115c7e, 0x1d3d80);
        g[edx] = f.read(0x115c83, g[eax]);
        f.push(0x115c85, g[esi]);
        g[eax] = g[esp] + 20;
        f.push(0x115c8a, g[eax]);
        g[eax] = f.read(0x115c8b, g[esp] + 24);
        f.push(0x115c8f, g[ebp]);
        g[ecx] = g[ebx];
        f.store(0x115c92, g[edi] + offsetof(Cache, primary), g[edx]);
        call(0x115c98, 0x1d3d80);
        g[ecx] = f.read(0x115c9d, g[eax]);
        f.push(0x115c9f, g[esi]);
        g[edx] = g[esp] + 32;
        f.push(0x115ca4, g[edx]);
        f.store(0x115ca5, g[edi] + offsetof(Cache, secondary), g[ecx]);
        f.push(0x115cab, g[ebp]);
        g[eax] = 0x400004b;
        g[ecx] = g[ebx];
        call(0x115cb3, 0x1d3d80);
        flags.minus(g[ebx], dual_mode, 4);
        g[eax] = f.read(0x115cbe, g[eax]);
        f.store(0x115cc0, g[edi] + offsetof(Cache, base), g[eax]);
        f.push(0x115cc6, g[esi]);
    }
    void dual_pose() {
        f.reached(dual);
        g[ecx] = g[esp] + 32;
        f.push(0x115ccd, g[ecx]);
        f.push(0x115cce, g[ebp]);
        g[eax] = lookup(0x115ccf, arm_offsets);
        g[ecx] = lookup(0x115cd4, g[ebx]);
        call(0x115cd6, 0x1d3d80);
        g[edx] = f.read(0x115cdb, g[eax]);
        g[ebx] = f.read(0x115cdd, g[esp] + 20);
        f.push(0x115ce1, g[ebx]);
        g[eax] = g[esp] + 28;
        f.push(0x115ce6, g[eax]);
        f.push(0x115ce7, g[ebp]);
        g[eax] = lookup(0x115ce8, arm_offsets);
        g[ecx] = lookup(0x115ced, dual_mode);
        f.store(0x115cf2, g[edi] + offsetof(Cache, arm), g[edx]);
        call(0x115cf8, 0x1d3d80);
        g[ecx] = f.read(0x115cfd, g[eax]);
        f.push(0x115cff, g[esi]);
        g[edx] = g[esp] + 24;
        f.push(0x115d04, g[edx]);
        f.store(0x115d05, g[edi] + offsetof(Cache, arm) + 4, g[ecx]);
        f.push(0x115d0b, g[ebp]);
        g[eax] = lookup(0x115d0c, grip);
        g[ecx] = lookup(0x115d11, dual_mode);
        call(0x115d16, 0x1d3d80);
        g[eax] = f.read(0x115d1b, g[eax]);
        f.push(0x115d1d, g[ebx]);
        g[ecx] = g[esp] + 20;
        f.push(0x115d22, g[ecx]);
        f.store(0x115d23, g[edi] + offsetof(Cache, grip), g[eax]);
        f.push(0x115d29, g[ebp]);
        g[eax] = lookup(0x115d2a, grip);
        g[ecx] = lookup(0x115d2f, dual_mode);
        call(0x115d34, 0x1d3d80);
        g[edx] = f.read(0x115d39, g[eax]);
        f.store(0x115d3b, g[edi] + offsetof(Cache, grip) + 4, g[edx]);
    }
    void single_pose() {
        f.reached(single);
        g[eax] = flags.logic(moves::none, 4);
        for (Word i = 0; i < 4; ++i)
            f.store(0x115d46 + i * 7, g[edi] + offsetof(Cache, arm) + i * 2, g[eax], 2);
        g[eax] = g[esp] + 32;
        f.push(0x115d66, g[eax]);
        f.push(0x115d67, g[ebp]);
        g[eax] = lookup(0x115d68, grip);
        g[ecx] = g[ebx];
        call(0x115d6f, 0x1d3d80);
        g[ecx] = f.read(0x115d74, g[eax]);
        f.push(0x115d76, g[esi]);
        g[edx] = g[esp] + 28;
        f.push(0x115d7b, g[edx]);
        f.store(0x115d7c, g[edi] + offsetof(Cache, grip), g[ecx]);
        f.push(0x115d82, g[ebp]);
        g[eax] = lookup(0x115d83, grip);
        g[ecx] = g[ebx];
        call(0x115d8a, 0x1d3d80);
        g[eax] = f.read(0x115d8f, g[eax]);
        f.store(0x115d91, g[edi] + offsetof(Cache, grip) + 4, g[eax]);
    }
    bool movement() {
        g[eax] = f.read(0x115d97, g[esp] + 36);
        call(0x115d9b, 0x116a10);
        f.store(0x115da0, g[esp] + 36, 0, 1);
        f.store(0x115da5, g[esp] + 16, 0);
        g[ebx] = g[edi] + offsetof(Cache, variants) + 2;
        do {
            g[edx] = f.read(0x115db3, g[esp] + 16);
            g[esi] = g[esp] + 28;
            g[eax] = g[ebp];
            call(0x115dbd, 0x1d4450);
            g[ecx] = f.read(0x115dc2, g[eax]);
            f.store(0x115dc4, g[ebx] - 2, g[ecx]);
            if (flags.minus(f.read(0x115dc7, g[ebx], 2), moves::none, 2))
                f.store(0x115dcd, g[esp] + 36, 1, 1);
            g[eax] = flags.increment(f.read(0x115dd2, g[esp] + 16), 4, false);
            g[ebx] = flags.plus(g[ebx], 4, 4);
            flags.minus(g[eax], 3, 4);
            f.store(0x115ddd, g[esp] + 16, g[eax]);
        } while (less());
        s.set(eax, f.read(0x115de3, g[esp] + 36, 1), 1);
        flags.logic(g[eax], 1);
        {
            const Fields saved(s.memory, g[esp], 8);
            g[esi] = f.pop(0x115de9, saved);
            g[ebx] = f.pop(0x115dea, saved);
        }
        const bool set = !flags.zf;
        f.reached(set ? active : inactive);
        const Word pc = set ? 0x115ded : 0x115df8;
        const Word old = f.read(pc, g[edi], 1);
        f.store(pc, g[edi], flags.logic(set ? old | 2 : old & 0xfd, 1), 1);
        return set;
    }
    Word run() {
        bool set = false;
        if (begin()) {
            primary_keys();
            if (flags.zf) dual_pose();
            else single_pose();
            set = movement();
        }
        const Fields saved(s.memory, g[esp], 28);
        g[edi] = f.pop(set ? 0x115df0 : 0x115dfb, saved);
        g[ebp] = f.pop(set ? 0x115df1 : 0x115dfc, saved);
        return f.finish(set ? 0x115df5 : 0x115e00, 16, 4, saved);
    }
};

template<class State, class Reference, class Route, class Branch, class Symbol>
Word refresh(State &s, Reference reference, Route route, Branch branch, Symbol symbol) {
    Symbols symbols;
    return execute<0x115af0>(s, [&](State &v) {
        reference(v, symbols);
        if (symbols.consumed != symbols.recorded) throw std::logic_error("Unconsumed TU1.5 channel symbol");
    }, [&](moves::Frame<State> &frame) {
        return Refresh<State, Route, Branch, Symbol>{{frame, route}, branch, symbol, symbols}.run();
    });
}
} // namespace halo2::native_update_common::channels
