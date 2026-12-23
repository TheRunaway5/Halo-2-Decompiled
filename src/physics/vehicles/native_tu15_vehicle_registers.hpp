#pragma once

#include "physics/runtime/native_tu15_scalar_sse.hpp"
#include "physics/vehicles/physics_vehicle_runtime_internal.hpp"

// Exact externally observed operations shared by TU1.5 vehicle updates.
// The instruction observer runs before any memory access, including stores to
// the original stack. The register file stays live across every child call.
namespace halo2::native_vehicle {
using namespace physics_vehicle_runtime_detail;
using Word = std::uint32_t;

template<class State, auto Select> struct Registers {
    State &s;
    Word &ax = s.gp[0], &cx = s.gp[1], &dx = s.gp[2], &bx = s.gp[3];
    Word &sp = s.gp[4], &bp = s.gp[5], &src = s.gp[6], &dst = s.gp[7];
    __m128 (&v)[8] = s.xmm;
    decltype(s.flags) &flags = s.flags;
    decltype(s.fp) &fp = s.fp;

    void at(Word site) { s.instruction_literal(site); }
    Word address(Word canonical) const { return Select(canonical, s.image); }
    Word read(Word site, Word ptr, unsigned width = 4) {
        at(site); return r(s.memory, ptr, width);
    }
    Word global(Word site, Word symbol) { return read(site, address(symbol)); }
    Word slot(Word site, Word offset) { return read(site, sp + offset); }
    Word signed_byte(Word site, Word ptr) { return (read(site, ptr, 1) ^ 0x80u) - 0x80u; }
    Word signed_short(Word site, Word ptr) { return (read(site, ptr, 2) ^ 0x8000u) - 0x8000u; }
    void store(Word site, Word ptr, Word value, unsigned width = 4) {
        at(site); w(s.memory, s.observe, site, ptr, width, value);
    }
    void push(Word site, Word value) { at(site); s.push(site, value); }
    Word pop(Word site) { at(site); return s.pop(); }
    void finish(Word site, Word args = 0) { pop(site); sp += args; }
    __m128 scalar(Word site, Word ptr) { return _mm_set_ss(f(read(site, ptr))); }
    __m128 constant(Word site, Word symbol) { return scalar(site, address(symbol)); }
    void write_float(Word site, Word ptr, __m128 x) { store(site, ptr, u(_mm_cvtss_f32(x))); }
    void compare(Word site, __m128 x, __m128 y) {
        at(site); flags.scalar_compare(x, y, false);
    }
    bool above() const { return !flags.cf && !flags.zf; }
    bool different(Word cmp, Word lahf, Word test, Word branch, __m128 x, __m128 y) {
        at(cmp); flags.scalar_compare(x, y, true);
        at(lahf); s.set(0, flags.bits() | 2u, 1, 8);
        at(test); flags.logic(s.reg(0, 1, 8) & 0x44u, 1);
        at(branch); return flags.pf;
    }
    void extend(Word site, Word ptr) { fp.push(ext(f(read(site, ptr)))); }
    long double real64(Word site, Word symbol) {
        at(site); return extended_double(read_double_word(s.memory, address(symbol)));
    }
    void scale(Word site, Word ptr) { fp.st(0) = mul(fp.st(0), ext(f(read(site, ptr)))); }
    void combine(Word site, bool subtract = false) {
        at(site);
        fp.st(1) = subtract ? sub(fp.st(1), fp.st(0)) : add(fp.st(1), fp.st(0));
        fp.pop();
    }
    void exchange(Word site) { at(site); std::swap(fp.st(0), fp.st(1)); }
    void round(Word site, Word ptr, bool remove = true) {
        at(site); w(s.memory, s.observe, site, ptr, 4, u(spill(fp.st(0))));
        if (remove) fp.pop();
    }
};
} // namespace halo2::native_vehicle
