#pragma once

#include "physics/runtime/native_tu15_frame_world_queries_boundary.hpp"

namespace halo2::native_frame_decals {
using namespace native_frame_world_queries;
using sse::bits;

inline bool reference_mode() {
    static const bool value = [] {
        const auto *p = std::getenv("HALO2_REFERENCE_FRAME_DECALS");
        return p && *p;
    }();
    return value;
}

template<class State> struct Frame : Queries<State> {
    using Base = Queries<State>;
    using Base::s;
    using Base::gp;
    using Base::flags;
    using Base::at;
    using Base::read;
    using Base::store;
    using Base::push;
    using Base::pop;
    using Base::finish;
    using Base::call;
    using Base::equal;
    using Base::test;

    Word byte(Word site, Word address) { return this->template read<Byte>(site, address); }
    Word half(Word site, Word address) { return this->template read<Half>(site, address); }
    static Word extend(Word value) {
        return Word(std::int32_t(std::bit_cast<std::int16_t>(Half(value))));
    }
    Word signed_half(Word site, Word address) { return extend(half(site, address)); }
    void low(unsigned reg, Word value) { s.set(reg, value, 1, 0); }
    bool less() const { return flags.sf != flags.of; }
    bool greater() const { return !flags.zf && !less(); }

    // The scalar instructions preserve upper lanes on register arithmetic
    // and zero those lanes on loads. Operand order matters for two NaNs.
    __m128 scalar(Word site, Word address) { return sse::scalar(read(site, address)); }
    static __m128 add(__m128 a, __m128 b) {
        return _mm_move_ss(a, sse::scalar(sse::add(bits(a), bits(b))));
    }
    static __m128 sub(__m128 a, __m128 b) {
        return _mm_move_ss(a, sse::scalar(sse::subtract(bits(a), bits(b))));
    }
    static __m128 mul(__m128 a, __m128 b) {
        return _mm_move_ss(a, sse::scalar(sse::multiply(bits(a), bits(b))));
    }
    static __m128 div(__m128 a, __m128 b) {
        return _mm_move_ss(a, sse::scalar(sse::divide(bits(a), bits(b))));
    }
    static __m128 add_packed(__m128 a, __m128 b) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        asm volatile("addps %1,%0" : "+x"(a) : "x"(b));
        return a;
#else
        return _mm_add_ps(a, b);
#endif
    }
    bool above(__m128 a, __m128 b) {
        flags.scalar_compare(a, b, false);
        return !flags.cf && !flags.zf;
    }
    bool different(__m128 a, __m128 b) {
        flags.scalar_compare(a, b, true);
        return capture_comparison();
    }
    bool capture_comparison() {
        s.set(0, flags.bits() | 2u, 1, 8);
        flags.logic((gp[0] >> 8) & 0x44, 1);
        return flags.pf;
    }
    static __m128 convert(__m128 target, Word value) {
        return _mm_cvtsi32_ss(target, physics_step_detail::si(value));
    }
    __m128 vector(Word site, Word address) {
        at(site);
        if (const auto v = ordinary<std::array<Word, 4>>(s.memory, address))
            return std::bit_cast<__m128>(*v);
        return physics_step_detail::v(s.memory, address);
    }
    void publish(Word site, Word address, __m128 value) {
        physics_step_detail::vw(s.memory, s.observe, at(site), address, value);
    }
    long double real(Word site, Word address) {
        return physics_step_detail::ext(physics_step_detail::f(read(site, address)));
    }
    void round_top(Word site, Word address) {
        at(site);
        store(site, address, physics_step_detail::u(physics_step_detail::spill(s.fp.st(0))));
    }
    void spill(Word site, Word address) {
        round_top(site, address);
        s.fp.pop();
    }
    void accumulate() {
        s.fp.st(1) = physics_step_detail::add(s.fp.st(1), s.fp.st(0));
        s.fp.pop();
    }

    // REP STOSD completes each word separately, including a possible
    // descending address sequence and a fault partway through a fill.
    void fill(Word site) {
        auto &count = gp[1], &dest = gp[7];
        while (count) {
            store(site, dest, gp[0]);
            dest += (s.other_flags & 1024) ? Word(-4) : 4u;
            --count;
        }
    }

    void clear_object();
    void create_event();
    void shape_bounds();
    void traverse();
    void radial();
    void collect();
    void project();
    void request();
    void nearby();
    bool axis_search();
    using Trig = long double (*)(long double, std::uint16_t &);
    void placement(Trig cosine, Trig sine);
    bool history();
    bool texture();
    void orientation(Trig cosine, Trig sine);
    void random_axis(Trig cosine, Trig sine);
    void direction();
    void write_basis();
    void clip(Trig cosine, Trig sine);
    void group_planes();
    void select_edge();
    bool rotate(Trig cosine, Trig sine);
    void publish_geometry();
    void prepare_vertices();
    void write_record();
    void write_pages();
    void transform_page();
};

template<Word first, Word last, class State, class Method>
Word run(State &s, typename Frame<State>::Child child, Method method) {
    Frame<State> frame{{s, child, first, last, 0}};
    if (reference_mode() || !frame.admit()) return none;
    try {
        method(frame);
        return 0;
    } catch (Resume resume) {
        return resume.pc;
    }
}
} // namespace halo2::native_frame_decals
