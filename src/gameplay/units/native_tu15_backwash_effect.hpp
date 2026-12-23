#pragma once

#include "gameplay/units/native_tu15_effect_runtime_call.hpp"
#include "physics/runtime/native_tu15_frame_query_ray.hpp"

namespace halo2::native_backwash_effect {
using namespace native_object_tick_detail::boundary;
using native_effect_runtime::Word;
using native_effect_runtime::product;
using native_effect_runtime::sum;
namespace fp = physics_world_runtime_detail;

struct Ray {
    Word origin, direction;
};

struct Record {
    Word address{}, size{};
};

constexpr Word vertex_start = 8, edge_start = 0x2008, surface_start = 0x4c08;
constexpr Word vertex_stride = 32, edge_stride = 44, surface_stride = 108;
constexpr Word one = 0x46a0d0, zero = 0x46a0e8, epsilon = 0x46a0ec;
constexpr Word projection_axes = 0x44ac8c;

// The feature list lives in the caller's collision workspace. Results and
// temporaries can overlap its records. Borrow a group only up to the next
// write or service and perform each original read at its point of use.
template<class Base> struct Query : Base {
    using Base::Base;
    using Base::s;
    using Base::gp;
    using Base::flags;
    using Base::at;
    using Base::read;
    using Base::load;
    using Base::store;
    using Base::scalar;
    using Base::slot;
    using Base::local;
    using Base::save;
    using Base::spill;
    using Base::write_scalar;
    using Base::word;
    using Base::byte;
    using Base::child;
    using Base::finish;
    using Base::push;
    using Base::pop;
    using Base::above;
    using Base::less;
    using Base::signed_short;
    using Base::extended;
    using Base::compare_pop;
    using Base::discard;
    using Base::single;

    struct Inputs {
        Query& frame;
        struct Row {
            Record range;
            const std::byte* bytes{};
        };
        Row feature, origin, ray;
        bool direct;

        bool bind(Row& row) {
            const auto [address, size] = row.range;
            if (!size) return true;
            if (address > 0xffffffffu - (size - 1)) return false;
            const auto& bank = frame.s.memory;
            if (auto* page = bank.direct_page(address, size))
                row.bytes = page->bytes + (address & 4095u);
            else if (const auto view = bank.try_read_view(address, size); view && view->size() == size)
                row.bytes = view->data();
            if (!row.bytes) return false;
            if (frame.cursor) {
                const auto data = reinterpret_cast<std::uintptr_t>(row.bytes);
                const auto cursor = reinterpret_cast<std::uintptr_t>(frame.cursor);
                if (cursor < data + size && data < cursor + sizeof(Word)) return false;
            }
            return true;
        }
        Inputs(Query& q, Record a, Record b, Record c = {})
            : frame(q), feature{a}, origin{b}, ray{c}, direct(bind(feature) && bind(origin) && bind(ray)) {}
        Word bits(Word site, const Row& row, Word offset) const {
            if (!direct || row.range.size < 4 || offset > row.range.size - 4)
                return frame.load(site, row.range.address + offset);
            frame.at(site);
            Word value;
            std::memcpy(&value, row.bytes + offset, sizeof(value));
            return value;
        }
        __m128 real(Word site, const Row& row, Word offset) const {
            return _mm_set_ss(std::bit_cast<float>(bits(site, row, offset)));
        }
        long double exact(Word site, const Row& row, Word offset) const {
            return fp::ext(std::bit_cast<float>(bits(site, row, offset)));
        }
    };

    // UCOMISS followed by LAHF and TEST AH,44h. An unordered value
    // continues on the same path as a nonzero one. AH survives a miss.
    bool distinct(__m128 a, __m128 b) {
        flags.scalar_compare(a, b, true);
        const Word ah = (flags.bits() | 2u) & 255u;
        gp[eax] = (gp[eax] & 0xffff00ffu) | (ah << 8);
        flags.logic(ah & 0x44u, 1);
        return flags.pf;
    }

    // The normalization owner is a real child. Reread the feature and
    // output addresses after return, including the two different defaults
    // for a zero-length vector. Both paths publish a full plane equation.
    template<bool Edge> void normal_plane() {
        native_frame_query_ray::Arguments::service(&s);
        child(Edge ? 0x24f95a : 0x24f5fe, 0x30bd0);
        auto& v = s.xmm;
        v[1] = v[0];
        v[0] = _mm_setzero_ps();
        if (!distinct(v[1], v[0])) {
            if constexpr (Edge) {
                v[1] = scalar(0x24f96e, one);
                write_scalar(0x24f976, gp[edi], v[1]);
                write_scalar(0x24f97a, gp[edi] + 4, v[0]);
                write_scalar(0x24f97f, gp[edi] + 8, v[0]);
            } else {
                write_scalar(0x24f612, gp[edi], v[0]);
                write_scalar(0x24f616, gp[edi] + 4, v[0]);
                v[0] = scalar(0x24f61b, one);
                write_scalar(0x24f623, gp[edi] + 8, v[0]);
            }
        }
        constexpr Word pc = Edge ? 0x24f984 : 0x24f628;
        constexpr Word radius = Edge ? 0x28 : 0x1c;
        {
            const Inputs src(*this, {gp[esi], radius + 4}, {gp[edi], 12});
            v[0] = src.real(pc, src.feature, 24);
            v[0] = product(v[0], src.real(pc + 5, src.origin, 8));
            v[1] = src.real(pc + 10, src.feature, 20);
            v[1] = product(v[1], src.real(pc + 15, src.origin, 4));
            v[0] = sum(v[0], v[1]);
            v[1] = src.real(pc + 24, src.feature, 16);
            v[1] = product(v[1], src.real(pc + 29, src.origin, 0));
            v[0] = sum(v[0], v[1]);
            v[0] = sum(v[0], src.real(pc + 37, src.feature, radius));
        }
        write_scalar(pc + 42, gp[edi] + 12, v[0]);
        set_low_byte(gp[eax], Edge ? 1u : low_byte(gp[ebx]));
    }

    // 24F4B0. The sphere quadratic is evaluated in single precision.
    // Compare the unrounded x87 numerator with the squared segment length
    // even though the subsequent division consumes its rounded spill.
    bool sphere_entry(const Ray& ray, __m128 dx, __m128 dy, __m128 dz) {
        auto& v = s.xmm;
        {
            const Inputs src(*this, {ray.direction, 12}, {});
            v[2] = src.real(0x24f517, src.feature, 0);
            v[2] = product(v[2], dx);
            v[6] = dz;
            v[6] = product(v[6], src.real(0x24f522, src.feature, 8));
            v[2] = sum(v[2], v[6]);
            v[6] = dy;
            v[6] = product(v[6], src.real(0x24f52e, src.feature, 4));
            v[2] = sum(v[2], v[6]);
        }
        const bool approaching = above(v[2], v[0]);
        spill(0x24f53a, 8, v[2]);
        if (!approaching) return false;
        {
            const Inputs src(*this, {ray.direction, 12}, {});
            v[6] = src.real(0x24f546, src.feature, 8);
            v[0] = src.real(0x24f54b, src.feature, 4);
            v[7] = product(v[6], v[6]);
            v[6] = src.real(0x24f557, src.feature, 0);
        }
        v[0] = sum(product(v[0], v[0]), v[7]);
        v[7] = product(v[6], v[6]);
        v[0] = sum(v[0], v[7]);
        v[6] = v[0];
        v[2] = product(v[2], v[2]);
        v[6] = product(v[6], v[1]);
        v[2] = _mm_sub_ss(v[2], v[6]);
        flags.scalar_compare(v[2], scalar(0x24f57d, zero), false);
        spill(0x24f584, 12, v[0]);
        spill(0x24f58a, 20, v[2]);
        if (flags.cf) return false;
        auto& fp_stack = s.fp;
        fp_stack.push(extended(0x24f596, gp[esp] + 20));
        fp_stack.st(0) = fp::root(fp_stack.st(0));
        fp_stack.st(0) = fp::sub(extended(0x24f59c, gp[esp] + 8), fp_stack.st(0));
        single(0x24f5a0, gp[esp] + 20, false);
        fp_stack.push(extended(0x24f5a4, gp[esp] + 12));
        compare_pop(0x24f5a8);
        discard(0x24f5aa);
        if (flags.cf) return false;
        v[1] = _mm_div_ss(local(0x24f5b2, 20), v[0]);
        write_scalar(0x24f5bc, gp[ebp], v[1]);
        return true;
    }

    void vertex(const Ray& ray, Word feature) {
        auto& v = s.xmm;
        auto& dx = v[3];
        auto& dy = v[4];
        auto& dz = v[5];
        {
            const Inputs src(*this, {feature, vertex_stride}, {ray.origin, 12});
            dx = src.real(0x24f4b0, src.feature, 16);
            dx = _mm_sub_ss(dx, src.real(0x24f4b5, src.origin, 0));
            dz = src.real(0x24f4b9, src.feature, 24);
            dz = _mm_sub_ss(dz, src.real(0x24f4be, src.origin, 8));
            dy = src.real(0x24f4c3, src.feature, 20);
            dy = _mm_sub_ss(dy, src.real(0x24f4c8, src.origin, 4));
            v[0] = src.real(0x24f4cd, src.feature, 28);
        }
        v[1] = product(dz, dz);
        v[2] = product(dx, dx);
        v[1] = sum(v[1], v[2]);
        gp[esp] = flags.minus(gp[esp], 8, 4);
        v[2] = product(dy, dy);
        v[1] = sum(v[1], v[2]);
        v[2] = product(v[0], v[0]);
        v[0] = _mm_setzero_ps();
        push(0x24f4fc, gp[ebx]);
        set_low_byte(gp[eax], flags.logic(0, 1));
        v[1] = _mm_sub_ss(v[1], v[2]);
        flags.scalar_compare(v[0], v[1], false);
        push(0x24f506, gp[ebp]);
        gp[ebp] = slot(0x24f507, 20);
        const bool inside = !flags.cf;
        if (inside) write_scalar(0x24f50d, gp[ebp], v[0]);
        if (inside || sphere_entry(ray, dx, dy, dz)) {
            v[6] = scalar(0x24f5c1, gp[ebp]);
            v[0] = scalar(0x24f5c6, ray.direction);
            v[1] = scalar(0x24f5ca, ray.direction + 4);
            v[2] = scalar(0x24f5cf, ray.direction + 8);
            v[0] = product(v[0], v[6]);
            v[1] = product(v[1], v[6]);
            v[2] = product(v[2], v[6]);
            v[0] = _mm_sub_ss(v[0], dx);
            v[1] = _mm_sub_ss(v[1], dy);
            v[2] = _mm_sub_ss(v[2], dz);
            gp[eax] = gp[edi];
            set_low_byte(gp[ebx], 1);
            write_scalar(0x24f5f0, gp[edi], v[0]);
            write_scalar(0x24f5f4, gp[edi] + 4, v[1]);
            write_scalar(0x24f5f9, gp[edi] + 8, v[2]);
            normal_plane<false>();
        }
        gp[ebp] = pop(0x24f659);
        gp[ebx] = pop(0x24f65a);
        gp[esp] = flags.plus(gp[esp], 8, 4);
        finish(0x24f65e, 4);
    }

    // 24F670. Solve for the interval inside the infinite cylinder, then
    // intersect it with the interval projected onto the finite edge.
    bool edge_interval(const Ray& ray, Word feature) {
        auto& v = s.xmm;
        auto& along = v[0];
        auto& offset = v[1];
        auto& denominator = v[2];
        auto& length = v[3];
        gp[esp] = flags.minus(gp[esp], 16, 4);
        {
            const Inputs src(*this, {feature, edge_stride}, {ray.direction, 12});
            v[1] = src.real(0x24f673, src.feature, 32);
            v[0] = src.real(0x24f678, src.feature, 36);
            v[3] = src.real(0x24f67d, src.feature, 28);
            v[4] = src.real(0x24f682, src.origin, 4);
            v[2] = product(v[1], v[1]);
            v[1] = product(v[0], v[0]);
            along = product(v[0], src.real(0x24f695, src.origin, 8));
            length = sum(product(length, length), v[2]);
            v[2] = src.real(0x24f6a2, src.origin, 0);
            length = sum(length, v[1]);
            v[1] = src.real(0x24f6aa, src.feature, 32);
            v[1] = product(v[1], src.real(0x24f6af, src.origin, 4));
            along = sum(along, v[1]);
            v[1] = src.real(0x24f6b8, src.feature, 28);
            v[1] = product(v[1], src.real(0x24f6bd, src.origin, 0));
            along = sum(along, v[1]);
            v[1] = src.real(0x24f6c5, src.origin, 8);
        }
        v[2] = product(v[2], v[2]);
        v[5] = product(v[4], v[4]);
        v[2] = sum(v[2], v[5]);
        v[4] = product(v[1], v[1]);
        v[2] = sum(v[2], v[4]);
        denominator = product(v[2], length);
        v[1] = product(along, along);
        denominator = _mm_sub_ss(denominator, v[1]);
        if (!distinct(denominator, scalar(0x24f6f3, zero))) return false;
        {
            const Inputs src(*this, {feature, edge_stride}, {ray.origin, 12}, {ray.direction, 12});
            v[4] = src.real(0x24f704, src.origin, 8);
            v[4] = _mm_sub_ss(v[4], src.real(0x24f709, src.feature, 24));
            offset = src.real(0x24f70e, src.feature, 36);
            v[6] = src.real(0x24f713, src.origin, 4);
            v[6] = _mm_sub_ss(v[6], src.real(0x24f718, src.feature, 20));
            v[7] = src.real(0x24f71d, src.ray, 4);
            v[5] = src.real(0x24f722, src.origin, 0);
            v[5] = _mm_sub_ss(v[5], src.real(0x24f726, src.feature, 16));
        }
        v[7] = product(v[7], v[6]);
        spill(0x24f72f, 8, v[6]);
        offset = product(offset, v[4]);
        spill(0x24f739, 12, v[4]);
        v[4] = scalar(0x24f73f, feature + 32);
        v[4] = product(v[4], v[6]);
        v[6] = scalar(0x24f748, ray.direction);
        v[6] = product(v[6], v[5]);
        v[7] = sum(v[7], v[6]);
        v[6] = scalar(0x24f754, ray.direction + 8);
        spill(0x24f759, 4, v[5]);
        offset = sum(offset, v[4]);
        v[4] = scalar(0x24f763, feature + 28);
        v[4] = product(v[4], v[5]);
        v[5] = local(0x24f76c, 12);
        v[6] = product(v[6], v[5]);
        v[7] = product(sum(v[7], v[6]), length);
        offset = sum(offset, v[4]);
        auto& linear = v[4];
        linear = _mm_sub_ss(product(offset, along), v[7]);
        v[6] = product(linear, linear);
        spill(0x24f794, 0, v[6]);
        v[6] = product(v[5], v[5]);
        v[5] = local(0x24f7a0, 8);
        v[7] = product(v[5], v[5]);
        v[5] = local(0x24f7ad, 4);
        v[6] = sum(v[6], v[7]);
        v[7] = product(v[5], v[5]);
        v[5] = scalar(0x24f7be, feature + 40);
        v[6] = sum(v[6], v[7]);
        v[7] = product(v[5], v[5]);
        v[6] = _mm_sub_ss(v[6], v[7]);
        v[7] = _mm_setzero_ps();
        v[6] = product(v[6], length);
        v[5] = product(offset, offset);
        v[6] = _mm_sub_ss(v[6], v[5]);
        v[5] = local(0x24f7e4, 0);
        v[6] = product(v[6], denominator);
        v[5] = _mm_sub_ss(v[5], v[6]);
        const bool negative = above(v[7], v[5]);
        spill(0x24f7f4, 0, v[5]);
        if (negative) return false;
        s.fp.push(extended(0x24f7ff, gp[esp]));
        v[5] = scalar(0x24f802, one);
        s.fp.st(0) = fp::root(s.fp.st(0));
        v[5] = _mm_div_ss(v[5], denominator);
        auto& enter = v[2];
        enter = linear;
        single(0x24f813, gp[esp]);
        v[6] = local(0x24f816, 0);
        enter = _mm_sub_ss(enter, v[6]);
        v[6] = sum(v[6], linear);
        v[4] = scalar(0x24f823, one);
        enter = product(enter, v[5]);
        const bool past_end = above(enter, v[4]);
        v[6] = product(v[6], v[5]);
        spill(0x24f836, 0, v[6]);
        if (past_end || above(v[7], v[6])) return false;
        if (above(v[7], enter)) enter = v[7];
        if (above(v[6], v[4])) spill(0x24f84f, 0, v[4]);

        // Perpendicular rays have a constant projection on the edge.
        if (!distinct(along, v[7]))
            return !above(v[7], offset) && !above(offset, length);
        const bool forward = above(along, v[7]);
        v[4] = _mm_div_ss(v[4], along);
        v[5] = product(v[4], offset);
        v[6] = _mm_sub_ss(v[7], v[5]);
        v[5] = product(_mm_sub_ss(length, offset), v[4]);
        const auto near_end = forward ? v[6] : v[5];
        const auto far_end = forward ? v[5] : v[6];
        if (above(near_end, enter)) enter = near_end;
        v[0] = local(forward ? 0x24f887 : 0x24f89e, 0);
        if (above(v[0], far_end)) v[0] = far_end;
        return !above(enter, v[0]);
    }

    void edge(const Ray& ray, Word feature) {
        auto& v = s.xmm;
        if (!edge_interval(ray, feature)) {
            set_low_byte(gp[eax], flags.logic(0, 1));
            gp[esp] = flags.plus(gp[esp], 16, 4);
            return finish(0x24f8b5, 4);
        }
        gp[eax] = slot(0x24f8c2, 20);
        write_scalar(0x24f8c6, gp[eax], v[2]);
        // Evaluate the contact point relative to the edge origin, then
        // subtract its projection along the axis to get the radial normal.
        {
            const Inputs src(*this, {feature, edge_stride}, {ray.direction, 12}, {gp[esp], 16});
            v[0] = src.real(0x24f8ca, src.origin, 0);
            v[1] = src.real(0x24f8ce, src.origin, 4);
            v[4] = src.real(0x24f8d3, src.origin, 8);
            v[5] = src.real(0x24f8d8, src.feature, 36);
            v[0] = product(v[0], v[2]);
            v[0] = sum(v[0], src.real(0x24f8e1, src.ray, 4));
            v[1] = product(v[1], v[2]);
            v[1] = sum(v[1], src.real(0x24f8eb, src.ray, 8));
            v[4] = product(v[4], v[2]);
            v[2] = src.real(0x24f8f5, src.feature, 32);
            v[4] = sum(v[4], src.real(0x24f8fa, src.ray, 12));
            v[2] = product(v[2], v[1]);
            v[5] = sum(product(v[5], v[4]), v[2]);
            v[2] = v[0];
            v[2] = product(v[2], src.real(0x24f90f, src.feature, 28));
            v[5] = _mm_div_ss(sum(v[5], v[2]), v[3]);
            v[3] = src.real(0x24f91c, src.feature, 28);
        }
        v[2] = _mm_sub_ss(v[7], v[5]);
        v[3] = sum(product(v[3], v[2]), v[0]);
        write_scalar(0x24f930, gp[edi], v[3]);
        v[0] = scalar(0x24f934, feature + 32);
        v[0] = sum(product(v[0], v[2]), v[1]);
        write_scalar(0x24f941, gp[edi] + 4, v[0]);
        v[0] = scalar(0x24f946, feature + 36);
        v[0] = sum(product(v[0], v[2]), v[4]);
        gp[eax] = gp[edi];
        write_scalar(0x24f955, gp[edi] + 8, v[0]);
        normal_plane<true>();
        gp[esp] = flags.plus(gp[esp], 16, 4);
        finish(0x24f9b8, 4);
    }

    // 24F9C0. The direction dot product is extended, while the distance
    // of the origin from the same plane is single precision. The near-
    // parallel decision precedes rounding the dot for the projection.
    bool slab(const Ray& ray, Word feature) {
        auto& v = s.xmm;
        auto& fpu = s.fp;
        auto& height = v[0];
        auto& travel = v[4];
        auto& leave = v[3];
        gp[esp] = flags.minus(gp[esp], 40, 4);
        {
            const Inputs src(*this, {feature, surface_stride}, {ray.origin, 12}, {ray.direction, 12});
            fpu.push(src.exact(0x24f9c3, src.feature, 24));
            height = src.real(0x24f9c6, src.feature, 20);
            fpu.st(0) = fp::mul(fpu.st(0), src.exact(0x24f9cb, src.ray, 8));
            height = product(height, src.real(0x24f9ce, src.origin, 4));
            fpu.push(src.exact(0x24f9d3, src.feature, 20));
            v[1] = src.real(0x24f9d6, src.feature, 24);
            fpu.st(0) = fp::mul(fpu.st(0), src.exact(0x24f9db, src.ray, 4));
            v[1] = product(v[1], src.real(0x24f9de, src.origin, 8));
        }
        v[5] = _mm_setzero_ps();
        leave = scalar(0x24f9e6, one);
        fpu.st(1) = fp::add(fpu.st(1), fpu.st(0));
        fpu.pop();
        height = sum(height, v[1]);
        fpu.push(extended(0x24f9f4, ray.direction));
        v[1] = scalar(0x24f9f6, ray.origin);
        fpu.st(0) = fp::mul(fpu.st(0), extended(0x24f9fa, feature + 16));
        v[1] = product(v[1], scalar(0x24f9fd, feature + 16));
        push(0x24fa02, gp[ebp]);
        gp[ebp] = slot(0x24fa03, 52);
        fpu.st(1) = fp::add(fpu.st(1), fpu.st(0));
        fpu.pop();
        height = sum(height, v[1]);
        height = _mm_sub_ss(height, scalar(0x24fa0d, feature + 28));
        spill(0x24fa12, 52, v[5]);
        single(0x24fa18, gp[esp] + 8, false);
        spill(0x24fa1c, 4, leave);
        travel = local(0x24fa22, 8);
        fpu.st(0) = std::fabs(fpu.st(0));
        fpu.push(extended(0x24fa2a, epsilon));
        compare_pop(0x24fa30);
        discard(0x24fa32);
        if (!flags.cf && !flags.zf) {
            if (above(v[5], height)) return false;
            flags.scalar_compare(height, scalar(0x24faaa, feature + 32), false);
            return flags.cf;
        }
        const bool forward = above(travel, v[5]);
        v[1] = _mm_div_ss(leave, travel);
        v[6] = product(v[1], height);
        v[2] = _mm_sub_ss(v[5], v[6]);
        v[6] = height;
        v[6] = _mm_sub_ss(v[6], scalar(0x24fa51, feature + 32));
        v[6] = product(v[6], v[1]);
        v[1] = _mm_sub_ss(v[5], v[6]);
        const auto enter_bound = forward ? v[2] : v[1];
        const auto leave_bound = forward ? v[1] : v[2];
        if (above(enter_bound, v[5])) spill(forward ? 0x24fa68 : 0x24fa7d, 52, enter_bound);
        if (above(leave, leave_bound)) {
            leave = leave_bound;
            spill(0x24fa8b, 4, leave);
        }
        v[1] = local(0x24fa91, 52);
        return !above(v[1], leave);
    }

    void project(const Ray& ray, Word feature) {
        auto& v = s.xmm;
        v[1] = _mm_sub_ss(v[5], v[0]);
        v[0] = scalar(0x24fab7, feature + 16);
        v[0] = product(v[0], v[1]);
        v[0] = sum(v[0], scalar(0x24fac0, ray.origin));
        spill(0x24fac4, 20, v[0]);
        v[0] = scalar(0x24faca, feature + 20);
        v[0] = product(v[0], v[1]);
        v[0] = sum(v[0], scalar(0x24fad3, ray.origin + 4));
        spill(0x24fad8, 24, v[0]);
        v[0] = scalar(0x24fade, feature + 24);
        v[0] = product(v[0], v[1]);
        v[0] = sum(v[0], scalar(0x24fae7, ray.origin + 8));
        byte(edx, 0x24faec, feature + 38);
        spill(0x24faef, 28, v[0]);
        v[0] = _mm_sub_ss(v[5], v[4]);
        v[1] = v[0];
        v[1] = product(v[1], scalar(0x24faff, feature + 16));
        v[1] = sum(v[1], scalar(0x24fb04, ray.direction));
        spill(0x24fb08, 32, v[1]);
        v[1] = scalar(0x24fb0e, feature + 20);
        v[1] = product(v[1], v[0]);
        v[1] = sum(v[1], scalar(0x24fb17, ray.direction + 4));
        spill(0x24fb1c, 36, v[1]);
        v[1] = scalar(0x24fb22, feature + 24);
        v[1] = product(v[1], v[0]);
        v[1] = sum(v[1], scalar(0x24fb2b, ray.direction + 8));
        push(0x24fb30, gp[esi]);
        word(esi, read(0x24fb31, feature + 36, 2));
        push(0x24fb35, gp[edi]);

        // The table is indexed by dominant axis and sign. The original
        // reads each pair separately for the origin and the direction.
        const auto axes = [&](Word sign) {
            const Word axis = signed_short(gp[esi] & 0xffff);
            return flags.shift(3u * (sign + 2u * axis), 1, 4);
        };
        gp[edi] = low_byte(gp[edx]);
        gp[ecx] = axes(gp[edi]);
        gp[edi] = signed_short(read(0x24fb44, projection_axes + gp[ecx], 2));
        gp[ecx] = signed_short(read(0x24fb4b, projection_axes + gp[ecx] + 2, 2));
        v[0] = local(0x24fb52, 28 + gp[ecx] * 4);
        v[6] = local(0x24fb58, 28 + gp[edi] * 4);
        gp[edi] = load(0x24fb5e, feature + 40);
        gp[edx] = low_byte(gp[edx]);
        gp[ecx] = axes(gp[edx]);
        flags.logic(gp[edi], 4);
        gp[edx] = signed_short(read(0x24fb71, projection_axes + gp[ecx], 2));
        gp[ecx] = signed_short(read(0x24fb78, projection_axes + gp[ecx] + 2, 2));
        spill(0x24fb7f, 48, v[1]);
        spill(0x24fb85, 32, v[0]);
        v[0] = local(0x24fb8b, 40 + gp[edx] * 4);
        spill(0x24fb91, 20, v[0]);
        v[0] = local(0x24fb97, 40 + gp[ecx] * 4);
        spill(0x24fb9d, 24, v[0]);
    }

    bool clip_edge(Word polygon, Word vertex, Word count) {
        auto& v = s.xmm;
        auto& side = v[1];
        auto& across = v[3];
        v[7] = local(0x24fbb1, 24);
        side = local(0x24fbb7, 32);
        side = _mm_sub_ss(side, scalar(0x24fbbd, vertex + 4));
        flags.minus(gp[esi], count, 4);
        gp[edx] = !less();
        v[4] = v[6];
        v[4] = _mm_sub_ss(v[4], scalar(0x24fbcc, vertex));
        gp[edx] = flags.increment(gp[edx], 4, true);
        gp[edx] = flags.logic(gp[edx] & gp[esi], 4);
        const Word next = polygon + 8 * gp[edx];
        {
            const Inputs src(*this, {vertex, 8}, {next, 8}, {gp[esp] + 20, 4});
            v[0] = src.real(0x24fbd3, src.origin, 4);
            v[0] = _mm_sub_ss(v[0], src.real(0x24fbd9, src.feature, 4));
            v[2] = src.real(0x24fbde, src.origin, 0);
            v[2] = _mm_sub_ss(v[2], src.real(0x24fbe4, src.feature, 0));
            across = v[0];
            across = product(across, src.real(0x24fbeb, src.ray, 0));
        }
        v[7] = product(v[7], v[2]);
        across = _mm_sub_ss(across, v[7]);
        spill(0x24fbf9, 16, across);
        s.fp.push(extended(0x24fbff, gp[esp] + 16));
        side = product(side, v[2]);
        s.fp.st(0) = std::fabs(s.fp.st(0));
        v[0] = product(v[0], v[4]);
        s.fp.push(extended(0x24fc0d, epsilon));
        compare_pop(0x24fc13);
        discard(0x24fc15);
        side = _mm_sub_ss(side, v[0]);
        if (!flags.cf && !flags.zf) return !above(v[5], side);
        const bool entering = above(v[5], across);
        side = _mm_div_ss(side, across);
        if (entering) {
            if (above(side, local(0x24fc26, 60))) {
                v[0] = side;
                const bool crossed = above(v[0], local(0x24fc30, 12));
                spill(0x24fc35, 60, side);
                return !crossed;
            }
        } else {
            v[0] = local(0x24fc3d, 12);
            if (above(v[0], side)) spill(0x24fc48, 12, side);
        }
        v[0] = local(0x24fc4e, 60);
        return !above(v[0], local(0x24fc54, 12));
    }

    bool polygon(Word feature) {
        if (flags.zf || less()) return true;
        gp[esi] = 1;
        const Word start = feature + 44;
        gp[ecx] = start;
        do {
            if (!clip_edge(start, gp[ecx], gp[edi])) return false;
            gp[ecx] = flags.plus(gp[ecx], 8, 4);
            gp[esi] = flags.increment(gp[esi], 4, false);
            gp[edx] = gp[esi] - 1;
            flags.minus(gp[edx], gp[edi], 4);
        } while (less());
        return true;
    }

    void surface(const Ray& ray, Word feature) {
        auto& v = s.xmm;
        const bool hit_slab = slab(ray, feature);
        if (hit_slab) {
            project(ray, feature);
            const bool hit = polygon(feature);
            if (hit) {
                gp[ecx] = slot(0x24fc6f, 56);
                v[0] = local(0x24fc73, 60);
                write_scalar(0x24fc79, gp[ecx], v[0]);
                gp[ecx] = load(0x24fc7d, feature + 16);
                gp[edx] = gp[ebp];
                store(0x24fc82, gp[edx], 4, gp[ecx]);
                gp[ecx] = load(0x24fc84, feature + 20);
                store(0x24fc87, gp[edx] + 4, 4, gp[ecx]);
                gp[ecx] = load(0x24fc8a, feature + 24);
                store(0x24fc8d, gp[edx] + 8, 4, gp[ecx]);
                v[0] = scalar(0x24fc90, feature + 28);
                v[0] = sum(v[0], scalar(0x24fc95, feature + 32));
            }
            gp[edi] = pop(hit ? 0x24fc9a : 0x24fcaa);
            gp[esi] = pop(hit ? 0x24fc9b : 0x24fcab);
            if (hit) write_scalar(0x24fc9c, gp[ebp] + 12, v[0]);
            set_low_byte(gp[eax], hit ? 1u : flags.logic(0, 1));
            gp[ebp] = pop(hit ? 0x24fca3 : 0x24fcae);
            gp[esp] = flags.plus(gp[esp], 40, 4);
            return finish(hit ? 0x24fca7 : 0x24fcb2, 8);
        }
        set_low_byte(gp[eax], flags.logic(0, 1));
        gp[ebp] = pop(0x24fa9e);
        gp[esp] = flags.plus(gp[esp], 40, 4);
        finish(0x24faa2, 8);
    }

    // 24FCC0 searches the counted arrays in vertex, edge, surface order.
    // The closest record survives across arrays. Admission is strict both
    // for an earlier time and for a normal facing against the ray.
    using Arguments=native_frame_query_ray::Arguments;
    bool intersect(Word kind, Word index, Word features, Arguments& args) {
        switch (kind) {
        case 0:
            gp[ecx] = gp[esp] + 16;
            gp[eax] = flags.shift(index, 5, 4);
            push(0x24fd1f, gp[ecx]);
            gp[ecx] = args.load<2>(*this,0x24fd20,80);
            gp[esi] = features + vertex_start + gp[eax];
            gp[edx] = args.load<3>(*this,0x24fd28,84);
            gp[edi] = gp[esp] + 40;
            child(0x24fd30, 0x24f4b0);
            break;
        case 1:
            flags.minus(kind, 1, 2);
            gp[eax] = flags.product(index, edge_stride);
            gp[ecx] = gp[esp] + 16;
            push(0x24fd52, gp[ecx]);
            gp[ecx] = args.load<3>(*this,0x24fd53,84);
            gp[esi] = features + edge_start + gp[eax];
            gp[edx] = args.load<2>(*this,0x24fd5e,80);
            gp[edi] = gp[esp] + 40;
            child(0x24fd66, 0x24f670);
            break;
        case 2:
            flags.minus(kind, 2, 2);
            gp[edi] = args.load<3>(*this,0x24fd82,80);
            gp[ecx] = gp[esp] + 36;
            push(0x24fd8a, gp[ecx]);
            gp[ecx] = flags.product(index, surface_stride);
            gp[eax] = gp[esp] + 20;
            push(0x24fd95, gp[eax]);
            gp[eax] = features + surface_start + gp[ecx];
            gp[edx] = args.load<2>(*this,0x24fd9d,84);
            gp[ecx] = gp[edi];
            child(0x24fda3, 0x24f9c0);
            return this->low();
        default:
            flags.minus(kind, 2, 2);
            return false;
        }
        const bool hit = this->low();
        // Both successful vertex and edge paths passed through 30BD0.
        if (hit) gp[edi] = slot(0x24fdae, 80);
        gp[esi] = slot(hit ? 0x24fdb2 : kind == 0 ? 0x24fd39 : 0x24fd6f, 84);
        return hit;
    }

    void consider(Word direction) {
        auto& v = s.xmm;
        v[0] = local(0x24fdb6, 16);
        v[1] = local(0x24fdbc, 20);
        if (!above(v[1], v[0])) return;
        {
            const Inputs src(*this, {direction, 12}, {gp[esp] + 36, 12});
            v[1] = src.real(0x24fdc7, src.feature, 4);
            v[1] = product(v[1], src.real(0x24fdcc, src.origin, 4));
            v[2] = src.real(0x24fdd2, src.feature, 8);
            v[2] = product(v[2], src.real(0x24fdd7, src.origin, 8));
            v[1] = sum(v[1], v[2]);
            v[2] = src.real(0x24fde1, src.feature, 0);
            v[2] = product(v[2], src.real(0x24fde5, src.origin, 0));
            v[1] = sum(v[1], v[2]);
        }
        v[2] = scalar(0x24fdef, 0x46a30c);
        if (!above(v[2], v[1])) return;
        gp[edx] = slot(0x24fdfc, 36);
        gp[eax] = slot(0x24fe00, 40);
        gp[ecx] = slot(0x24fe04, 44);
        save(0x24fe08, 52, gp[edx]);
        gp[edx] = slot(0x24fe0c, 48);
        spill(0x24fe10, 20, v[0]);
        save(0x24fe16, 24, gp[esi]);
        save(0x24fe1a, 28, gp[ebx]);
        save(0x24fe1e, 56, gp[eax]);
        save(0x24fe22, 60, gp[ecx]);
        save(0x24fe26, 64, gp[edx]);
    }

    void scan_array(Arguments& args) {
        gp[edx] = args.load<1>(*this,0x24fcf0,72);
        gp[eax] = gp[edx] + 2 * signed_short(gp[esi] & 0xffff);
        gp[ebx] = flags.logic(0, 4);
        flags.minus(read(0x24fcfc, gp[eax], 2), 0, 2);
        save(0x24fcff, 32, gp[eax]);
        if (flags.zf || less()) return;
        do {
            flags.logic(gp[esi] & 0xffff, 2);
            if (intersect(gp[esi] & 0xffff, signed_short(gp[ebx] & 0xffff), gp[edx], args))
                consider(gp[edi]);
            // A child can change the feature set, count or stack slots.
            gp[eax] = slot(0x24fe2a, 32);
            gp[edx] = args.load<1>(*this,0x24fe2e,72);
            gp[ebx] = flags.increment(gp[ebx], 4, false);
            flags.minus(gp[ebx] & 0xffff, read(0x24fe33, gp[eax], 2), 2);
        } while (less());
        s.xmm[0] = local(0x24fe3c, 20);
        gp[edi] = slot(0x24fe42, 28);
    }

    void miss(const Ray& ray, Word result) {
        auto& x = s.xmm[0];
        x = scalar(0x24ff2c, one);
        write_scalar(0x24ff34, result + 16, x);
        x = scalar(0x24ff39, ray.origin);
        x = sum(x, scalar(0x24ff3d, ray.direction));
        write_scalar(0x24ff41, result + 20, x);
        x = scalar(0x24ff46, ray.origin + 4);
        x = sum(x, scalar(0x24ff4b, ray.direction + 4));
        write_scalar(0x24ff50, result + 24, x);
        x = scalar(0x24ff55, ray.origin + 8);
        x = sum(x, scalar(0x24ff5a, ray.direction + 8));
        gp[edi] = pop(0x24ff5f);
        gp[esi] = pop(0x24ff60);
        write_scalar(0x24ff61, result + 28, x);
        gp[ebp] = pop(0x24ff66);
        set_low_byte(gp[eax], flags.logic(0, 1));
        gp[ebx] = pop(0x24ff69);
        gp[esp] = flags.plus(gp[esp], 52, 4);
        finish(0x24ff6d, 16);
    }

    void metadata(Word features, Word index, Word result) {
        gp[eax] = signed_short(read(0x24fec3, gp[esp] + 24, 2));
        gp[eax] = flags.minus(gp[eax], 0, 4);
        if (flags.zf) {
            gp[ecx] = flags.shift(index, 5, 4);
            gp[eax] = features + vertex_start + gp[ecx];
        } else {
            gp[eax] = flags.increment(gp[eax], 4, true);
            if (flags.zf) {
                gp[ecx] = flags.product(index, edge_stride);
                gp[eax] = features + edge_start + gp[ecx];
            } else {
                gp[eax] = flags.increment(gp[eax], 4, true);
                if (!flags.zf) return;
                gp[ecx] = flags.product(index, surface_stride);
                gp[eax] = features + surface_start + gp[ecx];
            }
        }
        // Observable overlap is possible, including the two byte fields.
        gp[edx] = load(0x24fefb, gp[eax]);
        store(0x24fefd, result, 4, gp[edx]);
        gp[ecx] = load(0x24ff00, gp[eax] + 4);
        store(0x24ff03, result + 4, 4, gp[ecx]);
        gp[edx] = load(0x24ff06, gp[eax] + 8);
        store(0x24ff09, result + 8, 4, gp[edx]);
        byte(ecx, 0x24ff0c, gp[eax] + 12);
        store(0x24ff0f, result + 12, 1, low_byte(gp[ecx]));
        byte(edx, 0x24ff12, gp[eax] + 13);
        store(0x24ff15, result + 13, 1, low_byte(gp[edx]));
        word(eax, read(0x24ff18, gp[eax] + 14, 2));
        store(0x24ff1c, result + 14, 2, gp[eax] & 0xffff);
    }

    void hit(const Ray& ray, Word result) {
        auto& t = s.xmm[0];
        auto& coordinate = s.xmm[1];
        write_scalar(0x24fe69, result + 16, t);
        coordinate = scalar(0x24fe6e, ray.direction);
        coordinate = product(coordinate, t);
        coordinate = sum(coordinate, scalar(0x24fe76, ray.origin));
        write_scalar(0x24fe7a, result + 20, coordinate);
        coordinate = scalar(0x24fe7f, ray.direction + 4);
        coordinate = product(coordinate, t);
        coordinate = sum(coordinate, scalar(0x24fe88, ray.origin + 4));
        write_scalar(0x24fe8d, result + 24, coordinate);
        coordinate = scalar(0x24fe92, ray.direction + 8);
        gp[eax] = slot(0x24fe97, 52);
        coordinate = product(coordinate, t);
        coordinate = sum(coordinate, scalar(0x24fe9f, ray.origin + 8));
        write_scalar(0x24fea4, result + 28, coordinate);
        gp[ecx] = result + 32;
        store(0x24feac, gp[ecx], 4, gp[eax]);
        gp[eax] = slot(0x24feae, 56);
        store(0x24feb2, gp[ecx] + 4, 4, gp[eax]);
        gp[eax] = slot(0x24feb5, 60);
        store(0x24feb9, gp[ecx] + 8, 4, gp[eax]);
        gp[eax] = slot(0x24febc, 64);
        store(0x24fec0, gp[ecx] + 12, 4, gp[eax]);
        metadata(gp[edx], signed_short(gp[edi] & 0xffff), result);
        gp[edi] = pop(0x24ff20);
        gp[esi] = pop(0x24ff21);
        gp[ebp] = pop(0x24ff22);
        set_low_byte(gp[eax], 1);
        gp[ebx] = pop(0x24ff25);
        gp[esp] = flags.plus(gp[esp], 52, 4);
        finish(0x24ff29, 16);
    }

    void nearest() {
        Arguments args(*this);
        gp[esp] = flags.minus(gp[esp], 52, 4);
        s.xmm[0] = scalar(0x24fcc3, 0x45695c);
        push(0x24fccb, gp[ebx]);
        push(0x24fccc, gp[ebp]);
        gp[ebp] = args.load<4>(*this,0x24fccd,76);
        push(0x24fcd1, gp[esi]);
        push(0x24fcd2, gp[edi]);
        gp[edi] = flags.logic(0xffffffffu, 4);
        gp[esi] = flags.logic(0, 4);
        save(0x24fcd8, 24, gp[edi]);
        save(0x24fcdc, 28, gp[edi]);
        spill(0x24fce0, 20, s.xmm[0]);
        // The fourth argument is now the mutable array kind. Keep all
        // later reloads, including those after a nested normalize call.
        save(0x24fce6, 84, gp[esi]);
        do {
            scan_array(args);
            gp[esi] = flags.increment(gp[esi], 4, false);
            flags.minus(gp[esi] & 0xffff, 3, 2);
            save(0x24fe4b, 84, gp[esi]);
        } while (less());
        flags.minus(read(0x24fe55, gp[esp] + 24, 2), 0xffffffffu, 2);
        gp[ecx] = args.load<2>(*this,0x24fe5b,76);
        gp[eax] = args.load<3>(*this,0x24fe5f,80);
        args.end();
        const Ray ray{gp[ecx], gp[eax]};
        if (flags.zf) return miss(ray, gp[ebp]);
        hit(ray, gp[ebp]);
    }
};

template<Word Entry, Word End, class State, class Route>
Word bridge(State& state, Route route, native_effect_runtime::Spill spill) {
    static const bool disabled = native_small_queries_detail::flag("HALO2_REFERENCE_BACKWASH_EFFECT");
    if (disabled || !spill) return native_effect_runtime::none;
    Query<native_effect_runtime::Call<Entry, End, State, Route>> query(state, spill, nullptr, route);
    return query.run([&] {
        auto& gp = query.gp;
        if constexpr (Entry == 0x24f4b0) query.vertex({gp[ecx], gp[edx]}, gp[esi]);
        else if constexpr (Entry == 0x24f670) query.edge({gp[edx], gp[ecx]}, gp[esi]);
        else if constexpr (Entry == 0x24f9c0) query.surface({gp[edx], gp[ecx]}, gp[eax]);
        else if constexpr (Entry == 0x24fcc0) query.nearest();
        else static_assert(Entry == 0, "Unknown TU1.5 ray intersection owner");
    });
}
} // namespace halo2::native_backwash_effect
