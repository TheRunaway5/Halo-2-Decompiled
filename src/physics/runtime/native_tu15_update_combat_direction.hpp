#pragma once
#include "physics/runtime/native_tu15_update_service.hpp"

namespace halo2::native_update_common::actions {

template<Word Entry, class State, class Route>
struct CombatDirection : Service<Entry, State, Route> {
    using Base = Service<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags;
    using Base::call; using Base::pop; using Base::leave;

    static_assert(Entry == 0x157920);
    static constexpr Word players = 0x4f9b54, clock = 0x51df54, streams = 0x4f3cd8;
    static constexpr Word one = 0x46a0d0, epsilon = 0x46a0ec, lower = 0x46a0dc;
    static constexpr Word basis = 0x474d10, inverse_range = 0x46a160, revolution = 0x44923c;
    static constexpr Word remaining = 0x80, priority = 0x9c, parameters = 0x38;
    struct Direction { Word x, y, z; };
    struct Pair { Direction impulse, forward; };
    decltype((s.xmm)) x = s.xmm;
    decltype((s.fp)) st = s.fp;

    static long double extend(Word bits) { return fp::ext(fp::f(bits)); }
    void load(Word pc, Word at) { st.push(extend(f.read(pc, at))); }
    void spill(Word pc, Word at) {
        f.store(pc, at, native_tu15_x87::single_spill(st.st(0), st.status));
        st.pop();
    }
    __m128 component(const Fields &v, Word pc, Word offset) {
        return _mm_set_ss(fp::f(f.field(pc, v, offset)));
    }
    void trig(bool cosine) {
        std::uint16_t status;
        auto &value = st.st(0);
        value = cosine ? native_tu15_x87::fcos(value, status) : native_tu15_x87::fsin(value, status);
        st.status = (st.status & ~0x600u) | (status & 0x600u);
    }
    bool above() const { return !flags.cf && !flags.zf; }

    // Equal priorities use the unexpired duration in seconds. Keep
    // the second priority read on the ordered comparison path.
    bool selected(Word sp) {
        g[ecx] = signed_word(f.read(0x15792e, g[esi]+remaining, 2));
        x[1] = f.scalar(0x157935, g[edi]);
        x[0] = _mm_cvtsi32_ss(x[0], std::bit_cast<std::int32_t>(g[ecx]));
        flags.scalar_compare(x[1], x[0], false);
        g[ebx] = g[edx];
        if (above()) return true;
        x[1] = f.scalar(0x157944, sp+0x34);
        flags.scalar_compare(x[1], f.scalar(0x15794a, g[esi]+priority), false);
        if (above()) return true;
        flags.scalar_compare(x[1], f.scalar(0x157953, g[esi]+priority), false);
        if (flags.cf) return false;
        x[1] = mul_ss(f.scalar(0x157960, g[ebp]+4), x[0]);
        x[0] = f.scalar(0x157969, g[edi]);
        flags.scalar_compare(x[0], x[1], false);
        return above();
    }

    // Project both directions onto the horizontal plane. Normalization
    // runs on the owner because either call can enable observation.
    void project(Word sp) {
        const Word impulse = sp+0x18;
        {
            const Fields v(s.memory, g[eax], 8);
            g[edx] = f.field(0x157976, v, 0);
            g[ecx] = f.field(0x157978, v, 4);
        }
        f.store(0x15797b, impulse, g[edx]);
        g[edx] = f.read(0x15797f, g[eax]+8);
        f.store(0x157982, impulse+8, g[edx]);
        g[eax] = impulse;
        f.store(0x15798a, impulse+4, g[ecx]);
        f.store(0x15798e, impulse+8, 0);
        call(0x157996, 0x30bd0);
        sp = g[esp];
        const Word forward = sp+0x24;
        g[ebx] = flags.product(g[ebx], 0x94);
        g[eax] = f.read(0x1579a1, players);
        g[edx] = f.read(0x1579a6, g[eax]+g[ebx]+0x28);
        g[eax] += g[ebx]+0x14;
        f.store(0x1579ae, sp+0x14, g[edx]);
        g[ecx] = f.read(0x1579b2, g[eax]+0x10);
        load(0x1579b5, sp+0x14);
        f.store(0x1579b9, sp+0x10, g[ecx]);
        trig(true);
        x[0] = _mm_setzero_ps();
        g[eax] = forward;
        f.write_scalar(0x1579c6, forward+8, x[0]);
        load(0x1579cc, sp+0x10);
        trig(true);
        st.st(0) = fp::mul(st.st(0), st.st(1));
        spill(0x1579d4, forward);
        load(0x1579d8, sp+0x10);
        trig(false);
        st.st(0) = fp::mul(st.st(0), st.st(1));
        spill(0x1579e0, forward+4);
        st.pop();
        call(0x1579e6, 0x30bd0);
    }

    // Use extended products and compare the absolute squared length
    // error before rounding either component to a scalar dot product.
    bool normalized(Word first, Word address) {
        const Fields v(s.memory, address, sizeof(Direction));
        const auto square = [&](Word pc, Word offset) {
            st.push(extend(f.field(pc, v, offset)));
            st.st(0) = fp::mul(st.st(0), extend(f.field(pc+4, v, offset)));
        };
        square(first, 4);
        square(first+8, 0);
        st.st(1) = fp::add(st.st(1), st.st(0));
        st.pop();
        square(first+18, 8);
        st.st(1) = fp::add(st.st(1), st.st(0));
        st.pop();
        st.st(0) = std::fabs(fp::sub(st.st(0), extend(f.read(first+28, one))));
        load(first+36, epsilon);
        s.compare_and_pop(st.st(1));
        st.pop();
        return above();
    }

    void clamp(Word at) {
        x[1] = f.scalar(0x157a6f, lower);
        flags.scalar_compare(x[1], x[0], false);
        if (above()) x[0] = x[1];
        else {
            x[2] = f.scalar(0x157a81, one);
            flags.scalar_compare(x[0], x[2], false);
            if (above()) x[0] = x[2];
            else {
                flags.scalar_compare(x[1], x[0], false);
                if (above()) return f.write_scalar(0x157a98, at, x[1]);
                flags.scalar_compare(x[0], x[2], false);
                f.write_scalar(0x157aa3, at, x[2]);
                if (above()) return;
            }
        }
        f.write_scalar(0x157aab, at, x[0]);
    }

    void angle(Word sp) {
        Word at = sp+12;
        {
            const Fields pair(s.memory, sp+0x18, sizeof(Pair));
            x[0] = component(pair, 0x157a53, 4);
            x[1] = component(pair, 0x157a59, 12);
            x[1] = mul_ss(x[1], component(pair, 0x157a5f, 0));
            x[0] = mul_ss(x[0], component(pair, 0x157a65, 16));
            x[0] = moves::add_ss(x[0], x[1]);
        }
        clamp(at);
        load(0x157ab1, at);
        call(0x157ab5, 0x32ccd8);
        sp = g[esp];
        at = sp+12;
        {
            const Fields pair(s.memory, sp+0x18, sizeof(Pair));
            x[0] = component(pair, 0x157aba, 4);
            x[1] = component(pair, 0x157ac0, 16);
            x[1] = mul_ss(x[1], component(pair, 0x157ac6, 0));
            x[0] = mul_ss(x[0], component(pair, 0x157acc, 12));
            x[0] = _mm_sub_ss(x[0], x[1]);
        }
        x[1] = _mm_setzero_ps();
        flags.scalar_compare(x[1], x[0], false);
        spill(0x157adc, at);
        if (above()) {
            x[0] = x[1];
            x[0] = _mm_sub_ss(x[0], f.scalar(0x157ae5, at));
            f.write_scalar(0x157aeb, at, x[0]);
        }
    }

    void install(Word sp) {
        load(0x157af1, sp+12);
        g[edx] = f.read(0x157af5, g[edi]);
        trig(true);
        x[0] = f.scalar(0x157af9, sp+0x34);
        g[eax] = g[esi]+parameters;
        g[ecx] = g[eax];
        f.store(0x157b04, g[ecx], g[edx]);
        // Parameters can overlap. A callback on any preceding output
        // must be visible to the next source access.
        for (Word n = 0; n != 5; ++n) {
            const Word offset = 4 + n*4;
            g[edx] = f.read(0x157b06+6*n, g[edi]+offset);
            f.store(0x157b09+6*n, g[ecx]+offset, g[edx]);
        }
        f.write_scalar(0x157b24, g[esi]+priority, x[0]);
        g[ecx] = signed_word(f.read(0x157b2c, g[ebp]+2, 2));
        x[0] = _mm_cvtsi32_ss(x[0], std::bit_cast<std::int32_t>(g[ecx]));
        x[0] = mul_ss(x[0], f.scalar(0x157b34, g[eax]));
        g[ecx] = f.read(0x157b38, streams);
        f.write_scalar(0x157b3e, g[eax], x[0]);
        g[edx] = Word(_mm_cvttss_si32(x[0]));
        f.store(0x157b46, g[esi]+remaining, g[edx], 2);
        f.write_scalar(0x157b4d, g[esi]+8, x[1]);
        spill(0x157b52, g[esi]);
        load(0x157b54, sp+12);
        trig(false);
        spill(0x157b5a, g[esi]+4);
    }

    void advance(Word pc, Word at) {
        f.store(pc, g[ecx]+4, g[eax]);
        g[eax] = flags.right(g[eax], 16, 4, false);
        flags.logic(g[eax], 4);
        f.store(pc+8, at, g[eax]);
    }
    void random_value(Word pc, Word at) {
        st.push(static_cast<long double>(std::bit_cast<std::int32_t>(f.read(pc, at))));
        if (flags.sf != flags.of)
            st.st(0) = fp::add(st.st(0), extend(f.read(pc+6, 0x46a0c8)));
    }
    // Two draws on the secondary stream. Preserve the exact point of
    // the second seed update relative to the extended interval product.
    void sample(Word sp) {
        const Word slot = sp+0x34;
        g[eax] = f.read(0x157b5d, g[ecx]+4);
        const Fields range(s.memory, g[esi]+0x48, 8);
        st.push(extend(f.field(0x157b60, range, 4)));
        st.push(extend(f.field(0x157b63, range, 0)));
        g[eax] = flags.plus(flags.product(g[eax], 1664525u), 1013904223u, 4);
        advance(0x157b71, slot);
        random_value(0x157b7d, slot);
        st.st(0) = fp::mul(st.st(0), extend(f.read(0x157b89, inverse_range)));
        g[eax] = f.read(0x157b8f, g[ecx]+4);
        std::swap(st.st(0), st.st(2));
        g[eax] = flags.product(g[eax], 1664525u);
        st.st(0) = fp::sub(st.st(0), st.st(1));
        st.st(2) = fp::mul(st.st(2), st.st(0));
        st.pop();
        g[eax] = flags.plus(g[eax], 1013904223u, 4);
        std::swap(st.st(0), st.st(1));
        f.store(0x157ba5, g[ecx]+4, g[eax]);
        g[eax] = flags.right(g[eax], 16, 4, false);
        flags.logic(g[eax], 4);
        st.st(0) = fp::add(st.st(0), st.st(1));
        f.store(0x157baf, slot, g[eax]);
        spill(0x157bb3, sp+0x10);
        st.pop();
        random_value(0x157bb9, slot);
        g[eax] = f.read(0x157bc5, basis);
        st.st(0) = fp::mul(st.st(0), extend(f.read(0x157bca, inverse_range)));
    }

    void perpendicular(Word sp) {
        const Fields axis(s.memory, g[esi], sizeof(Direction));
        const Fields reference(s.memory, g[eax], sizeof(Direction));
        x[0] = component(axis, 0x157bd0, 0);
        x[0] = mul_ss(x[0], component(reference, 0x157bd4, 4));
        x[1] = component(axis, 0x157bd9, 4);
        x[1] = mul_ss(x[1], component(reference, 0x157bde, 0));
        x[2] = component(reference, 0x157be2, 8);
        x[2] = mul_ss(x[2], component(axis, 0x157be7, 0));
        x[3] = component(reference, 0x157beb, 4);
        x[3] = mul_ss(x[3], component(axis, 0x157bf0, 8));
        x[0] = _mm_sub_ss(x[0], x[1]);
        x[1] = component(reference, 0x157bf9, 0);
        x[1] = mul_ss(x[1], component(axis, 0x157bfd, 8));
        x[1] = _mm_sub_ss(x[1], x[2]);
        x[2] = component(reference, 0x157c06, 8);
        x[2] = mul_ss(x[2], component(axis, 0x157c0b, 4));
        st.st(0) = fp::mul(st.st(0), extend(f.read(0x157c10, revolution)));
        g[edi] = g[esi]+12;
        x[2] = _mm_sub_ss(x[2], x[3]);
        spill(0x157c1d, sp+0x34);
        g[eax] = g[edi];
        f.write_scalar(0x157c23, g[edi], x[2]);
        f.write_scalar(0x157c27, g[edi]+4, x[1]);
        f.write_scalar(0x157c2c, g[edi]+8, x[0]);
        call(0x157c31, 0x30bd0);
    }

    // Rodrigues' formula, in TU1.5's scalar order. The normalized
    // perpendicular may have a small nonzero projection onto the axis.
    void rotate(Word sp) {
        load(0x157c36, sp+0x34);
        trig(false);
        {
            const Fields axis(s.memory, g[esi], sizeof(Direction));
            const Fields normal(s.memory, g[edi], sizeof(Direction));
            x[1] = component(normal, 0x157c3c, 4);
            x[1] = mul_ss(x[1], component(axis, 0x157c41, 4));
            x[0] = component(normal, 0x157c46, 8);
            x[0] = mul_ss(x[0], component(axis, 0x157c4b, 8));
            x[2] = component(normal, 0x157c50, 0);
            x[2] = mul_ss(x[2], component(axis, 0x157c54, 8));
            x[4] = component(normal, 0x157c59, 4);
            x[4] = mul_ss(x[4], component(axis, 0x157c5e, 0));
            x[5] = component(axis, 0x157c62, 0);
            x[6] = component(normal, 0x157c66, 4);
            x[6] = mul_ss(x[6], component(axis, 0x157c6b, 8));
            x[0] = moves::add_ss(x[0], x[1]);
            x[1] = component(axis, 0x157c74, 0);
            x[1] = mul_ss(x[1], component(normal, 0x157c78, 0));
            x[0] = moves::add_ss(x[0], x[1]);
        }
        x[1] = f.scalar(0x157c80, one);
        spill(0x157c88, sp+12);
        load(0x157c8c, sp+0x34);
        trig(true);
        spill(0x157c92, sp+0x34);
        x[3] = f.scalar(0x157c96, sp+0x34);
        x[1] = _mm_sub_ss(x[1], x[3]);
        x[0] = mul_ss(x[0], x[1]);
        {
            const Fields axis(s.memory, g[esi], sizeof(Direction));
            const Fields normal(s.memory, g[edi], sizeof(Direction));
            x[1] = component(normal, 0x157ca4, 8);
            x[1] = mul_ss(x[1], component(axis, 0x157ca9, 0));
            x[1] = _mm_sub_ss(x[1], x[2]);
            x[2] = component(axis, 0x157cb1, 4);
            x[2] = mul_ss(x[2], component(normal, 0x157cb6, 0));
            x[2] = _mm_sub_ss(x[2], x[4]);
            x[4] = component(normal, 0x157cbe, 0);
            x[5] = mul_ss(x[5], x[0]);
            x[4] = mul_ss(x[4], x[3]);
            x[5] = moves::add_ss(x[5], x[4]);
            x[4] = component(normal, 0x157cce, 8);
            x[4] = mul_ss(x[4], component(axis, 0x157cd3, 4));
            x[6] = _mm_sub_ss(x[6], x[4]);
        }
        x[4] = f.scalar(0x157cdc, sp+12);
        x[6] = mul_ss(x[6], x[4]);
        x[5] = _mm_sub_ss(x[5], x[6]);
        x[6] = f.scalar(0x157cea, g[edi]+4);
        f.write_scalar(0x157cef, g[edi], x[5]);
        x[5] = f.scalar(0x157cf3, g[esi]+4);
        x[5] = mul_ss(x[5], x[0]);
        x[6] = mul_ss(x[6], x[3]);
        x[5] = moves::add_ss(x[5], x[6]);
        x[1] = mul_ss(x[1], x[4]);
        x[5] = _mm_sub_ss(x[5], x[1]);
        f.write_scalar(0x157d0c, g[edi]+4, x[5]);
        x[0] = mul_ss(x[0], f.scalar(0x157d11, g[esi]+8));
        x[1] = f.scalar(0x157d16, g[edi]+8);
        x[1] = mul_ss(x[1], x[3]);
        x[0] = moves::add_ss(x[0], x[1]);
        x[2] = mul_ss(x[2], x[4]);
        x[0] = _mm_sub_ss(x[0], x[2]);
        f.write_scalar(0x157d2b, g[edi]+8, x[0]);
    }

    void scale(Word sp) {
        x[1] = f.scalar(0x157d30, g[edi]);
        x[0] = f.scalar(0x157d34, sp+0x10);
        x[1] = mul_ss(x[1], x[0]);
        f.write_scalar(0x157d3e, g[edi], x[1]);
        x[1] = mul_ss(f.scalar(0x157d42, g[edi]+4), x[0]);
        f.write_scalar(0x157d4b, g[edi]+4, x[1]);
        x[1] = mul_ss(f.scalar(0x157d50, g[edi]+8), x[0]);
        f.write_scalar(0x157d59, g[edi]+8, x[1]);
        const Word active = g[esi]+0x88;
        const Word bits = f.read(0x157d5e, active, 1);
        f.store(0x157d5e, active, flags.logic(bits | 2, 1), 1);
    }

    Word run() {
        g[esp] = flags.minus(g[esp], 0x24, 4);
        f.push(0x157923, g[ebx]);
        f.push(0x157924, g[ebp]);
        g[ebp] = f.read(0x157925, clock);
        f.push(0x15792b, g[edi]);
        g[edi] = g[ecx];
        if (selected(g[esp])) {
            project(g[esp]);
            if (normalized(0x1579eb, g[esp]+0x18) && normalized(0x157a1f, g[esp]+0x24)) {
                angle(g[esp]);
                install(g[esp]);
                sample(g[esp]);
                perpendicular(g[esp]);
                rotate(g[esp]);
                scale(g[esp]);
            }
        }
        const Fields stack(s.memory, g[esp], 0x34);
        g[edi] = f.pop(0x157d65, stack);
        g[ebp] = f.pop(0x157d66, stack);
        g[ebx] = f.pop(0x157d67, stack);
        return f.finish(0x157d6b, 0x24, 4, stack);
    }
};
} // namespace halo2::native_update_common::actions
