#pragma once

#include "physics/runtime/native_crt_stack_store.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"
#include "physics/runtime/native_tu15_raw_x87_scope.hpp"

#include <stdexcept>

namespace halo2::native_bsp_polygon_clip {

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
using namespace native_object_tick_detail::boundary;
using native_object_tick_detail::sx16;

// A single signed half-plane clips a cyclic 2D polygon. The observed frame
// retains in-place input, generated-vertex flags, the clip state and emitted
// vertex count, including the original return when capacity is exhausted.
template<bool Literal, class State, class StackProbe>
class Clip final {
    using Word = std::uint32_t;
    using Boundary = Port<State, true, Literal>;
    Boundary p;
    State &s;
    StackProbe &probe;
    typename Boundary::GeneralRegisters &g = p.gp;
    typename Boundary::Flags &flags = p.flags;
    static constexpr Word side = 0xcu, prior_side = 0xdu;
    static constexpr Word any_inside = 0xeu, any_outside = 0xfu;
    static constexpr Word vertex_mask = 0x10u, index = 0x14u;
    static constexpr Word input_bytes = 0x18u, prior = 0x1cu, scratch = 0x20u;
    static constexpr Word input_count = 8u, input = 0xcu, plane = 0x10u, capacity = 0x14u;
    static constexpr Word mask_output = 0x18u, crossing_output = 0x1cu, tolerance = 0x20u;

    void at(Word pc) { p.at(pc); }
    Word read(Word pc, Word address, unsigned size = 4u) { return p.read(pc, address, size); }
    Word local(Word pc, Word offset, unsigned size = 4u) { return read(pc, g[esp] + offset, size); }
    Word argument(Word pc, Word offset, unsigned size = 4u) { return read(pc, g[ebp] + offset, size); }
    void set(Word pc, Register r, Word value) { at(pc); g[r] = value; }
    void load(Word pc, Register r, Word address, unsigned size = 4u) { s.set(r, read(pc, address, size), size); }
    void save(Word pc, Word offset, Word value, unsigned size = 4u) { p.store(pc, g[esp] + offset, size, value); }
    void compare(Word pc, Word lhs, Word rhs, unsigned size = 4u) { at(pc); flags.minus(lhs, rhs, size); }
    void test(Word pc, Word value, unsigned size = 4u) { at(pc); flags.logic(value, size); }
    void logic(Word pc, Register r, Word value) { at(pc); g[r] = flags.logic(value, 4u); }
    void shift(Word pc, Register r, Word n) { at(pc); g[r] = flags.shift(g[r], n, 4u); }
    void shift_right(Word pc, Register r, Word n) { at(pc); g[r] = flags.right(g[r], n, 4u, false); }
    void increment(Word pc, Register r, bool down = false) { at(pc); g[r] = flags.increment(g[r], 4u, down); }
    void push(Word pc, Word value) { at(pc); native_crt_stack::push(s, pc, value); }
    bool less() const { return flags.sf != flags.of; }
    bool below_equal() const { return flags.cf || flags.zf; }
    static Word low_word(Word value) { return value & 0xffffu; }
    static __m128 scalar(Word bits) {
        return _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<std::int32_t>(bits)));
    }
    __m128 sample(Word pc, Word address) { return scalar(read(pc, address)); }
    void sample(Word pc, unsigned lane, Word address) { s.xmm[lane] = sample(pc, address); }
    void copy_lane(Word pc, unsigned a, unsigned b) { at(pc); s.xmm[a] = s.xmm[b]; }
    void multiply(Word pc, unsigned a, unsigned b) { at(pc); s.xmm[a] = _mm_mul_ss(s.xmm[a], s.xmm[b]); }
    void multiply_at(Word pc, unsigned a, Word address) { s.xmm[a] = _mm_mul_ss(s.xmm[a], sample(pc, address)); }
    void add(Word pc, unsigned a, unsigned b) { at(pc); s.xmm[a] = _mm_add_ss(s.xmm[a], s.xmm[b]); }
    void add_at(Word pc, unsigned a, Word address) { s.xmm[a] = _mm_add_ss(s.xmm[a], sample(pc, address)); }
    void subtract(Word pc, unsigned a, unsigned b) { at(pc); s.xmm[a] = _mm_sub_ss(s.xmm[a], s.xmm[b]); }
    void subtract_at(Word pc, unsigned a, Word address) { s.xmm[a] = _mm_sub_ss(s.xmm[a], sample(pc, address)); }
    void compare_scalar(Word pc, unsigned a, unsigned b, bool unordered = false) {
        at(pc); flags.scalar_compare(s.xmm[a], s.xmm[b], unordered);
    }
    void spill(Word pc, Word address, unsigned lane) {
        p.store(pc, address, 4u, static_cast<Word>(_mm_cvtsi128_si32(_mm_castps_si128(s.xmm[lane]))));
    }

    // An architectural REP instruction polls after each completed element,
    // including the last one. A write rejection leaves the current element's
    // input, output and remaining count at their pre-store values. Observers
    // for a committed store see the retired register values.
    void copy_cells(Word pc, unsigned width) {
        at(pc);
        while (g[ecx]) {
            const auto source = g[esi], destination = g[edi], remaining = g[ecx];
            const auto delta = (s.other_flags & 0x400u) ? 0u - width : width;
            const auto value = physics_step_detail::r(s.memory, source, width);
            const auto retire = [&] {
                g[esi] = source + delta;
                g[edi] = destination + delta;
                g[ecx] = remaining - 1u;
            };
            if (s.observe) {
                const SourcePhysicsContactRecordObserver commit = [&](const auto &event) {
                    retire();
                    s.observe(event);
                };
                physics_step_detail::w(s.memory, commit, pc, destination, width, value);
            } else {
                physics_step_detail::w(s.memory, s.observe, pc, destination, width, value);
                retire();
            }
            if (s.services.instruction) s.services.instruction(pc);
        }
    }

    void begin() {
        push(0x2439e0u, g[ebp]);
        set(0x2439e1u, ebp, g[esp]);
        logic(0x2439e3u, esp, g[esp] & ~7u);
        set(0x2439e6u, eax, 0x1014u);
        push(0x2439ebu, 0x2439f0u);
        probe(s, 0x32a660u, 0x2439ebu);
        load(0x2439f0u, eax, g[ebp] + crossing_output);
        push(0x2439f3u, g[ebx]);
        logic(0x2439f4u, ebx, 0u);
        compare(0x2439f6u, g[eax], g[ebx]);
        push(0x2439f8u, g[esi]);
        push(0x2439f9u, g[edi]);
        save(0x2439fau, any_inside, g[ebx], 1u);
        save(0x2439feu, any_outside, g[ebx], 1u);
        save(0x243a02u, vertex_mask, g[ebx]);
        at(0x243a06u);
        if (!flags.zf) p.store(0x243a08u, g[eax], 1u, g[ebx]);
    }

    void capture_in_place_input() {
        load(0x243a0au, esi, g[ebp] + input);
        compare(0x243a0du, g[esi], g[edx]);
        at(0x243a0fu);
        if (!flags.zf) return;
        g[ecx] = sx16(argument(0x243a11u, input_count, 2u));
        shift(0x243a15u, ecx, 3u);
        set(0x243a18u, eax, g[ecx]);
        shift_right(0x243a1au, ecx, 2u);
        set(0x243a1du, edi, g[esp] + scratch);
        copy_cells(0x243a21u, 4u);
        set(0x243a23u, ecx, g[eax]);
        logic(0x243a25u, ecx, g[ecx] & 3u);
        copy_cells(0x243a28u, 1u);
        set(0x243a2au, ecx, g[esp] + scratch);
        p.store(0x243a2eu, g[ebp] + input, 4u, g[ecx]);
        set(0x243a31u, esi, g[ecx]);
    }

    bool begin_edge_walk() {
        load(0x243a33u, ecx, g[ebp] + input_count);
        at(0x243a36u); s.xmm[2] = _mm_setzero_ps();
        set(0x243a39u, edi, sx16(g[ecx]));
        shift(0x243a3cu, edi, 3u);
        sample(0x243a3fu, 0u, g[edi] + g[esi] - 4u);
        sample(0x243a45u, 1u, g[edi] + g[esi] - 8u);
        set(0x243a4bu, eax, g[edi] + g[esi] - 8u);
        load(0x243a4fu, esi, g[ebp] + plane);
        multiply_at(0x243a52u, 0u, g[esi] + 4u);
        multiply_at(0x243a57u, 1u, g[esi]);
        add(0x243a5bu, 0u, 1u);
        subtract_at(0x243a5fu, 0u, g[esi] + 8u);
        compare_scalar(0x243a64u, 0u, 2u);
        save(0x243a67u, input_bytes, g[edi]);
        save(0x243a6bu, prior, g[eax]);
        save(0x243a6fu, prior_side, 1u, 1u);
        at(0x243a74u);
        if (flags.cf) save(0x243a76u, prior_side, 0u, 1u);
        test(0x243a7bu, low_word(g[ecx]), 2u);
        save(0x243a7eu, index, 0u);
        at(0x243a86u);
        if (flags.zf || less()) return false;
        sample(0x243a8cu, 4u, g[ebp] + tolerance);
        sample(0x243a91u, 5u, 0x46a0d0u);
        at(0x243a99u);
        return true;
    }

    bool classify_vertex() {
        g[eax] = sx16(local(0x243aa0u, index, 2u));
        load(0x243aa5u, ecx, g[ebp] + input);
        sample(0x243aa8u, 0u, g[ecx] + g[eax] * 8u + 4u);
        multiply_at(0x243aaeu, 0u, g[esi] + 4u);
        sample(0x243ab3u, 1u, g[esi]);
        multiply_at(0x243ab7u, 1u, g[ecx] + g[eax] * 8u);
        set(0x243abcu, edi, g[ecx] + g[eax] * 8u);
        add(0x243abfu, 0u, 1u);
        subtract_at(0x243ac3u, 0u, g[esi] + 8u);
        compare_scalar(0x243ac8u, 0u, 2u);
        save(0x243acbu, side, 1u, 1u);
        at(0x243ad0u);
        if (flags.cf) save(0x243ad2u, side, 0u, 1u);
        compare_scalar(0x243ad7u, 0u, 4u);
        at(0x243adau);
        if (!below_equal()) {
            save(0x243adcu, any_inside, 1u, 1u);
            at(0x243ae1u);
        } else {
            copy_lane(0x243ae3u, 1u, 2u);
            subtract(0x243ae6u, 1u, 4u);
            compare_scalar(0x243aeau, 1u, 0u);
            at(0x243aedu);
            if (!below_equal()) save(0x243aefu, any_outside, 1u, 1u);
        }
        load(0x243af4u, eax, g[esp] + side, 1u);
        flags.minus(low_byte(g[eax]), local(0x243af8u, prior_side, 1u), 1u);
        at(0x243afcu);
        return !flags.zf;
    }

    void crossing_fraction() {
        load(0x243b16u, eax, g[esp] + prior);
        sample(0x243b1au, 0u, g[eax] + 4u);
        load(0x243b1fu, ecx, g[ebp] + plane);
        sample(0x243b22u, 3u, g[eax]);
        subtract_at(0x243b26u, 0u, g[edi] + 4u);
        subtract_at(0x243b2bu, 3u, g[edi]);
        sample(0x243b2fu, 1u, g[ecx]);
        copy_lane(0x243b33u, 6u, 0u);
        multiply_at(0x243b36u, 6u, g[ecx] + 4u);
        multiply(0x243b3bu, 1u, 3u);
        add(0x243b3fu, 1u, 6u);
        compare_scalar(0x243b43u, 1u, 2u, true);
        at(0x243b46u); s.set(eax, flags.bits() | 2u, 1u, 8u);
        test(0x243b47u, (g[eax] >> 8u) & 0x44u, 1u);
        at(0x243b4au);
        if (flags.pf) {
            sample(0x243b4cu, 6u, g[edi] + 4u);
            multiply_at(0x243b51u, 6u, g[ecx] + 4u);
            sample(0x243b56u, 7u, g[ecx]);
            multiply_at(0x243b5au, 7u, g[edi]);
            add(0x243b5eu, 6u, 7u);
            subtract_at(0x243b62u, 6u, g[ecx] + 8u);
            at(0x243b67u); s.xmm[6] = _mm_div_ss(s.xmm[6], s.xmm[1]);
            copy_lane(0x243b6bu, 1u, 2u);
            subtract(0x243b6eu, 1u, 6u);
            compare_scalar(0x243b72u, 2u, 1u);
            at(0x243b75u);
            if (below_equal()) {
                compare_scalar(0x243b7cu, 1u, 5u);
                at(0x243b7fu);
                if (!below_equal()) copy_lane(0x243b81u, 1u, 5u);
                return;
            }
        }
        copy_lane(0x243b77u, 1u, 2u);
        at(0x243b7au);
    }

    struct AxisSites { Word load, subtract, abs, bound, compare, pop, branch; };
    bool separated(const AxisSites &pc, Word a, Word b) {
        {
            native_raw_x87_detail::Scope fp{s};
            const auto operand = [&](Word site, Word address) {
                Word value;
                fp.io([&] { value = read(site, address); });
                return value;
            };
            const auto first = operand(pc.load, a);
            fp.require_capacity(2);
            asm volatile("flds %0"::"m"(first):"memory","st");
            const auto second = operand(pc.subtract, b);
            asm volatile("fsubs %0"::"m"(second):"memory","st");
            fp.io([&] { at(pc.abs); });
            asm volatile("fabs":::"memory","st");
            const auto bound = operand(pc.bound, g[ebp] + tolerance);
            asm volatile("flds %0"::"m"(bound):"memory","st");
            fp.io([&] { at(pc.compare); });
            unsigned char carry, zero, parity;
            asm volatile("fcomip %%st(1),%%st;setb %0;sete %1;setp %2"
                :"=qm"(carry),"=qm"(zero),"=qm"(parity)::"memory","cc","st");
            flags.load(unsigned(carry) | (unsigned(zero) << 6u) | (unsigned(parity) << 2u));
            fp.io([&] { at(pc.pop); });
            asm volatile("fstp %%st(0)":::"memory","st");
        }
        at(pc.branch);
        return below_equal();
    }

    struct DuplicateSites {
        Word index, drop;
        AxisSites with_first_x, with_first_y, with_last_x, with_last_y;
    };
    void drop_duplicate(const DuplicateSites &pc) {
        set(pc.index, eax, sx16(g[ebx]));
        const auto latest = g[edx] + g[eax] * 8u - 8u;
        if (!separated(pc.with_first_x, latest, g[edx]) &&
            !separated(pc.with_first_y, latest + 4u, g[edx] + 4u)) {
            increment(pc.drop, ebx, true);
            return;
        }
        if (!separated(pc.with_last_x, latest, latest - 8u) &&
            !separated(pc.with_last_y, latest + 4u, latest - 4u))
            increment(pc.drop, ebx, true);
    }

    bool emit_crossing() {
        flags.minus(low_word(g[ebx]), argument(0x243b02u, capacity, 2u), 2u);
        at(0x243b06u);
        if (flags.zf) return false;
        load(0x243b0cu, eax, g[ebp] + crossing_output);
        test(0x243b0fu, g[eax]);
        at(0x243b11u);
        if (!flags.zf) p.store(0x243b13u, g[eax], 1u, 1u);
        crossing_fraction();
        load(0x243b84u, esi, g[esp] + vertex_mask);
        set(0x243b88u, ecx, sx16(g[ebx]));
        set(0x243b8bu, eax, 1u);
        shift(0x243b90u, eax, low_byte(g[ecx]));
        copy_lane(0x243b92u, 6u, 1u);
        multiply(0x243b95u, 6u, 3u);
        add_at(0x243b99u, 6u, g[edi]);
        spill(0x243b9du, g[edx] + g[ecx] * 8u, 6u);
        multiply(0x243ba2u, 0u, 1u);
        add_at(0x243ba6u, 0u, g[edi] + 4u);
        logic(0x243babu, esi, g[esi] | g[eax]);
        increment(0x243badu, ebx);
        compare(0x243baeu, low_word(g[ebx]), 1u, 2u);
        spill(0x243bb2u, g[edx] + g[ecx] * 8u + 4u, 0u);
        save(0x243bb8u, vertex_mask, g[esi]);
        at(0x243bbcu);
        if (!flags.zf) drop_duplicate({0x243bbeu, 0x243c0au,
            {0x243bc1u,0x243bc5u,0x243bc7u,0x243bc9u,0x243bccu,0x243bceu,0x243bd0u},
            {0x243bd2u,0x243bd6u,0x243bd9u,0x243bdbu,0x243bdeu,0x243be0u,0x243be2u},
            {0x243be4u,0x243be8u,0x243becu,0x243beeu,0x243bf1u,0x243bf3u,0x243bf5u},
            {0x243bf7u,0x243bfbu,0x243bffu,0x243c01u,0x243c04u,0x243c06u,0x243c08u}});
        return true;
    }

    bool prior_mask_bit() {
        load(0x243c30u, eax, g[ebp] + mask_output);
        test(0x243c33u, g[eax]);
        at(0x243c35u);
        if (flags.zf) return false;
        g[ecx] = sx16(local(0x243c37u, index, 2u));
        set(0x243c3cu, eax, 1u);
        shift(0x243c41u, eax, low_byte(g[ecx]));
        load(0x243c43u, ecx, g[ebp] + mask_output);
        const auto mask = read(0x243c46u, g[ecx]);
        g[eax] = flags.logic(g[eax] & mask, 4u);
        at(0x243c48u); g[eax] = flags.minus(0u, g[eax], 4u);
        at(0x243c4au); g[eax] = flags.borrow(g[eax], g[eax], 4u);
        at(0x243c4cu); g[eax] = flags.minus(0u, g[eax], 4u);
        at(0x243c4eu);
        return !flags.zf;
    }

    bool emit_vertex() {
        load(0x243c0bu, eax, g[esp] + side, 1u);
        test(0x243c0fu, low_byte(g[eax]), 1u);
        at(0x243c11u);
        if (flags.zf) return true;
        flags.minus(low_word(g[ebx]), argument(0x243c17u, capacity, 2u), 2u);
        at(0x243c1bu);
        if (flags.zf) return false;
        load(0x243c21u, ecx, g[edi]);
        set(0x243c23u, esi, sx16(g[ebx]));
        p.store(0x243c26u, g[edx] + g[esi] * 8u, 4u, g[ecx]);
        load(0x243c29u, eax, g[edi] + 4u);
        p.store(0x243c2cu, g[edx] + g[esi] * 8u + 4u, 4u, g[eax]);
        if (prior_mask_bit()) {
            set(0x243c50u, ecx, g[esi]);
            set(0x243c52u, eax, 1u);
            shift(0x243c57u, eax, low_byte(g[ecx]));
            load(0x243c59u, ecx, g[esp] + vertex_mask);
            logic(0x243c5du, ecx, g[ecx] | g[eax]);
            at(0x243c5fu);
        } else {
            set(0x243c61u, ecx, g[esi]);
            set(0x243c63u, eax, 1u);
            shift(0x243c68u, eax, low_byte(g[ecx]));
            load(0x243c6au, ecx, g[esp] + vertex_mask);
            set(0x243c6eu, eax, ~g[eax]);
            logic(0x243c70u, ecx, g[ecx] & g[eax]);
        }
        increment(0x243c72u, ebx);
        compare(0x243c73u, low_word(g[ebx]), 1u, 2u);
        save(0x243c77u, vertex_mask, g[ecx]);
        at(0x243c7bu);
        if (!flags.zf) drop_duplicate({0x243c7du, 0x243cc9u,
            {0x243c80u,0x243c84u,0x243c86u,0x243c88u,0x243c8bu,0x243c8du,0x243c8fu},
            {0x243c91u,0x243c95u,0x243c98u,0x243c9au,0x243c9du,0x243c9fu,0x243ca1u},
            {0x243ca3u,0x243ca7u,0x243cabu,0x243cadu,0x243cb0u,0x243cb2u,0x243cb4u},
            {0x243cb6u,0x243cbau,0x243cbeu,0x243cc0u,0x243cc3u,0x243cc5u,0x243cc7u}});
        return true;
    }

    bool next_edge() {
        load(0x243ccau, eax, g[esp] + index);
        load(0x243cceu, ecx, g[esp] + side, 1u);
        increment(0x243cd2u, eax);
        flags.minus(low_word(g[eax]), argument(0x243cd3u, input_count, 2u), 2u);
        save(0x243cd7u, prior, g[edi]);
        save(0x243cdbu, prior_side, g[ecx], 1u);
        save(0x243cdfu, index, g[eax]);
        at(0x243ce3u);
        return less();
    }

    void restore_input() {
        load(0x243d0au, ecx, g[esp] + input_bytes);
        load(0x243d0eu, esi, g[ebp] + input);
        set(0x243d11u, eax, g[ecx]);
        shift_right(0x243d13u, ecx, 2u);
        set(0x243d16u, edi, g[edx]);
        copy_cells(0x243d18u, 4u);
        set(0x243d1au, ecx, g[eax]);
        copy_tail();
    }

    void copy_tail() {
        logic(0x243d1cu, ecx, g[ecx] & 3u);
        copy_cells(0x243d1fu, 1u);
    }

    void finish_clip(bool walked) {
        if (!walked) logic(0x243cf9u, ebx, 0u);
        load(0x243cfbu, eax, g[esp] + any_inside, 1u);
        test(0x243cffu, low_byte(g[eax]), 1u);
        at(0x243d01u);
        if (flags.zf) {
            logic(0x243d03u, ebx, 0u);
            at(0x243d05u);
            return;
        }
        load(0x243d3au, eax, g[esp] + any_outside, 1u);
        test(0x243d3eu, low_byte(g[eax]), 1u);
        at(0x243d40u);
        if (!flags.zf) return;
        load(0x243d42u, esi, g[ebp] + input);
        load(0x243d45u, ebx, g[ebp] + input_count);
        set(0x243d48u, ecx, g[edi]);
        set(0x243d4au, edi, g[edx]);
        set(0x243d4cu, edx, g[ecx]);
        shift_right(0x243d4eu, ecx, 2u);
        copy_cells(0x243d51u, 4u);
        set(0x243d53u, ecx, g[edx]);
        at(0x243d55u);
        copy_tail();
    }

    void clip() {
        if (!begin_edge_walk()) {
            finish_clip(false);
            return;
        }
        for (;;) {
            const bool crossing = classify_vertex();
            if ((crossing && !emit_crossing()) || !emit_vertex()) {
                logic(0x243d07u, ebx, ~0u);
                restore_input();
                return;
            }
            if (!next_edge()) break;
            load(0x243a9bu, esi, g[ebp] + plane);
            set(0x243a9eu, edi, g[edi]);
        }
        compare(0x243ce9u, low_word(g[ebx]), 0xffffu, 2u);
        at(0x243cedu);
        if (flags.zf) {
            restore_input();
            return;
        }
        compare(0x243cefu, low_word(g[ebx]), 3u, 2u);
        load(0x243cf3u, edi, g[esp] + input_bytes);
        at(0x243cf7u);
        finish_clip(!less());
    }

public:
    Clip(State &state, StackProbe &stack_probe)
        : p{state, nullptr, nullptr, {}}, s(state), probe(stack_probe) {}
    void run() {
        begin();
        capture_in_place_input();
        clip();
        load(0x243d21u, eax, g[ebp] + mask_output);
        test(0x243d24u, g[eax]);
        at(0x243d26u);
        if (!flags.zf) {
            load(0x243d28u, ecx, g[esp] + vertex_mask);
            p.store(0x243d2cu, g[eax], 4u, g[ecx]);
        }
        g[edi] = p.pop(0x243d2eu);
        g[esi] = p.pop(0x243d2fu);
        at(0x243d30u); s.set(eax, g[ebx], 2u);
        g[ebx] = p.pop(0x243d33u);
        set(0x243d34u, esp, g[ebp]);
        g[ebp] = p.pop(0x243d36u);
        p.ret(0x243d37u, 28u);
    }
};

template<bool Literal, class State, class StackProbe>
void run(State &state, StackProbe probe) {
    Clip<Literal, State, StackProbe>{state, probe}.run();
}
#else
template<bool Literal, class State, class StackProbe>
void run(State &, StackProbe) {
    throw std::runtime_error("Native BSP polygon clip arithmetic backend unavailable");
}
#endif
}
