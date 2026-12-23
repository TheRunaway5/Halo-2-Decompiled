#pragma once

// LiveSupport F8850 shares the other vehicle emitter's object/definition
// layout, marker stride and child ABIs. This entry uses a single marker
// name, the object's +25C scale and a surface-projected direction.
#include "gameplay/vehicles/native_tu15_vehicle_ground_effect_emit_systems.hpp"
#include "physics/runtime/native_tu15_move_queries.hpp"

namespace halo2::native_update_vehicle_ground {
namespace ground = native_vehicle_ground_effect_emit;
namespace fp = physics_step_detail;
using Word = std::uint32_t;
using enum native_object_tick_detail::boundary::Register;
using native_move_queries::Fields;
using native_move_queries::add_ss;
using native_move_queries::mul_ss;
enum Outcome : unsigned { disabled, no_effect, too_small, no_markers, miss, rejected, emitted };

template<class Base>
struct Emitter : Base {
    using Base::Base;
    using Base::s;
    using Base::gp;
    using Base::flags;
    using Base::read;
    using Base::field;
    using Base::store;
    using Base::push;
    using Base::pop;
    using Base::above;
    using Base::scalar;
    using Base::write_scalar;
    using Base::reached;
    using Base::call;

    bool enabled() {
        push(0xf8850, gp[ebp]);
        gp[ebp] = gp[esp];
        gp[esp] = flags.logic(gp[esp] & ~7u, 4);
        gp[esp] = flags.minus(gp[esp], 0x8cc, 4);
        s.set(eax, read(0xf885c, 0x51daee, 1), 1);
        this->test8(gp[eax]);
        push(0xf8863, gp[ebx]);
        push(0xf8864, gp[esi]);
        push(0xf8865, gp[edi]);
        if (flags.zf) { reached(disabled); return false; }
        gp[edx] = read(0xf886c, gp[ebp] + 8);
        gp[ecx] = read(0xf886f, ground::object_header_table_global);
        gp[ecx] = read(0xf8875, gp[ecx] + offsetof(ground::ObjectHeaderTable, data_ptr));
        gp[esi] = read(0xf8878, ground::tag_instances_global);
        gp[eax] = flags.logic(gp[edx] & ground::handle_index_mask, 4);
        gp[eax] *= 3;
        gp[eax] = this->body(0xf8888, gp[ecx], gp[eax]);
        gp[ecx] = read(0xf888c, gp[eax] + offsetof(ground::VehicleObject, tag_datum));
        gp[ecx] = flags.shift(flags.logic(gp[ecx] & ground::handle_index_mask, 4), ground::tag_entry_shift, 4);
        gp[ecx] = read(0xf8897, gp[ecx] + gp[esi] + offsetof(ground::TagInstance, definition_ptr));
        gp[edi] = read(0xf889b, gp[ecx] + offsetof(ground::VehicleDefinition, ground_effect_tag));
        gp[esi] = flags.logic(ground::invalid_handle, 4);
        flags.minus(gp[edi], gp[esi], 4);
        store(0xf88a6, gp[esp] + 0x34, gp[eax]);
        store(0xf88aa, gp[esp] + 0x30, gp[ecx]);
        if (flags.zf) { reached(no_effect); return false; }
        s.xmm[0] = scalar(0xf88b4, gp[eax] + 0x25c);
        if (!above(s.xmm[0], scalar(0xf88bc, 0x46a0e8))) { reached(too_small); return false; }
        return true;
    }
    template<class Markers> bool markers(Markers lookup) {
        push(0xf88c9, ground::primary_marker_limit);
        push(0xf88cb, ground::primary_marker_name);
        push(0xf88d0, gp[edx]);
        s.set(ecx, flags.logic(0, 1), 1);
        gp[ebx] = gp[esp] + 0x1e4;
        call(0xf88da, ground::get_markers_target, lookup);
        flags.logic(gp[eax], 2);
        if (flags.zf || flags.sf != flags.of) { reached(no_markers); return false; }
        gp[edx] = gp[eax] & 0xffff;
        gp[ebx] = gp[esp] + 0x21c;
        store(0xf88f2, gp[esp] + 0x10, gp[edx]);
        return true;
    }
    template<class Direction, class Cast> bool ray(Direction direction, Cast cast) {
        auto &x = s.xmm[0];
        gp[edi] = read(0xf8900, ground::rng_seed_ptr_global);
        push(0xf8906, 0x41700000);
        push(0xf890b, 0);
        gp[ecx] = gp[ebx] - 8;
        gp[edi] = flags.plus(gp[edi], 4, 4);
        gp[eax] = gp[esp] + 44;
        store(0xf8917, gp[esp] + 0xdc, gp[esi], 2);
        call(0xf891f, ground::cone_dir_target, direction);
        gp[ecx] = read(0xf8924, gp[ebp] + 8);
        x = scalar(0xf8927, gp[esp] + 36);
        gp[eax] = gp[esp] + 0xb0;
        push(0xf8934, gp[eax]);
        push(0xf8935, gp[esi]);
        push(0xf8936, gp[ecx]);
        gp[edx] = gp[esp] + 0x50;
        push(0xf893b, gp[edx]);
        write_scalar(0xf893c, gp[esp] + 0x54, x);
        x = scalar(0xf8942, gp[esp] + 0x38);
        gp[edi] = gp[ebx] + 0x1c;
        push(0xf894b, gp[edi]);
        write_scalar(0xf894c, gp[esp] + 0x5c, x);
        x = scalar(0xf8952, gp[esp] + 0x40);
        push(0xf8958, ground::raycast_flags);
        write_scalar(0xf895d, gp[esp] + 0x64, x);
        call(0xf8963, ground::raycast_target, cast);
        this->test8(gp[eax]);
        return !flags.zf;
    }
    bool intensity() {
        auto &x = s.xmm;
        x[1] = _mm_setzero_ps();
        x[2] = scalar(0xf8973, ground::one_float_global);
        gp[eax] = read(0xf897b, gp[esp] + 0x34);
        x[0] = x[2];
        x[0] = _mm_sub_ss(x[0], scalar(0xf8982, gp[esp] + 0xb4));
        x[3] = x[1];
        x[3] = _mm_sub_ss(x[3], scalar(0xf898e, gp[ebx]));
        x[0] = mul_ss(x[0], x[3]);
        x[0] = mul_ss(x[0], scalar(0xf8996, gp[eax] + 0x25c));
        if (above(x[1], x[0])) return false;
        if (above(x[0], x[2])) {
            write_scalar(0xf89ac, gp[esp] + 0x14, x[2]);
            return true;
        }
        const bool positive = above(x[0], x[1]);
        write_scalar(0xf89b7, gp[esp] + 0x14, x[0]);
        return positive;
    }
    template<class Orient, class Surface> void midpoint(Orient orient, Surface surface) {
        auto &x = s.xmm;
        x[0] = scalar(0xf89c3, 0x46a0cc);
        x[1] = scalar(0xf89cb, gp[edi]);
        x[1] = add_ss(x[1], scalar(0xf89cf, gp[esp] + 0xb8));
        {
            const Fields direction(s.memory, gp[esp] + 36, 12);
            gp[ecx] = field(0xf89d8, direction, 0);
            gp[eax] = field(0xf89dc, direction, 8);
            gp[edx] = field(0xf89e0, direction, 4);
        }
        x[1] = mul_ss(x[1], x[0]);
        write_scalar(0xf89e8, gp[esp] + 56, x[1]);
        x[1] = scalar(0xf89ee, gp[ebx] + 32);
        x[1] = add_ss(x[1], scalar(0xf89f3, gp[esp] + 0xbc));
        x[1] = mul_ss(x[1], x[0]);
        write_scalar(0xf8a00, gp[esp] + 60, x[1]);
        x[1] = scalar(0xf8a06, gp[ebx] + 36);
        x[1] = add_ss(x[1], scalar(0xf8a0b, gp[esp] + 0xc0));
        store(0xf8a14, gp[esp] + 24, gp[ecx]);
        gp[ecx] = read(0xf8a18, ground::up_axis_ptr_global);
        store(0xf8a1e, gp[esp] + 32, gp[eax]);
        x[1] = mul_ss(x[1], x[0]);
        gp[eax] = gp[esp] + 24;
        write_scalar(0xf8a2a, gp[esp] + 64, x[1]);
        store(0xf8a30, gp[esp] + 28, gp[edx]);
        call(0xf8a34, ground::orient_basis_target, orient);
        gp[ecx] = gp[esp] + 0xd8;
        push(0xf8a40, gp[ecx]);
        gp[eax] = gp[esp] + 0x114;
        gp[edx] = gp[esp] + 28;
        gp[ecx] = gp[esp] + 0xbc;
        call(0xf8a53, ground::surface_frame_target, surface);
    }
    // Retain the Z,Y,X dot product order and the actual REP STOSD
    // direction. Every packet word has an observer and fault boundary.
    void projection() {
        auto &x = s.xmm;
        {
            const Fields source(s.memory, gp[esp] + 0x18, 0xcc);
            const auto lane = [&](Word pc, Word offset) {
                return _mm_set_ss(fp::f(field(pc, source, offset - 0x18)));
            };
            x[1] = lane(0xf8a58, 0xe0);
            x[3] = lane(0xf8a61, 0xdc);
            x[2] = lane(0xf8a6a, 0x20);
            x[4] = lane(0xf8a70, 0x1c);
            gp[eax] = field(0xf8a76, source, 0x24);
            gp[ecx] = field(0xf8a7a, source, 0x28);
            gp[edx] = field(0xf8a7e, source, 0x20);
            x[6] = lane(0xf8a82, 0xd8);
            x[0] = mul_ss(x[1], x[2]);
            x[5] = mul_ss(x[3], x[4]);
            x[0] = add_ss(x[0], x[5]);
            x[5] = lane(0xf8a9d, 0x18);
        }
        store(0xf8aa3, gp[esp] + 0x1c0, gp[ecx]);
        store(0xf8aaa, gp[esp] + 0x1bc, gp[eax]);
        gp[eax] = flags.logic(0, 4);
        x[7] = mul_ss(x[5], x[6]);
        gp[ecx] = ground::effect_packet_dwords;
        gp[edi] = gp[esp] + 0x50;
        while (gp[ecx]) {
            store(0xf8ac3, gp[edi], gp[eax]);
            gp[edi] += s.other_flags & 0x400 ? -4u : 4u;
            --gp[ecx];
        }
        store(0xf8ac5, gp[esp] + 0x1b8, gp[edx]);
        gp[edx] = read(0xf8acc, gp[esp] + 0x30);
        gp[ecx] = ground::default_tint_color;
        x[0] = add_ss(x[0], x[7]);
        x[0] = mul_ss(x[0], scalar(0xf8ad9, 0x46a11c));
        store(0xf8ae1, gp[esp] + 0x84, gp[eax]);
        store(0xf8ae8, gp[esp] + 0x88, gp[eax]);
        store(0xf8aef, gp[esp] + 0x8c, gp[eax], 2);
        store(0xf8af7, gp[esp] + 0x80, gp[eax]);
        store(0xf8afe, gp[esp] + 0xac, gp[eax]);
        gp[eax] = read(0xf8b05, gp[edx] + offsetof(ground::VehicleDefinition, ground_effect_tag));
        x[6] = mul_ss(x[6], x[0]);
        x[3] = mul_ss(x[3], x[0]);
        x[1] = mul_ss(x[1], x[0]);
        x[5] = _mm_sub_ss(x[5], x[6]);
        x[4] = _mm_sub_ss(x[4], x[3]);
        x[2] = _mm_sub_ss(x[2], x[1]);
    }
    template<class Route> void emit(Route route) {
        auto &x = s.xmm;
        store(0xf8b23, gp[esp] + 0xa4, gp[ecx]);
        store(0xf8b2a, gp[esp] + 0xa8, gp[ecx]);
        store(0xf8b31, gp[esp] + 0x1d0, 0x80000ba);
        write_scalar(0xf8b3c, gp[esp] + 0x1c4, x[5]);
        write_scalar(0xf8b45, gp[esp] + 0x1c8, x[4]);
        write_scalar(0xf8b4e, gp[esp] + 0x1cc, x[2]);
        store(0xf8b57, gp[esp] + 0x68, gp[esi], 2);
        store(0xf8b5c, gp[esp] + 0x58, gp[esi]);
        store(0xf8b60, gp[esp] + 0x60, gp[esi]);
        store(0xf8b64, gp[esp] + 0x5c, gp[esi]);
        store(0xf8b68, gp[esp] + 0x64, gp[esi], 2);
        store(0xf8b6d, gp[esp] + 0x54, gp[eax]);
        store(0xf8b71, gp[esp] + 0x70, 7);
        gp[ecx] = gp[esp] + 0x110;
        x[0] = scalar(0xf8b80, gp[esp] + 0x14);
        gp[edx] = gp[esp] + 0x50;
        push(0xf8b8a, gp[edx]);
        store(0xf8b8b, gp[esp] + 0x70, gp[ecx]);
        store(0xf8b8f, gp[esp] + 0x54, ground::effect_kind_flag);
        write_scalar(0xf8b97, gp[esp] + 0x94, x[0]);
        write_scalar(0xf8ba0, gp[esp] + 0x98, x[0]);
        this->routed(0xf8ba9, ground::spawn_effect_target, route);
    }
    template<class Markers, class Direction, class Cast, class Orient, class Surface, class Route>
    void run(Markers lookup, Direction direction, Cast cast, Orient orient, Surface surface, Route route) {
        if (enabled() && markers(lookup)) {
            do {
                if (!ray(direction, cast)) reached(miss);
                else if (!intensity()) reached(rejected);
                else {
                    reached(emitted);
                    midpoint(orient, surface);
                    projection();
                    emit(route);
                }
                gp[eax] = read(0xf8bae, gp[esp] + 16);
                gp[ebx] = flags.plus(gp[ebx], ground::marker_stride, 4);
                gp[eax] = flags.increment(gp[eax], 4, true);
                store(0xf8bb6, gp[esp] + 16, gp[eax]);
            } while (!flags.zf);
        }
        {
            const Fields saved(s.memory, gp[esp], 12);
            gp[edi] = pop(0xf8bc0, saved);
            gp[esi] = pop(0xf8bc1, saved);
            gp[ebx] = pop(0xf8bc2, saved);
        }
        gp[esp] = gp[ebp];
        const Fields saved(s.memory, gp[esp], 8);
        gp[ebp] = pop(0xf8bc5, saved);
        pop(0xf8bc6, saved);
        gp[esp] += 4;
    }
};
} // namespace halo2::native_update_vehicle_ground
