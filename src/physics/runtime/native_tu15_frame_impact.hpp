#pragma once

#include "physics/runtime/native_tu15_update_service.hpp"
#include "physics/runtime/native_tu15_frame_stores.hpp"
#include "physics/runtime/native_tu15_frame_packed_color.hpp"
#include "physics/runtime/native_tu15_frame_impact_request.hpp"
#include "halo2/source_projectile_effect_observer.hpp"
#include "gameplay/weapons/native_tu15_projectile_contact_damage.hpp"
#include "gameplay/weapons/native_tu15_projectile_contact_finalization.hpp"
#include "gameplay/weapons/native_tu15_projectile_contact_material.hpp"
#include "gameplay/weapons/native_tu15_projectile_contact_speed.hpp"
#include "gameplay/weapons/native_tu15_projectile_direct_damage_gate.hpp"
#include "gameplay/weapons/native_tu15_projectile_effect_frame.hpp"
#include "gameplay/weapons/native_tu15_projectile_effect_iteration.hpp"
#include "gameplay/weapons/native_tu15_projectile_effect_packet.hpp"
#include "gameplay/weapons/native_tu15_projectile_follow_up_effects.hpp"
#include "gameplay/weapons/native_tu15_projectile_impact_context.hpp"
#include "gameplay/weapons/native_tu15_projectile_impact_effect.hpp"
#include "gameplay/weapons/native_tu15_projectile_impact_scale.hpp"
#include "gameplay/weapons/native_tu15_projectile_incident_vector.hpp"
#include "gameplay/weapons/native_tu15_projectile_motion_variance.hpp"
#include "gameplay/weapons/native_tu15_projectile_response_handoff.hpp"
#include "gameplay/weapons/native_tu15_projectile_response_selector.hpp"
#include "gameplay/weapons/native_tu15_projectile_ricochet.hpp"

namespace halo2::native_update_common::actions::impact {
namespace damage = native_projectile_contact_damage;
namespace material = native_projectile_contact_material;
namespace context = native_projectile_impact_context;
namespace gate = native_projectile_direct_damage_gate;
namespace effect = native_projectile_impact_effect;
namespace contact = native_projectile_effect_iteration;
namespace follow = native_projectile_follow_up_effects;
namespace variance = native_projectile_motion_variance;
namespace bounce = native_projectile_ricochet_tu15;
constexpr Word owner = 0xffa60;

// Share the admitted native phases with the traced route. In particular,
// the incident vector retains its hardware x87 environment and the packet
// helpers keep their original fault boundaries for partially mapped PUSHes.
template<class State, class Route>
struct Impact : Service<owner, State, Route> {
    using Base = Service<owner, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags;
    using Base::call;
    decltype(State::xmm) &x = s.xmm;
    decltype(State::fp) &stack = s.fp;

    Word at(Word offset) const { return g[esp] + offset; }
    Word local(Word pc, Word offset) { return f.read(pc, at(offset)); }
    void save(Word pc, Word offset, Word value, unsigned bytes = 4) {
        f.store(pc, at(offset), value, bytes);
    }
    long double extended(Word pc, Word addr) {
        return fp::ext(fp::f(f.read(pc, addr)));
    }
    long double &st(unsigned index = 0) { return stack.st(index); }
    void spill(Word pc, Word dest) {
        f.store(pc, dest, fp::u(fp::spill(st())));
        stack.pop();
    }
    bool nonzero(__m128 a, __m128 b) {
        flags.scalar_compare(a, b, true);
        s.set(eax, flags.bits() | 2, 1, 8);
        flags.logic(s.reg(eax, 1, 8) & 0x44, 1);
        return flags.pf;
    }

    // The impact distance is accumulated as (x*x + z*z) + y*y. The
    // normalized falloff rounds to a single before the scale and clamp.
    void attenuation() {
        if (!context::read_damage_scale(s)) {
            const Fields hit(s.memory, g[ebp] + 8, 12);
            const Fields origin(s.memory, g[ebx] + 0x64, 12);
            // Either callback may rebind the other range. Borrow both
            // vectors only for the uninterrupted six-read path.
            const bool ordinary = hit.bytes.size() == 12 && origin.bytes.size() == 12;
            for (Word axis = 0; axis < 3; ++axis) {
                const Word pc = 0xffbc5 + 6 * axis;
                if (ordinary) {
                    stack.push(fp::ext(fp::f(f.field(pc, hit, 4 * axis))));
                    st() = fp::sub(st(), fp::ext(fp::f(f.field(pc + 3, origin, 4 * axis))));
                } else {
                    stack.push(extended(pc, hit.base + 4 * axis));
                    st() = fp::sub(st(), extended(pc + 3, origin.base + 4 * axis));
                }
            }
            stack.push(st(2)); st(3) = fp::mul(st(3), st()); stack.pop();
            for (unsigned axis = 0; axis < 2; ++axis) {
                stack.push(st(axis)); st() = fp::mul(st(), st(axis + 1));
                st(3) = fp::add(st(3), st());
                stack.pop();
            }
            std::swap(st(), st(2));
            st() = physics_solver_detail::root(st());
            st(2) = st();
            stack.pop(); stack.pop();
            st() = fp::add(st(), extended(0xffbef, g[ebx] + 0x168));
            st() = physics_solver_detail::divide(st(), extended(0xffbf5, g[ebx] + 0x170));
            st() = fp::sub(extended(0xffbfb, 0x46a0d0), st());
            spill(0xffc01, at(0x28));
            x[0] = mul_ss(x[0], f.scalar(0xffc05, at(0x28)));
            flags.scalar_compare(x[1], x[0], false);
            if (!flags.cf && !flags.zf) {
                f.write_scalar(0xffc10, at(0x28), x[1]);
                return;
            }
            flags.scalar_compare(x[0], x[2], false);
            f.write_scalar(0xffc1b, at(0x28), x[2]);
            if (!flags.cf && !flags.zf) return;
        }
        context::save_damage_scale(s);
    }

    // An attached object contributes the material of its first model
    // region only when the source's health, ownership and tag tests pass.
    bool attached_material() {
        g[edx] = f.read(0xffcc9, g[ebp] + 0x40);
        flags.minus(g[edx], none, 4);
        if (flags.zf) return false;
        g[ecx] = f.read(0xffcd5, 0x4ecbd0);
        g[ecx] = f.read(0xffcdb, g[ecx] + 0x44);
        g[eax] = this->object_offset(g[edx]);
        g[ecx] = f.body(0xffce8, g[ecx], g[eax]);
        x[0] = f.scalar(0xffcec, g[ecx] + 0xf0);
        flags.scalar_compare(x[0], x[1], false);
        if (flags.cf || flags.zf) return false;
        s.set(eax, f.read(0xffcfd, g[ecx] + 0x10a, 1), 1);
        s.set(eax, flags.right(g[eax] & 255, 2, 1, false), 1);
        if (flags.logic(g[eax] & 1, 1)) return false;
        flags.minus(f.read(0xffd0e, g[ebx] + 0xc8), g[edx], 4);
        if (flags.zf) return false;
        g[eax] = f.read(0xffd1a, g[ecx]);
        g[edx] = f.read(0xffd1c, 0x4f0414);
        g[eax] = this->tag_offset(g[eax]);
        g[eax] = this->tag(0xffd2a, g[edx], g[eax]);
        g[eax] = f.read(0xffd2e, g[eax] + 0x38);
        flags.minus(g[eax], none, 4);
        if (flags.zf) return false;
        g[eax] = this->tag_offset(g[eax]);
        g[eax] = this->tag(0xffd42, g[edx], g[eax]);
        const Fields regions(s.memory, g[eax] + 0x60, 8);
        g[edx] = f.field(0xffd46, regions, 0);
        flags.logic(g[edx], 4);
        if (flags.zf || flags.sf != flags.of) return false;
        g[edx] = f.field(0xffd51, regions, 4);
        s.set(eax, f.read(0xffd54, g[edx] + 0xcc, 2), 2);
        save(0xffd5b, 0x44, g[eax], 2);
        return true;
    }

    void direct_hit() {
        if (gate::skip_to_material(s)) return;
        switch (gate::damage_mode(s)) {
        case gate::Mode::material: return;
        case gate::Mode::attached_session:
            if (attached_material()) material::save_damage_path_scale(s);
            return;
        case gate::Mode::direct_damage: break;
        }
        damage::prepare_damage_record(s);
        call(0xffd74, 0xd8bb0);
        damage::set_damage_record_fields(s);
        call(0xffdbd, 0xbe1c0);
        damage::stage_contact(s);
        damage::normalize_damage_direction(s);
        if (!admitted<owner>(s, f.cursor)) throw moves::Resume{0xffe2c};
        damage::prepare_direct_damage_arguments(s);
        call(0xffe4e, 0xda0d0);
        damage::prepare_material_validation(s);
        call(0xffe5b, 0x18b480);
        damage::apply_validated_material(s);
        material::select_damage_path_scale(s);
        material::save_damage_path_scale(s);
    }

    // Advance the shared stream at the original publication point. The
    // upper half is spilled and reloaded through the live stack, including
    // when a provider aliases one of those words to another address.
    void draw(Word publish, Word offset, Word to_stack, Word from_stack, Word correction) {
        g[eax] = flags.plus(g[eax], 0x3c6ef35f, 4);
        f.store(publish, g[ecx], g[eax]);
        g[eax] = flags.right(g[eax], 16, 4, false);
        flags.logic(g[eax], 4);
        save(to_stack, offset, g[eax]);
        stack.push(static_cast<long double>(fp::si(local(from_stack, offset))));
        if (flags.sf != flags.of) st() = fp::add(st(), extended(correction, 0x46a0c8));
        st() = fp::mul(st(), extended(correction + 6, 0x46a160));
    }

    void angle() {
        g[ecx] = f.read(0xffef8, 0x4f3cd8);
        g[edx] = g[eax];
        g[eax] = f.read(0xfff00, g[ecx]);
        stack.push(extended(0xfff02, g[edx] + 0x3c));
        g[eax] = flags.product(g[eax], 0x19660d);
        draw(0xfff10, 0x48, 0xfff17, 0xfff1b, 0xfff21);
        st() = fp::mul(st(), st(1));
        st() = fp::sub(extended(0xfff2f, at(0x58)), st());
        spill(0xfff33, at(0x58));
        stack.pop();
    }

    template<bool Motion>
    void jitter() {
        constexpr Word pc = Motion ? 0x100567 : 0xfff64;
        constexpr Word amplitude = Motion ? 0x3c : 0x38;
        stack.push(extended(pc, g[eax] + amplitude));
        g[ecx] = f.read(pc + 3, 0x4f3cd8);
        stack.push(extended(pc + 9, g[eax] + amplitude));
        g[eax] = flags.product(f.read(pc + 12, g[ecx]), 0x19660d);
        st() = -st();
        if constexpr (Motion) draw(0x100582, 0x124, 0x100589, 0x100590, 0x100599);
        else draw(0xfff7f, 0x48, 0xfff86, 0xfff8a, 0xfff90);
        std::swap(st(), st(2));
        st() = fp::sub(st(), st(1));
        st(2) = fp::mul(st(2), st());
        stack.pop();
        std::swap(st(), st(1));
        st() = fp::add(st(), st(1));
        if constexpr (Motion) {
            st() = fp::add(st(), extended(0x1005af, at(0x48)));
            st(1) = st();
            stack.pop();
            for (Word axis = 0; axis < 3; ++axis) {
                constexpr Word load[]{0x1005b7, 0x1005bd, 0x1005c3};
                constexpr Word store[]{0x1005b9, 0x1005c0, 0x1005c6};
                const Word coord = g[esi] + 4 * axis;
                if (axis != 2) stack.push(st());
                st() = fp::mul(st(), extended(load[axis], coord));
                spill(store[axis], coord);
            }
        } else {
            st() = fp::add(st(), extended(0xfffa6, at(0x20)));
            spill(0xfffaa, at(0x20));
            stack.pop();
        }
    }

    void select_response() {
        material::publish_and_prepare_lookup(s);
        call(0xffeb4, 0x1024c0);
        if (!material::prepare_incidence(s)) angle();
        material::prepare_contact_angle(s);
        call(0xfff3f, 0x11f7e0);
        if (material::needs_speed_jitter(s)) jitter<false>();
        switch (native_projectile_response_selector::choose(s)) {
        case 0x100118: {
            const Word address = g[ebx] + 0x12c;
            const Word bits = flags.logic(f.read(0x100118, address) | 0x200, 4);
            f.store(0x100118, address, bits);
            // The flags store can install a tracing service. Continue at
            // its next instruction without replaying that write.
            if (!admitted<owner>(s, f.cursor)) {
                s.instruction_literal(0x100122);
                g[eax] = 15;
                s.instruction_literal(0x100127);
                effect::prepare_presentation(s);
                call(0x10018d, 0x1027d0);
                return;
            }
            g[eax] = 15;
            break;
        }
        case 0x100129: g[eax] = 16; break;
        case 0x100130: g[eax] = 17; break;
        case 0x100137: g[eax] = 18; break;
        case 0x10013e: g[eax] = 19; break;
        case 0x100145: g[eax] = 20; break;
        case 0x100192: return;
        default: throw std::runtime_error("Required original solver dispatch target unavailable");
        }
        if (!f.trace && Presentation::submit(s, g[eax], [&](State &v) {
                this->route(v, 0x18b1d0, 0x102850);
            })) {
            if (!admitted<owner>(s, f.cursor)) throw moves::Resume{Presentation::resume};
            return;
        }
        effect::prepare_presentation(s);
        call(0x10018d, 0x1027d0);
    }

    void secondary_event() {
        g[edi] = local(0x1001bd, 0x24);
        g[eax] = f.read(0x1001c1, g[edi] + 0x14c);
        f.push(0x1001c7, g[eax]);
        g[edx] = at(0x64);
        save(0x1001cc, 0xe0, 0xffff, 2);
        call(0x1001d6, 0xd8bb0);
        save(0x1001db, 0x64, flags.logic(local(0x1001db, 0x64) | 8, 4));
        g[eax] = g[ecx] = g[ebp] + 8;
        // Preserve both reads of the contact. The output may overlap it.
        g[edx] = f.read(0x1001e5, g[ecx]);
        save(0x1001e7, 0x90, g[edx]);
        {
            const Fields yz(s.memory, g[ecx] + 4, 8);
            g[edx] = f.field(0x1001ee, yz, 0);
            g[ecx] = f.field(0x1001f1, yz, 4);
        }
        save(0x1001f4, 0x94, g[edx]);
        g[edx] = f.read(0x1001fb, g[eax]);
        save(0x1001fd, 0x98, g[ecx]);
        g[ecx] = f.read(0x100204, g[eax] + 4);
        save(0x100207, 0x84, g[edx]);
        g[edx] = f.read(0x10020e, g[eax] + 8);
        save(0x100211, 0x88, g[ecx]);
        g[eax] = g[esi];
        g[ecx] = f.read(0x10021a, g[eax]);
        save(0x10021c, 0x8c, g[edx]);
        {
            const Fields yz(s.memory, g[eax] + 4, 8);
            g[edx] = f.field(0x100223, yz, 0);
            g[eax] = f.field(0x100226, yz, 4);
        }
        save(0x100229, 0xa4, g[eax]);
        g[eax] = at(0x9c);
        save(0x100237, 0x9c, g[ecx]);
        save(0x10023e, 0xa0, g[edx]);
        call(0x100245, 0x30bd0);

        s.set(edx, f.read(0x10024a, g[ebp] + 0x24, 2), 2);
        s.set(ecx, f.read(0x10024e, g[edi] + 0x128, 1), 1);
        g[eax] = flags.logic(0, 4);
        s.set(eax, g[edx], 2);
        s.set(ecx, flags.logic(g[ecx] & 0x3f, 1), 1);
        save(0x10025c, 0xe4, g[ecx], 1);
        save(0x100263, 0xdc, g[edx], 2);
        f.push(0x10026b, g[eax]);
        f.push(0x10026c, g[edi]);
        call(0x10026d, 0x1024c0);

        {
            const Fields pair(s.memory, g[ebp] + 0x1c, 8);
            g[ecx] = f.field(0x100272, pair, 0);
            g[edx] = f.field(0x100275, pair, 4);
        }
        x[0] = f.scalar(0x100278, at(0x28));
        save(0x10027e, 0xe0, g[eax]);
        s.set(eax, f.read(0x100285, g[ebx] + 0x1a8, 2), 2);
        save(0x10028c, 0x7c, g[ecx]);
        g[ecx] = f.read(0x100290, g[ebp] + 0x50);
        save(0x100293, 0xde, g[eax], 2);
        g[eax] = f.read(0x10029b, g[ebp] + 0x59, 1);
        save(0x10029f, 0x80, g[edx]);
        f.push(0x1002a6, g[ecx]);
        g[edx] = at(0x64);
        f.push(0x1002ab, g[edx]);
        f.push(0x1002ac, g[eax]);
        g[eax] = f.read(0x1002ad, g[ebp] + 0x3c);
        f.write_scalar(0x1002b0, at(0xc0), x[0]);
        call(0x1002b9, 0x186ed0);
        x[5] = _mm_setzero_ps();
    }

    void push_away() {
        g[ecx] = f.read(0x1002f3, g[ebx] + 4);
        g[eax] = f.read(0x1002f6, g[ebx] + 4);
        g[ecx] = flags.right(g[ecx], 3, 4, false);
        const bool enabled = flags.logic(g[ecx] & 1, 1);
        g[eax] = flags.logic(enabled ? g[eax] & ~8u : g[eax] | 8, 4);
        f.store(0x100309, g[ebx] + 4, g[eax]);
        g[eax] = local(0x10030c, 0x22c);
        call(0x100313, 0x100fd0);
        x[1] = f.scalar(0x100318, g[ebp] + 0x28);
        x[0] = f.scalar(0x10031d, 0x46a180);
        x[2] = f.scalar(0x100325, g[edi]);
        x[1] = mul_ss(x[1], x[0]);
        x[2] = _mm_sub_ss(x[2], x[1]);
        f.write_scalar(0x100331, g[edi], x[2]);
        x[1] = f.scalar(0x100335, g[ebp] + 0x2c);
        x[2] = f.scalar(0x10033a, g[edi] + 4);
        x[1] = mul_ss(x[1], x[0]);
        x[2] = _mm_sub_ss(x[2], x[1]);
        f.write_scalar(0x100347, g[edi] + 4, x[2]);
        x[1] = f.scalar(0x10034c, g[ebp] + 0x30);
        x[1] = mul_ss(x[1], x[0]);
        x[0] = f.scalar(0x100355, g[edi] + 8);
        x[0] = _mm_sub_ss(x[0], x[1]);
        f.write_scalar(0x10035e, g[edi] + 8, x[0]);
    }

    void transfer() {
        g[edx] = local(0x10036d, 0x14);
        x[1] = f.scalar(0x100371, g[esi]);
        x[0] = f.scalar(0x100375, 0x46a0d0);
        x[0] = _mm_sub_ss(x[0], f.scalar(0x10037d, g[edx] + 0x48));
        x[1] = mul_ss(x[1], x[0]);
        f.write_scalar(0x100386, g[esi], x[1]);
        x[1] = x[0];
        x[1] = mul_ss(x[1], f.scalar(0x10038d, g[esi] + 4));
        x[0] = mul_ss(x[0], f.scalar(0x100392, g[esi] + 8));
        f.write_scalar(0x100397, g[esi] + 4, x[1]);
        f.write_scalar(0x10039c, g[esi] + 8, x[0]);
        g[eax] = f.read(0x1003a1, g[ebp] + 0x40);
        f.store(0x1003a4, g[ebx] + 0x140, g[eax]);
    }

    void motion() {
        if (native_projectile_response_handoff::publish_hit_point(s)) {
            g[eax] = f.read(0x1002eb, g[ebp]);
            flags.minus(g[eax], 2, 4);
            if (flags.zf) return push_away();
            flags.minus(g[eax], 4, 4);
            if (flags.zf) return transfer();
            g[ecx] = local(0x1003af, 0x24);
            x[0] = f.scalar(0x1003b3, g[ecx] + 0xd8);
            if (nonzero(x[0], x[5])) {
                const Word address = g[ebx] + 0x12c;
                g[edx] = flags.logic(f.read(0x1003c4, address) | 4, 4);
                g[ecx] = flags.logic(g[edx] | 0x800, 4);
                g[eax] = g[ecx];
                f.store(0x1003d7, address, g[edx]);
                g[eax] = flags.logic(g[eax] | 0x10, 4);
                f.store(0x1003e0, address, g[ecx]);
                f.store(0x1003e6, address, g[eax]);
                save(0x1003ec, 0x10, 3);
            } else save(0x1003f9, 0x10, 0);
        } else {
            if (bounce::matches_response<bounce::Response::bounce_dud>(s)) return bounce::apply(s, bounce::Response::bounce_dud);
            if (bounce::matches_response<bounce::Response::bounce>(s))
                return bounce::apply(s, bounce::Response::bounce);
        }
        variance::reset_unhandled_response(s);
    }

    void stop() {
        if (!native_projectile_contact_speed::needs_stop_check(s)) return;
        g[eax] = f.read(0x10066c, g[ebp] + 0x40);
        flags.minus(g[eax], none, 4);
        if (!flags.zf) {
            flags.minus(g[eax], f.read(0x100674, g[ebx] + 0xb8), 4);
            if (!flags.zf) return;
        }
        f.write_scalar(0x100680, g[esi], x[3]);
        f.write_scalar(0x100684, g[esi] + 4, x[3]);
        f.write_scalar(0x100689, g[esi] + 8, x[3]);
        g[ecx] = f.read(0x10068e, g[ebp] + 0x40);
        flags.minus(g[ecx], f.read(0x100691, g[ebx] + 0xb8), 4);
        if (flags.zf) {
            const Word address = g[ebx] + 0x12c;
            f.store(0x100699, address, flags.logic(f.read(0x100699, address) | 0x4000, 4));
        } else {
            g[edx] = local(0x1006cc, 0x22c);
            f.push(0x1006d3, g[edx]);
            s.set(edx, 1, 1);
            call(0x1006d6, 0xbbbc0);
            x[4] = f.scalar(0x1006db, 0x46a0d0);
            x[3] = _mm_setzero_ps();
        }
        g[eax] = local(0x1006e6, 0x24);
        x[0] = f.scalar(0x1006ea, g[eax] + 0xd8);
        if (!nonzero(x[0], x[3])) {
            g[eax] = local(0x1006fb, 0x22c);
            g[ecx] = 1;
            call(0x100707, 0xffa30);
        }
    }

    void move() {
        motion();
        variance::rotate_if_needed(s, [&](State &v) { this->route(v, 0x148e20, 0x10052b); });
        // The rotation phase itself publishes 100530, including when its
        // child just enabled an instruction trace.
        if (!admitted<owner>(s, f.cursor)) throw moves::Resume{0x100533};
        if (variance::needs_speed_variance(s)) {
            g[eax] = g[esi];
            call(0x10054b, 0x30bd0);
            const bool vary = nonzero(x[0], f.scalar(0x100550, 0x46a0e8));
            f.write_scalar(0x10055b, at(0x48), x[0]);
            if (vary) {
                g[eax] = local(0x100563, 0x14);
                jitter<true>();
            }
        }
        stop();
    }

    void emit(Word pc) {
        f.position(pc);
        const auto capture = source_begin_projectile_contact_effect_tu15(s.memory, g[ebp], g[esp], pc);
        f.push(pc, pc + 5);
        f.enter(0x178e30, [&](State &v) { this->route(v, 0x178e30, pc); });
        if (capture) source_complete_projectile_contact_effect_tu15(s.memory, *capture, g[eax]);
        if (!admitted<owner>(s, f.cursor)) throw moves::Resume{pc + 5};
    }

    void primary() {
        g[edx] = f.read(0x10092e, 0x4ecbd0);
        g[eax] = f.read(0x100934, g[edx] + 0x44);
        g[eax] = f.read(0x100937, g[eax] + g[esi] + 8);
        g[edx] = f.read(0x10093b, g[eax] + 0xc4);
        save(0x100941, 0x64, g[ecx]);
        {
            const Fields source(s.memory, g[eax] + 0xc2, 10);
            g[ecx] = f.field(0x100945, source, 6);
            s.set(eax, f.template field<2>(0x10094b, source, 0), 2);
        }
        save(0x100952, 0x70, g[ecx]);
        g[ecx] = local(0x100956, 0x60);
        save(0x10095a, 0x74, g[eax], 2);
        g[eax] = f.read(0x10095f, g[ebp]);
        g[ecx] = flags.logic(g[ecx] & ~4u, 4);
        flags.minus(g[eax], 4, 4);
        save(0x100968, 0x6c, g[edx]);
        save(0x10096c, 0x60, g[ecx]);
        if (flags.zf) {
            s.set(edx, f.read(0x100972, g[ebp] + 0x46, 2), 2);
            g[eax] = g[ecx];
            g[ecx] = f.read(0x100978, g[ebp] + 0x40);
            g[eax] = flags.logic(g[eax] | g[ebx], 4);
            save(0x10097d, 0x60, g[eax]);
            save(0x100981, 0x68, g[ecx]);
            save(0x100985, 0x78, g[edx], 2);
        }
        g[eax] = at(0x60);
        f.push(0x10098e, g[eax]);
        emit(0x10098f);
        s.set(eax, 1, 1);
    }

    void secondary() {
        s.set(edx, f.read(0x1009ab, at(0x44), 2), 2);
        flags.minus(g[edx] & 0xffff, f.read(0x1009b0, 0x48a0b0, 2), 2);
        if (flags.zf) return;
        g[eax] = f.read(0x1009b9, 0x4ecbd0);
        save(0x1009be, 0x64, g[ecx]);
        g[ecx] = f.read(0x1009c2, g[eax] + 0x44);
        g[eax] = f.read(0x1009c5, g[ecx] + g[esi] + 8);
        {
            const Fields source(s.memory, g[eax] + 0xc4, 8);
            g[edx] = f.field(0x1009c9, source, 4);
            g[ecx] = f.field(0x1009cf, source, 0);
        }
        save(0x1009d5, 0x6c, g[ecx]);
        g[ecx] = local(0x1009d9, 0x60);
        save(0x1009dd, 0x70, g[edx]);
        s.set(edx, f.read(0x1009e1, g[eax] + 0xc2, 2), 2);
        g[eax] = f.read(0x1009e8, g[ebp]);
        g[ecx] = flags.logic(g[ecx] | 4, 4);
        flags.minus(g[eax], 4, 4);
        save(0x1009f1, 0x74, g[edx], 2);
        save(0x1009f6, 0x60, g[ecx]);
        if (flags.zf) {
            g[eax] = g[ecx];
            s.set(ecx, f.read(0x1009fe, g[ebp] + 0x46, 2), 2);
            g[eax] = flags.logic(g[eax] | g[ebx], 4);
            save(0x100a04, 0x60, g[eax]);
            g[eax] = f.read(0x100a08, g[ebp] + 0x40);
            save(0x100a0b, 0x68, g[eax]);
            save(0x100a0f, 0x78, g[ecx], 2);
        }
        g[edx] = at(0x60);
        f.push(0x100a18, g[edx]);
        emit(0x100a19);
        s.set(eax, 1, 1);
    }

    void submit_sound() {
        g[eax] = g[ebp] + 8;
        g[ecx] = f.read(0x100a43, g[eax]);
        save(0x100a45, 0x100, g[ecx]);
        {
            const Fields yz(s.memory, g[eax] + 4, 8);
            g[ecx] = f.field(0x100a4c, yz, 0);
            g[eax] = f.field(0x100a4f, yz, 4);
        }
        save(0x100a52, 0x108, g[eax]);
        g[eax] = at(0x38);
        save(0x100a5d, 0x104, g[ecx]);
        if (!native_frame_packed_color::transfer_port(f, 0x100a64u, 0x100a69u))
            call(0x100a64, 0x18bbc0);

        g[ecx] = f.read(0x100a69, 0x474d04);
        x[0] = f.scalar(0x100a6f, 0x46a0d0);
        save(0x100a77, 0x10c, g[eax]);
        g[eax] = f.read(0x100a7e, g[ecx]);
        save(0x100a80, 0x110, g[eax]);
        {
            const Fields yz(s.memory, g[ecx] + 4, 8);
            g[eax] = f.field(0x100a87, yz, 0);
            g[ecx] = f.field(0x100a8a, yz, 4);
        }
        save(0x100a8d, 0x118, g[ecx]);
        g[ecx] = f.read(0x100a94, g[ebp] + 0x20);
        save(0x100a97, 0x114, g[eax]);
        g[eax] = f.read(0x100a9e, g[ebp] + 0x1c);
        save(0x100aa1, 0x120, g[ecx]);
        save(0x100aa8, 0x11c, g[eax]);
        g[eax] = flags.logic(0, 4);
        save(0x100ab1, 0x12a, 0, 1);
        save(0x100ab9, 0x128, 0, 2);
        g[ecx] = 9;
        g[esi] = at(0x100);
        g[edi] = at(0x134);
        // REP MOVSD publishes the completed count and both advanced
        // addresses before notifying the repeat callback.
        if (!native_frame_stores::copy_words(f, 0x100ad6)) while (g[ecx]) {
            f.store(0x100ad6, g[edi], f.read(0x100ad6, g[esi]));
            const Word step = s.other_flags & 1024 ? Word(-4) : 4;
            g[esi] += step;
            g[edi] += step;
            --g[ecx];
            s.instruction_literal(0x100ad6);
        }
        if (!admitted<owner>(s, f.cursor)) throw moves::Resume{0x100ad8};
        g[ecx] = flags.logic(none, 4);
        save(0x100adb, 0x130, g[eax]);
        save(0x100ae2, 0x178, g[eax]);
        save(0x100ae9, 0x174, g[eax]);
        save(0x100af0, 0x17c, g[eax]);
        f.push(0x100af7, g[edx]);
        g[eax] = at(0x12c);
        f.write_scalar(0x100aff, at(0x130), x[0]);
        save(0x100b08, 0x12f, 0x11, 1);
        save(0x100b10, 0x174, g[ecx]);
        save(0x100b17, 0x170, g[ecx]);
        call(0x100b1e, 0x18cdd0);
        s.set(eax, 1, 1);
    }

    void contact_effects() {
        for (;;) {
            if (contact::has_effect(s)) primary();
            switch (contact::advance_effect(s)) {
            case contact::NextEffect::scan: continue;
            case contact::NextEffect::complete: return;
            case contact::NextEffect::secondary: return secondary();
            }
        }
    }

    void follow_up() {
        follow::reset_index(s);
        for (;;) {
            if (follow::has_effect(s)) submit_sound();
            switch (follow::next_effect(s)) {
            case follow::Next::scan: continue;
            case follow::Next::complete: return;
            case follow::Next::emit:
                follow::prepare_secondary_call(s);
                return call(0x100b80, 0xb27f0);
            }
        }
    }

    void effects() {
        native_projectile_impact_scale::select(s);
        native_projectile_effect_frame::prepare_incident_direction(s);
        native_projectile_effect_frame::prepare_basis_request(s);
        call(0x1007e7, 0x122b60);
        native_projectile_effect_frame::prepare_transform(s);
        call(0x1007fe, 0x179230);
        native_projectile_effect_packet::clamp_scales(s);
        if (native_projectile_effect_packet::needs_session_checks(s) && contact::suppress_for_session(s)) return;
        if (contact::begin_effects(s)) {
            contact_effects();
            follow_up();
        }
        if (follow::needs_terminal_effect(s)) {
            follow::prepare_terminal_effect(s);
            emit(0x100c1c);
        }
    }

    void run(auto branch) {
        context::enter(s);
        native_projectile_incident_vector::normalize(s);
        context::initialize_effect_context(s);
        attenuation();
        direct_hit();
        select_response();
        if (native_projectile_response_handoff::needs_secondary_event(s)) secondary_event();
        move();
        effects();
        // The existing native return sequence handles attachment, counters,
        // all POP boundaries, and any observation activated by 102560.
        native_projectile_contact_finalization::complete(s,
            [&](Word target) { return branch(target, s.image); },
            [&](State &v) { this->route(v, 0x102560, 0x100cf1); });
    }
};

template<class State, class Route, class Branch>
Word bridge(State &s, Route route, Branch branch) {
    static const bool reference = native_small_queries_detail::flag("HALO2_REFERENCE_FRAME_IMPACT");
    Word *cursor;
    if (reference || !admitted<owner>(s, cursor)) return none;
    try {
        moves::Frame<State> frame(s, cursor, nullptr);
        Impact<State, Route>{{{frame, route}}}.run(branch);
    } catch (moves::Resume resume) {
        return resume.pc;
    }
    return 0;
}
} // namespace halo2::native_update_common::actions::impact
