#pragma once

#include "halo2/detail/native_bsp_contact_ring.hpp"
#include "physics/runtime/native_crt_stack_store.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"
#include "physics/runtime/native_tu15_raw_x87_scope.hpp"

#include <stdexcept>

namespace halo2::native_bsp_surface_scan {
using namespace native_object_tick_detail::boundary;
using native_object_tick_detail::sx16;

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
// 180C10 classifies one surface against the contact plane and gathers its
// projected points and adjacent surfaces. Both paths follow the same directed
// edge ring, with different output rules for a plane outside the tolerance.
template<bool Literal, class State, class Children>
class Scan final {
    using PortType = Port<State, true, Literal>;
    PortType p;
    State &s;
    Children &children;
    typename PortType::GeneralRegisters &g = p.gp;
    typename PortType::Flags &flags = p.flags;
    using Word = std::uint32_t;
    static constexpr Word surface_rows = 0x2cu, edge_rows = 0x34u, vertex_rows = 0x3cu;
    static constexpr Word projection_axes = 0x44ac8cu;
    static constexpr Word surface = 0x14u, plane_class = 0x1cu, query = 0x6cu;

    void at(Word pc) { p.at(pc); }
    Word read(Word pc, Word address, unsigned size = 4u) { return p.read(pc, address, size); }
    Word local(Word pc, Word offset, unsigned size = 4u) { return read(pc, g[esp] + offset, size); }
    void load(Word pc, Register reg, Word address, unsigned size = 4u) {
        s.set(reg, read(pc, address, size), size);
    }
    void word(Word pc, Register reg, Word address) { g[reg] = read(pc, address, 2u); }
    void signed_word(Word pc, Register reg, Word address) { g[reg] = sx16(read(pc, address, 2u)); }
    void set(Word pc, Register reg, Word value) { at(pc); g[reg] = value; }
    void byte(Word pc, Register reg, Word value) { at(pc); set_low_byte(g[reg], value); }
    void compare(Word pc, Word a, Word b, unsigned width = 4u) { at(pc); flags.minus(a, b, width); }
    void test(Word pc, Word value, unsigned width = 4u) { at(pc); flags.logic(value, width); }
    bool less() const { return flags.sf != flags.of; }
    bool positive() const { return !flags.zf && !less(); }
    void push(Word pc, Word value) { at(pc); native_crt_stack::push(s, pc, value); }
    void call(Word pc, Word next, Word target) {
        push(pc, next);
        children(s, target, pc);
    }
    void write(Word pc, Word offset, Word value, unsigned size = 4u) {
        p.store(pc, g[esp] + offset, size, value);
    }
    void add(Word pc, Register reg, Word offset) { at(pc); g[reg] = flags.plus(g[reg], offset, 4u); }
    void shift(Word pc, Register reg, Word count) { at(pc); g[reg] = flags.shift(g[reg], count, 4u); }
    void increment(Word pc, Register reg, bool down = false) { at(pc); g[reg] = flags.increment(g[reg], 4u, down); }
    void increment_word(Word pc, Word address) {
        const auto value = read(pc, address, 2u);
        auto updated = flags;
        const auto incremented = updated.increment(value, 2u, false);
        if (s.observe) {
            const SourcePhysicsContactRecordObserver commit = [&](const auto &record) {
                flags = updated;
                s.observe(record);
            };
            physics_step_detail::w(s.memory, commit, pc, address, 2u, incremented);
        } else {
            physics_step_detail::w(s.memory, s.observe, pc, address, 2u, incremented);
            flags = updated;
        }
    }
    void clear(Word pc, Register reg) { at(pc); g[reg] = flags.logic(0, 4u); }
    static __m128 scalar(Word bits) { return _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<int>(bits))); }
    __m128 sample(Word pc, Word address) { return scalar(read(pc, address)); }
    void sample(Word pc, unsigned lane, Word address) { s.xmm[lane] = sample(pc, address); }
    void spill(Word pc, Word offset, unsigned lane) {
        write(pc, offset, static_cast<Word>(_mm_cvtsi128_si32(_mm_castps_si128(s.xmm[lane]))));
    }
    void spill_at(Word pc, Word address, unsigned lane) {
        p.store(pc, address, 4u, static_cast<Word>(_mm_cvtsi128_si32(_mm_castps_si128(s.xmm[lane]))));
    }
    void multiply(Word pc, unsigned a, unsigned b) { at(pc); s.xmm[a] = _mm_mul_ss(s.xmm[a], s.xmm[b]); }
    void multiply_at(Word pc, unsigned a, Word address) { s.xmm[a] = _mm_mul_ss(s.xmm[a], sample(pc, address)); }
    void subtract(Word pc, unsigned a, unsigned b) { at(pc); s.xmm[a] = _mm_sub_ss(s.xmm[a], s.xmm[b]); }
    void subtract_at(Word pc, unsigned a, Word address) { s.xmm[a] = _mm_sub_ss(s.xmm[a], sample(pc, address)); }

    bool setup() {
        at(0x180c10u); g[esp] = flags.minus(g[esp], 0x5cu, 4u);
        push(0x180c13u, g[ebp]);
        load(0x180c14u, ebp, g[esp] + 0x68u);
        push(0x180c18u, g[esi]);
        load(0x180c19u, esi, g[esp] + 0x74u);
        compare(0x180c1du, g[esi], ~0u);
        at(0x180c20u);
        if (flags.zf) return false;

        load(0x180c26u, ecx, g[esp] + 0x78u, 1u);
        test(0x180c2au, low_byte(g[ecx]), 1u);
        push(0x180c2cu, g[ebx]);
        load(0x180c2du, ebx, g[esp] + query);
        load(0x180c31u, eax, g[ebx] + surface_rows);
        set(0x180c34u, eax, g[eax] + g[esi] * 8u);
        write(0x180c37u, 0x10u, g[eax]);
        at(0x180c3bu);
        if (!flags.zf) {
            load(0x180c3du, ecx, g[esp] + 0x8cu);
            load(0x180c44u, edx, g[ecx], 2u);
            load(0x180c47u, ecx, g[esp] + 0x94u);
            write(0x180c4eu, 0xcu, g[edx], 2u);
            load(0x180c53u, edx, g[ecx], 2u);
            write(0x180c56u, 0x1cu, g[edx], 2u);
        }
        signed_word(0x180c5bu, edx, g[eax]);
        push(0x180c5eu, g[edi]);
        push(0x180c5fu, g[ebx]);
        set(0x180c60u, eax, g[esp] + 0x60u);
        call(0x180c64u, 0x180c69u, 0x14ce30u);
        set(0x180c69u, edi, g[ebp] + 0x44u);
        set(0x180c6cu, eax, g[edi]);
        set(0x180c6eu, ecx, g[esp] + 0x5cu);
        call(0x180c72u, 0x180c77u, 0x11f910u);
        return true;
    }

    bool contact_plane() {
        signed_word(0x180c77u, eax, g[esp] + 0x88u);
        shift(0x180c7fu, eax, 4u);
        sample(0x180c82u, 1u, 0x44eb30u + g[eax]);
        multiply_at(0x180c8au, 1u, 0x46a164u);
        at(0x180c92u); flags.scalar_compare(s.xmm[1], s.xmm[0], false);
        spill(0x180c95u, 0x74u, 0u);
        write(0x180c9bu, plane_class, g[eax]);
        at(0x180c9fu);
        if (flags.cf) return false;
        set(0x180ca5u, ecx, g[edi]);
        set(0x180ca7u, edi, g[esi]);
        set(0x180ca9u, edx, g[ebx]);
        call(0x180cabu, 0x180cb0u, 0x180790u);
        sample(0x180cb0u, 1u, g[esp] + 0x84u);
        multiply_at(0x180cb9u, 1u, 0x46a12cu);
        at(0x180cc1u); flags.scalar_compare(s.xmm[1], s.xmm[0], false);
        at(0x180cc4u);
        return !flags.cf && !flags.zf;
    }

    void primary_ring() {
        load(0x180ccau, eax, g[esp] + surface);
        word(0x180cceu, eax, g[eax] + 2u);
        clear(0x180cd2u, edx);
        set(0x180cd4u, ecx, g[ebp] + 0x58u);
        write(0x180cd7u, 0x18u, g[edx]);
        write(0x180cdbu, 0x28u, g[ecx]);
        write(0x180cdfu, 0x94u, 4u);
        write(0x180ceau, 0x2cu, g[edx]);
        at(0x180ceeu);
        do {
            prepare_edge();
            const bool evaluate = normalize_edge();
            if (!evaluate) {
                at(0x180f55u); s.xmm[0] = _mm_setzero_ps();
                spill(0x180f58u, 0x4cu, 0u);
                write(0x180f5eu, 0x94u, 0u);
            } else {
                clip_edge();
                collect_primary_neighbor();
            }
            if (!advance_primary()) break;
            load(0x180cf0u, ebx, g[esp] + 0x70u);
            load(0x180cf4u, esi, g[esp] + 0x7cu);
            at(0x180cf8u);
        } while (true);
        if (reserve_contact_points()) publish_points();
    }

    void prepare_edge() {
        load(0x180d00u, edx, g[ebx] + edge_rows);
        set(0x180d03u, ecx, g[eax] * 3u);
        signed_word(0x180d06u, eax, g[edx] + g[ecx] * 4u + 0xau);
        set(0x180d0bu, edi, g[edx] + g[ecx] * 4u);
        load(0x180d0eu, ecx, g[ebx] + vertex_rows);
        compare(0x180d11u, g[eax], g[esi]);
        byte(0x180d13u, edx, flags.zf);
        clear(0x180d16u, eax);
        test(0x180d18u, low_byte(g[edx]), 1u);
        byte(0x180d1au, eax, flags.zf);
        write(0x180d1du, 0x88u, g[edx], 1u);
        word(0x180d24u, esi, g[edi] + g[eax] * 2u);
        write(0x180d28u, 0x30u, g[eax]);
        load(0x180d2cu, eax, g[esp] + 0x18u);
        at(0x180d30u); g[eax] = flags.logic(g[eax] & 1u, 4u);
        set(0x180d33u, ebx, g[eax] * 3u);
        shift(0x180d36u, esi, 4u);
        shift(0x180d39u, ebx, 5u);
        add(0x180d3cu, esi, g[ecx]);
        add(0x180d3eu, ebx, 0x56e8e8u);
        flags.minus(local(0x180d44u, 0x18u, 2u), 0u, 2u);
        at(0x180d4au);
        if (flags.zf) {
            set(0x180d4cu, edx, low_byte(g[edx]));
            word(0x180d4fu, eax, g[edi] + g[edx] * 2u);
            signed_word(0x180d53u, edx, g[ebp] + 0x54u);
            shift(0x180d57u, eax, 4u);
            add(0x180d5au, eax, g[ecx]);
            load(0x180d5cu, ecx, g[ebp] + 0x56u, 1u);
            set(0x180d5fu, ecx, low_byte(g[ecx]));
            set(0x180d62u, ecx, g[ecx] + g[edx] * 2u);
            set(0x180d65u, ecx, g[ecx] * 3u);
            shift(0x180d68u, ecx, 1u);
            signed_word(0x180d6au, edx, projection_axes + g[ecx]);
            signed_word(0x180d71u, ecx, projection_axes + 2u + g[ecx]);
            sample(0x180d78u, 1u, g[eax] + g[edx] * 4u);
            sample(0x180d7du, 0u, g[eax] + g[ecx] * 4u);
            at(0x180d82u);
        } else {
            sample(0x180d84u, 0u, g[esp] + 0x40u);
            sample(0x180d8au, 1u, g[esp] + 0x3cu);
        }
        load(0x180d90u, eax, g[ebp] + 0x56u, 1u);
        signed_word(0x180d93u, edx, g[ebp] + 0x54u);
        set(0x180d97u, eax, low_byte(g[eax]));
        set(0x180d9au, eax, g[eax] + g[edx] * 2u);
        set(0x180d9du, eax, g[eax] * 3u);
        shift(0x180da0u, eax, 1u);
        signed_word(0x180da2u, edx, projection_axes + 2u + g[eax]);
        signed_word(0x180da9u, ecx, projection_axes + g[eax]);
        sample(0x180db0u, 6u, g[esi] + g[edx] * 4u);
        sample(0x180db5u, 5u, g[esi] + g[ecx] * 4u);
        subtract(0x180dbau, 0u, 6u);
        at(0x180dbeu); s.xmm[4] = s.xmm[0];
        at(0x180dc1u); s.xmm[0] = s.xmm[5];
        subtract(0x180dc4u, 0u, 1u);
    }

    bool normalize_edge() {
        spill(0x180dc8u, 0x48u, 0u);
        {
            native_raw_x87_detail::Scope fp{s};
            const auto operation = [&](Word pc, Word address, auto execute) {
                Word bits;
                fp.io([&] { bits = read(pc, address); });
                execute(bits);
            };
            const auto stack_load = [&](Word pc, Word address) {
                operation(pc, address, [&](Word bits) {
                    fp.require_capacity(1);
                    asm volatile("flds %0"::"m"(bits):"memory","st");
                });
            };
            const auto square = [&](Word pc, Word address) {
                operation(pc, address, [&](Word bits) { asm volatile("fmuls %0"::"m"(bits):"memory","st"); });
            };
            stack_load(0x180dceu, g[esp] + 0x48u);
            square(0x180dd2u, g[esp] + 0x48u);
            fp.io([&] { spill(0x180dd6u, 0x44u, 4u); });
            stack_load(0x180ddcu, g[esp] + 0x44u);
            fp.io([&] { spill(0x180de0u, 0x34u, 5u); });
            square(0x180de6u, g[esp] + 0x44u);
            fp.io([&] { spill(0x180deau, 0x38u, 6u); });
            fp.io([&] { at(0x180df0u); });
            asm volatile("faddp %%st,%%st(1)":::"memory","st");
            fp.io([&] { at(0x180df2u); });
            asm volatile("fsqrt":::"memory","st");
            fp.io([&] { at(0x180df4u); });
            const auto length = fp.stage_single(false);
            const auto at_length = g[esp] + 0x24u;
            constexpr Word spill_site = 0x180df4u;
            if (s.observe) {
                SourcePhysicsContactRecordStore event{spill_site, at_length, std::vector<std::byte>(4), {}};
                const auto bytes = std::as_bytes(std::span(&length.bits, 1));
                event.written.assign(bytes.begin(), bytes.end());
                fp.io([&] {
                    s.memory.read(at_length, event.before);
                    s.memory.write(at_length, event.written);
                });
                fp.commit(length);
                fp.io([&] { s.observe(event); });
            } else {
                fp.io([&] { physics_step_detail::w(s.memory, s.observe, spill_site, at_length, 4, length.bits); });
                fp.commit(length);
            }
            fp.io([&] { at(0x180df8u); });
            asm volatile("fabs":::"memory","st");
            stack_load(0x180dfau, 0x46a0ecu);
            fp.io([&] { at(0x180e00u); });
            unsigned char carry, zero, unordered;
            asm volatile("fcomip %%st(1),%%st;setb %0;sete %1;setp %2"
                :"=qm"(carry),"=qm"(zero),"=qm"(unordered)::"cc","memory","st");
            flags.load(unsigned(carry) | (unsigned(zero) << 6u) | (unsigned(unordered) << 2u));
            fp.io([&] { at(0x180e02u); });
            asm volatile("fstp %%st(0)":::"memory","st");
        }
        at(0x180e04u);
        if (!flags.cf && !flags.zf) return false;
        sample(0x180e0au, 3u, g[esp] + 0x24u);
        const auto tolerance = sample(0x180e10u, 0x46a0e8u);
        flags.scalar_compare(s.xmm[3], tolerance, true);
        sample(0x180e17u, 1u, 0x46a0d0u);
        at(0x180e1fu); s.xmm[1] = _mm_div_ss(s.xmm[1], s.xmm[3]);
        at(0x180e23u); s.set(eax, flags.bits() | 2u, 1u, 8u);
        test(0x180e24u, (g[eax] >> 8u) & 0x44u, 1u);
        at(0x180e27u); s.xmm[2] = s.xmm[1];
        multiply(0x180e2au, 2u, 4u);
        multiply(0x180e2eu, 0u, 1u);
        spill(0x180e32u, 0x44u, 2u);
        spill(0x180e38u, 0x48u, 0u);
        at(0x180e3eu);
        return flags.pf;
    }

    void clip_edge() {
        push(0x180e44u, 0u);
        set(0x180e46u, eax, g[esp] + 0x78u);
        push(0x180e4au, g[eax]);
        load(0x180e4bu, eax, g[esp] + 0x30u);
        set(0x180e4fu, ecx, g[esp] + 0x34u);
        push(0x180e53u, g[ecx]);
        load(0x180e54u, ecx, g[esp] + 0xa0u);
        push(0x180e5bu, 0xcu);
        set(0x180e5du, edx, g[esp] + 0x54u);
        push(0x180e61u, g[edx]);
        push(0x180e62u, g[eax]);
        multiply(0x180e63u, 0u, 6u);
        multiply(0x180e67u, 2u, 5u);
        at(0x180e6bu); s.xmm[0] = _mm_add_ss(s.xmm[0], s.xmm[2]);
        push(0x180e6fu, g[ecx]);
        set(0x180e70u, edx, g[ebx]);
        spill(0x180e72u, 0x68u, 0u);
        call(0x180e78u, 0x180e7du, 0x2439e0u);
        write(0x180e7du, 0x94u, g[eax]);
    }

    // Both neighbor paths form a world-space segment from the two oriented
    // vertices. The primary path also publishes the starting vertex in ECX.
    struct SegmentSites {
        Word x, sub_x, vertex, kind, save_x, y, sub_y, save_y, z, sub_z, save_z, scale, margin;
        Word argument, placement, difference, receiver, save_margin, call, next;
    };
    void test_neighbor(Register start, bool primary, const SegmentSites &pc) {
        sample(pc.x, 0u, g[eax] + g[edx]);
        subtract_at(pc.sub_x, 0u, g[start]);
        add(pc.vertex, eax, g[edx]);
        load(pc.kind, edx, g[esp] + plane_class);
        spill(pc.save_x, 0x50u, 0u);
        sample(pc.y, 0u, g[eax] + 4u);
        subtract_at(pc.sub_y, 0u, g[start] + 4u);
        spill(pc.save_y, 0x54u, 0u);
        sample(pc.z, 0u, g[eax] + 8u);
        subtract_at(pc.sub_z, 0u, g[start] + 8u);
        spill(pc.save_z, 0x58u, 0u);
        sample(pc.scale, 0u, 0x44eb38u + g[edx]);
        multiply_at(pc.margin, 0u, g[esp] + 0x84u);
        push(pc.argument, g[ecx]);
        set(pc.placement, eax, g[ebp] + 0x28u);
        set(pc.difference, edx, g[esp] + 0x54u);
        if (primary) set(pc.receiver, ecx, g[start]);
        spill(pc.save_margin, 0u, 0u);
        call(pc.call, pc.next, 0x120fa0u);
    }

    void collect_primary_neighbor() {
        load(0x180e84u, eax, g[esp] + 0x80u, 1u);
        test(0x180e8bu, low_byte(g[eax]), 1u);
        at(0x180e8du);
        if (flags.zf) return;
        load(0x180e93u, eax, g[esp] + 0x74u, 1u);
        test(0x180e97u, low_byte(g[eax]), 1u);
        at(0x180e99u);
        if (flags.zf) return;
        flags.minus(local(0x180e9fu, 0x10u, 2u), 0x400u, 2u);
        at(0x180ea6u);
        if (!less()) return;
        g[edx] = local(0x180eacu, 0x88u, 1u);
        word(0x180eb4u, eax, g[edi] + g[edx] * 2u);
        load(0x180eb8u, ecx, g[esp] + 0x70u);
        load(0x180ebcu, edx, g[ecx] + vertex_rows);
        shift(0x180ebfu, eax, 4u);
        test_neighbor(esi, true, {0x180ec2u, 0x180ec7u, 0x180ecbu, 0x180ecdu, 0x180ed1u,
            0x180ed7u, 0x180edcu, 0x180ee1u, 0x180ee7u, 0x180eecu, 0x180ef1u, 0x180ef7u,
            0x180effu, 0x180f08u, 0x180f09u, 0x180f0cu, 0x180f10u, 0x180f12u, 0x180f17u, 0x180f1cu});
        test(0x180f1cu, low_byte(g[eax]), 1u);
        at(0x180f1eu);
        if (flags.zf) return;
        load(0x180f20u, eax, g[esp] + 0x30u);
        signed_word(0x180f24u, eax, g[edi] + 8u + g[eax] * 2u);
        clear(0x180f29u, ecx);
        compare(0x180f2bu, g[eax], ~0u);
        at(0x180f2eu);
        if (flags.zf) return;

        // The table and its count remain externally owned. Each original
        // comparison rereads both through the active memory provider.
        for (;;) {
            const auto count = local(0x180f30u, 0x10u, 2u);
            flags.minus(g[ecx] & 0xffffu, count, 2u);
            at(0x180f35u);
            if (!less()) {
                compare(0x181022u, g[eax], ~0u);
                at(0x181025u);
                if (flags.zf) return;
                load(0x18102bu, ecx, g[esp] + 0x10u);
                load(0x18102fu, esi, g[esp] + 0x8cu);
                set(0x181036u, edx, sx16(g[ecx]));
                increment(0x181039u, ecx);
                p.store(0x18103au, g[esi] + g[edx] * 4u, 4u, g[eax]);
                write(0x18103du, 0x10u, g[ecx]);
                at(0x181041u);
                return;
            }
            load(0x180f3bu, esi, g[esp] + 0x8cu);
            set(0x180f42u, edx, sx16(g[ecx]));
            flags.minus(read(0x180f45u, g[esi] + g[edx] * 4u), g[eax], 4u);
            at(0x180f48u);
            if (flags.zf) {
                at(0x180f4au); g[eax] = flags.logic(~0u, 4u);
            }
            at(0x180f4du);
            s.set(ecx, flags.increment(g[ecx] & 0xffffu, 2u, false), 2u);
            compare(0x180f4eu, g[eax], ~0u);
            at(0x180f51u);
            if (flags.zf) {
                at(0x180f53u);
                return;
            }
        }
    }

    bool advance_primary() {
        load(0x180f69u, edx, g[esp] + 0x18u);
        load(0x180f6du, ecx, g[esp] + 0x34u);
        g[eax] = local(0x180f71u, 0x88u, 1u);
        word(0x180f79u, eax, g[edi] + 4u + g[eax] * 2u);
        increment(0x180f7eu, edx);
        write(0x180f7fu, 0x18u, g[edx]);
        load(0x180f83u, edx, g[esp] + 0x38u);
        write(0x180f87u, 0x3cu, g[ecx]);
        load(0x180f8bu, ecx, g[esp] + surface);
        write(0x180f8fu, 0x40u, g[edx]);
        word(0x180f93u, edx, g[ecx] + 2u);
        compare(0x180f97u, g[eax], g[edx]);
        write(0x180f99u, 0x28u, g[ebx]);
        at(0x180f9du);
        if (flags.zf) return false;
        flags.minus(local(0x180f9fu, 0x94u, 2u), 0u, 2u);
        at(0x180fa8u);
        return positive();
    }

    bool reserve_contact_points() {
        load(0x180faeu, ecx, g[esp] + 0x94u);
        compare(0x180fb5u, g[ecx] & 0xffffu, 3u, 2u);
        at(0x180fb9u);
        if (less()) return false;
        load(0x180fbfu, eax, g[esp] + 0x78u);
        signed_word(0x180fc3u, edx, g[eax] + 0x5000u);
        set(0x180fcau, esi, 0x400u);
        at(0x180fcfu); g[esi] = flags.minus(g[esi], g[edx], 4u);
        set(0x180fd1u, edx, sx16(g[ecx]));
        compare(0x180fd4u, g[edx], g[esi]);
        at(0x180fd6u);
        if (positive()) return false;
        load(0x180fdcu, edx, g[esp] + surface);
        const auto type = read(0x180fe0u, g[edx] + 4u, 1u);
        flags.logic(type & 0x2bu, 1u);
        at(0x180fe4u);
        if (!flags.zf) return false;
        signed_word(0x180feau, edx, g[eax] + 0x5802u);
        p.store(0x180ff1u, g[eax] + 0x5002u + g[edx] * 2u, 2u, g[ecx]);
        increment_word(0x180ff9u, g[eax] + 0x5802u);
        test(0x181000u, g[ecx] & 0xffffu, 2u);
        at(0x181003u);
        if (!positive()) return false;
        set(0x181009u, ecx, g[ecx] & 0xffffu);
        write(0x18100cu, 0x88u, 0u);
        set(0x181017u, edi, g[ebx]);
        write(0x181019u, 0x8cu, g[ecx]);
        at(0x181020u);
        return true;
    }

    void publish_points() {
        for (;;) {
            publish_contact_point();
            load(0x181152u, edx, g[esp] + 0x88u);
            increment_word(0x181159u, g[ecx] + 0x5000u);
            load(0x181160u, eax, g[esp] + 0x8cu);
            increment(0x181167u, edx);
            add(0x181168u, edi, 8u);
            increment(0x18116bu, eax, true);
            write(0x18116cu, 0x88u, g[edx]);
            write(0x181173u, 0x8cu, g[eax]);
            at(0x18117au);
            if (flags.zf) break;
            load(0x181046u, eax, g[esp] + 0x78u);
            set(0x18104au, ebx, g[ebx]);
        }
        at(0x181180u);
    }

    void publish_contact_point() {
        sample(0x181050u, 0u, g[edi]);
        subtract_at(0x181054u, 0u, g[ebp] + 0x58u);
        sample(0x181059u, 1u, g[edi] + 4u);
        subtract_at(0x18105eu, 1u, g[ebp] + 0x5cu);
        sample(0x181063u, 3u, g[ebp] + 0x7cu);
        sample(0x181068u, 2u, g[ebp] + 0x78u);
        signed_word(0x18106du, ecx, g[eax] + 0x5000u);
        multiply(0x181074u, 3u, 0u);
        multiply_at(0x181078u, 0u, g[ebp] + 0x84u);
        multiply(0x181080u, 2u, 1u);
        subtract(0x181084u, 3u, 2u);
        multiply_at(0x181088u, 3u, g[ebp] + 0x88u);
        at(0x181090u); s.xmm[2] = _mm_setzero_ps();
        set(0x181093u, edx, g[ecx] * 5u);
        subtract(0x181096u, 2u, 3u);
        sample(0x18109au, 3u, g[ebp] + 0x80u);
        multiply(0x1810a2u, 3u, 1u);
        subtract(0x1810a6u, 0u, 3u);
        multiply_at(0x1810aau, 0u, g[ebp] + 0x88u);
        spill_at(0x1810b2u, g[eax] + g[edx] * 4u + 0xcu, 0u);
        signed_word(0x1810b8u, ecx, g[eax] + 0x5000u);
        set(0x1810bfu, ecx, g[ecx] * 5u);
        spill_at(0x1810c2u, g[eax] + g[ecx] * 4u + 0x10u, 2u);
        signed_word(0x1810c8u, ecx, g[eax] + 0x5000u);
        load(0x1810cfu, esi, g[ebp] + 0x54u, 2u);
        set(0x1810d3u, edx, g[ecx] * 5u);
        clear(0x1810d6u, ecx);
        load(0x1810d8u, ecx, g[ebp] + 0x56u, 1u);
        set(0x1810dbu, eax, g[eax] + g[edx] * 4u);
        set(0x1810deu, ebx, g[esp] + 0x5cu);
        push(0x1810e2u, g[ecx]);
        call(0x1810e3u, 0x1810e8u, 0x123150u);
        load(0x1810e8u, ecx, g[esp] + 0x88u);
        load(0x1810efu, eax, g[esp] + 0x2cu);
        set(0x1810f3u, edx, 1u);
        shift(0x1810f8u, edx, low_byte(g[ecx]));
        load(0x1810fau, ecx, g[esp] + 0x78u);
        test(0x1810feu, g[eax] & g[edx]);
        at(0x181100u);
        if (!flags.zf) return;
        signed_word(0x181102u, eax, g[ecx] + 0x5000u);
        sample(0x181109u, 0u, 0x46a4d4u);
        sample(0x181111u, 1u, g[esp] + 0x5cu);
        multiply(0x181117u, 1u, 0u);
        set(0x18111bu, edx, g[eax] * 5u);
        s.xmm[1] = _mm_add_ss(s.xmm[1], sample(0x18111eu, g[ecx] + g[edx] * 4u));
        set(0x181123u, eax, g[ecx] + g[edx] * 4u);
        spill_at(0x181126u, g[eax], 1u);
        sample(0x18112au, 1u, g[esp] + 0x60u);
        multiply(0x181130u, 1u, 0u);
        s.xmm[1] = _mm_add_ss(s.xmm[1], sample(0x181134u, g[eax] + 4u));
        spill_at(0x181139u, g[eax] + 4u, 1u);
        sample(0x18113eu, 1u, g[esp] + 0x64u);
        multiply(0x181144u, 1u, 0u);
        s.xmm[1] = _mm_add_ss(s.xmm[1], sample(0x181148u, g[eax] + 8u));
        spill_at(0x18114du, g[eax] + 8u, 1u);
    }

    void outside_ring() {
        load(0x181194u, eax, g[esp] + surface);
        word(0x181198u, eax, g[eax] + 2u);
        set(0x18119cu, esp, g[esp]);
        using namespace native_bsp_contact_ring_detail;
        walk_ring(g[eax], [&](Word edge) {
            load(0x1811a0u, edx, g[ebx] + edge_rows);
            load(0x1811a3u, edi, g[esp] + 0x7cu);
            set(0x1811a7u, ecx, edge * 3u);
            signed_word(0x1811aau, eax, g[edx] + g[ecx] * 4u + 0xau);
            set(0x1811afu, esi, g[edx] + g[ecx] * 4u);
            load(0x1811b2u, edx, g[ebx] + vertex_rows);
            compare(0x1811b5u, g[eax], g[edi]);
            byte(0x1811b7u, eax, flags.zf);
            clear(0x1811bau, ecx);
            test(0x1811bcu, low_byte(g[eax]), 1u);
            byte(0x1811beu, ecx, flags.zf);
            write(0x1811c1u, 0x88u, g[eax], 1u);
            set(0x1811c8u, edi, g[ecx]);
            word(0x1811cau, ecx, g[esi] + g[edi] * 2u);
            shift(0x1811ceu, ecx, 4u);
            add(0x1811d1u, ecx, g[edx]);
            flags.minus(local(0x1811d3u, 0x10u, 2u), 0x400u, 2u);
            at(0x1811dau);
            if (less()) collect_outside_neighbor();
            g[edx] = local(0x18128cu, 0x88u, 1u);
            word(0x181294u, eax, g[esi] + 4u + g[edx] * 2u);
            load(0x181299u, ecx, g[esp] + surface);
            word(0x18129du, edx, g[ecx] + 2u);
            compare(0x1812a1u, g[eax], g[edx]);
            at(0x1812a3u);
            return follow_edge(g[eax], g[edx]);
        });
        load(0x1812a9u, eax, g[esp] + plane_class);
        sample(0x1812adu, 0u, 0x44eb34u + g[eax]);
        multiply_at(0x1812b5u, 0u, 0x46a164u);
        const auto distance = sample(0x1812bdu, g[esp] + 0x74u);
        flags.scalar_compare(s.xmm[0], distance, false);
        at(0x1812c2u);
        if (flags.cf) return;
        load(0x1812c4u, eax, g[esp] + 0x20u);
        compare(0x1812c8u, g[eax] & 0xffffu, 0x400u, 2u);
        at(0x1812ccu);
        if (!less()) return;
        load(0x1812ceu, edx, g[esp] + 0x94u);
        load(0x1812d5u, esi, g[esp] + 0x7cu);
        set(0x1812d9u, ecx, sx16(g[eax]));
        increment(0x1812dcu, eax);
        p.store(0x1812ddu, g[edx] + g[ecx] * 4u, 4u, g[esi]);
        write(0x1812e0u, 0x20u, g[eax]);
    }

    void collect_outside_neighbor() {
        set(0x1811e0u, eax, low_byte(g[eax]));
        word(0x1811e3u, eax, g[esi] + g[eax] * 2u);
        shift(0x1811e7u, eax, 4u);
        test_neighbor(ecx, false, {0x1811eau, 0x1811efu, 0x1811f3u, 0x1811f5u, 0x1811f9u,
            0x1811ffu, 0x181204u, 0x181209u, 0x18120fu, 0x181214u, 0x181219u, 0x18121fu,
            0x181227u, 0x181230u, 0x181231u, 0x181234u, 0u, 0x181238u, 0x18123du, 0x181242u});
        test(0x181242u, low_byte(g[eax]), 1u);
        at(0x181244u);
        if (flags.zf) return;
        signed_word(0x181246u, eax, g[esi] + 8u + g[edi] * 2u);
        clear(0x18124bu, ecx);
        compare(0x18124du, g[eax], ~0u);
        at(0x181250u);
        if (flags.zf) return;
        for (;;) {
            load(0x181252u, edx, g[esp] + 0x10u);
            compare(0x181256u, g[ecx] & 0xffffu, g[edx] & 0xffffu, 2u);
            at(0x181259u);
            if (!less()) {
                compare(0x181275u, g[eax], ~0u);
                at(0x181278u);
                if (flags.zf) return;
                load(0x18127au, edi, g[esp] + 0x8cu);
                set(0x181281u, ecx, sx16(g[edx]));
                increment(0x181284u, edx);
                p.store(0x181285u, g[edi] + g[ecx] * 4u, 4u, g[eax]);
                write(0x181288u, 0x10u, g[edx]);
                return;
            }
            load(0x18125bu, edi, g[esp] + 0x8cu);
            set(0x181262u, edx, sx16(g[ecx]));
            flags.minus(read(0x181265u, g[edi] + g[edx] * 4u), g[eax], 4u);
            at(0x181268u);
            if (flags.zf) {
                at(0x18126au); g[eax] = flags.logic(~0u, 4u);
            }
            at(0x18126du);
            s.set(ecx, flags.increment(g[ecx] & 0xffffu, 2u, false), 2u);
            compare(0x18126eu, g[eax], ~0u);
            at(0x181271u);
            if (flags.zf) {
                at(0x181273u);
                return;
            }
        }
    }

    void publish_counts() {
        load(0x1812e4u, eax, g[esp] + 0x80u, 1u);
        test(0x1812ebu, low_byte(g[eax]), 1u);
        at(0x1812edu);
        if (flags.zf) return;
        load(0x1812efu, eax, g[esp] + 0x10u, 2u);
        load(0x1812f4u, ecx, g[esp] + 0x90u);
        load(0x1812fbu, edx, g[esp] + 0x98u);
        p.store(0x181302u, g[ecx], 2u, g[eax]);
        load(0x181305u, eax, g[esp] + 0x20u, 2u);
        p.store(0x18130au, g[edx], 2u, g[eax]);
    }

public:
    Scan(State &state, Children &routes) : p{state, nullptr, nullptr, {}}, s(state), children(routes) {}
    void run() {
        if (setup()) {
            if (contact_plane()) {
                primary_ring();
                publish_counts();
            } else {
                load(0x181185u, eax, g[esp] + 0x80u, 1u);
                test(0x18118cu, low_byte(g[eax]), 1u);
                at(0x18118eu);
                if (!flags.zf) {
                    outside_ring();
                    publish_counts();
                }
            }
            g[edi] = p.pop(0x18130du);
            g[ebx] = p.pop(0x18130eu);
        }
        g[esi] = p.pop(0x18130fu);
        g[ebp] = p.pop(0x181310u);
        add(0x181311u, esp, 0x5cu);
        p.ret(0x181314u, 44u);
    }
};

template<bool Literal, class State, class Children>
void run(State &state, Children children) {
    Scan<Literal, State, Children>{state, children}.run();
}
#else
template<bool Literal, class State, class Children>
void run(State &, Children) {
    throw std::runtime_error("Native BSP surface scan arithmetic backend unavailable");
}
#endif
}
