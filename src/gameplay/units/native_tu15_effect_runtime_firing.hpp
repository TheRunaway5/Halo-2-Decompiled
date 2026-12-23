#pragma once
#include "gameplay/units/native_tu15_effect_runtime_call.hpp"
#include "physics/runtime/native_tu15_frame_vector3_normalize.hpp"
#include "rendering/effects/native_tu15_effect_owners.hpp"
#include "rendering/effects/native_tu15_particle_property.hpp"

namespace halo2::native_effect_runtime {

// The observed birth keeps each real child entry and its return boundary.
// No operand, pointer or observer may be carried across that boundary. A
// fault publishes the partial TU1.5 state, including XMM and x87 residue.
template<Word Entry, class Base>
struct Firing : Base {
    using Base::Base;
    using Base::s;
    using Base::gp;
    using Base::flags;
    using Base::read;
    using Base::load;
    using Base::store;
    using Base::save;
    using Base::slot;
    using Base::scalar;
    using Base::local;
    using Base::single;
    using Base::spill;
    using Base::word;
    using Base::index;
    using Base::offset;
    using Base::push;
    using Base::pop;
    using Base::finish;
    using Base::signed_short;
    using Base::less;
    using Base::child;

    // 176A40 visits the requested properties in bit order. Reload the
    // actual stack mask, handles and destination on every iteration.
    void particle_inputs() {
        push(0x176a40, gp[ebx]);
        gp[ebx] = slot(0x176a41, 8);
        flags.logic(gp[ebx], 4);
        push(0x176a47, gp[ebp]);
        gp[ebp] = slot(0x176a48, 0x1c);
        save(0x176a4c, 0x1c, 0);
        if (!flags.zf) {
            push(0x176a56, gp[esi]);
            push(0x176a57, gp[edi]);
            do {
                const Word mask = slot(0x176a60, 0x14);
                flags.zf = !mask;
                if (mask) gp[ecx] = std::countr_zero(mask);
                save(0x176a65, 0x24, gp[ecx]);
                gp[edi] = slot(0x176a69, 0x24);
                gp[esi] = slot(0x176a6d, 0x20);
                gp[edx] = slot(0x176a71, 0x1c);
                gp[ecx] = gp[edi];
                gp[eax] = flags.shift(1, low_byte(gp[ecx]), 4);
                gp[ecx] = slot(0x176a7e, 0x18);
                gp[ebx] = flags.logic(gp[ebx] & ~gp[eax], 4);
                gp[eax] = gp[edi];
                save(0x176a88, 0x14, gp[ebx]);
                child(0x176a8c, 0x252100);
                flags.logic(gp[ebx], 4);
                this->write_scalar(0x176a93, gp[ebp] + gp[edi] * 4, s.xmm[0]);
            } while (!flags.zf);
            gp[edi] = pop(0x176a9b);
            gp[esi] = pop(0x176a9c);
        }
        gp[ebp] = pop(0x176a9d);
        gp[ebx] = pop(0x176a9e);
        finish(0x176a9f, 20);
    }

    // 24FFE0 samples both endpoints through the original x87 load/store
    // conversions. The curve service owns its result and can change EDI.
    void particle_property() {
        using native_particle_property_detail::load_operand;
        auto& x = s.xmm;
        gp[esp] = flags.minus(gp[esp], 8, 4);
        gp[eax] = signed_short(read(0x24ffe3, gp[esi] + 2, 2));
        gp[ecx] = signed_short(read(0x24ffe7, gp[esi], 2));
        s.fp.push(load_operand(load(0x24ffea, gp[ebx] + gp[eax] * 4)));
        single(0x24ffed, gp[esp]);
        gp[edx] = slot(0x24fff0, 0);
        push(0x24fff3, gp[edi]);
        s.fp.push(load_operand(load(0x24fff4, gp[ebx] + gp[ecx] * 4)));
        push(0x24fff7, gp[edx]);
        single(0x24fff8, gp[esp] + 12);
        gp[eax] = slot(0x24fffc, 12);
        gp[edi] = gp[esi] + 8;
        push(0x250003, gp[eax]);
        child(0x250004, 0x13de70);
        gp[edi] = load(0x250009, gp[edi] + 4);
        if (!flags.logic(read(0x25000c, gp[edi] + 1, 1) & 0xf0, 1)) {
            x[3] = _mm_setzero_ps();
            flags.scalar_compare(x[3], x[0], false);
            x[2] = scalar(0x250018, gp[edi] + 4);
            x[1] = scalar(0x25001d, gp[edi] + 8);
            if (flags.cf || flags.zf) {
                x[3] = scalar(0x250024, one);
                flags.scalar_compare(x[0], x[3], false);
            }
            if (!flags.cf && !flags.zf) x[0] = x[3];
            x[1] = _mm_sub_ss(x[1], x[2]);
            x[1] = product(x[1], x[0]);
            x[0] = x[1] = sum(x[1], x[2]);
        }
        word(eax, read(0x250043, gp[esi] + 6, 2));
        flags.minus(gp[eax] & 0xffff, 0xffff, 2);
        gp[edi] = pop(0x25004b);
        Word end = 0x250082;
        if (!flags.zf) {
            flags.logic(gp[eax] & 0xffff, 2);
            if (!less()) {
                gp[ecx] = read(0x250053, gp[esi] + 4, 2);
                gp[ecx] = flags.increment(gp[ecx], 4, true);
                if (flags.zf) {
                    gp[edx] = signed_short(gp[eax] & 0xffff);
                    x[1] = scalar(0x250073, gp[ebx] + gp[edx] * 4);
                    x[0] = x[1] = sum(x[1], x[0]);
                } else {
                    gp[ecx] = flags.increment(gp[ecx], 4, true);
                    if (flags.zf) {
                        gp[ecx] = signed_short(gp[eax] & 0xffff);
                        x[1] = scalar(0x250060, gp[ebx] + gp[ecx] * 4);
                        x[0] = x[1] = product(x[1], x[0]);
                        end = 0x25006f;
                    }
                }
            }
        }
        gp[esp] = flags.plus(gp[esp], 8, 4);
        finish(end);
    }

    // 252100's two directional inputs share the camera displacement and
    // the 4EFA0 normalization service. Rotation forms the opposite side
    // vector first. Keep the output lane and operand order on each path.
    Word directional(bool rotation) {
        auto& x = s.xmm;
        constexpr Word camera = 0x491e38, forward = camera + 12, up = camera + 24;
        x[0] = scalar(rotation ? 0x252306 : 0x25224c, gp[esi] + 0x1c);
        x[0] = _mm_sub_ss(x[0], scalar(rotation ? 0x25230b : 0x252251, camera));
        if (rotation) {
            x[2] = scalar(0x252313, up + 4);
            x[3] = scalar(0x25231b, forward + 8);
            x[1] = scalar(0x252323, forward + 4);
        }
        spill(rotation ? 0x25232b : 0x252259, 4, x[0]);
        x[0] = scalar(rotation ? 0x252331 : 0x25225f, gp[esi] + 0x20);
        x[0] = _mm_sub_ss(x[0], scalar(rotation ? 0x252336 : 0x252264, camera + 4));
        spill(rotation ? 0x25233e : 0x25226c, 8, x[0]);
        x[0] = scalar(rotation ? 0x252344 : 0x252272, gp[esi] + 0x24);
        x[0] = _mm_sub_ss(x[0], scalar(rotation ? 0x252349 : 0x252277, camera + 8));
        if (!rotation) {
            gp[ecx] = gp[esp] + 4;
            spill(0x252283, 12, x[0]);
            if (!native_frame_vector3_normalize::transfer_port(*this, 0x252289u, 0x25228eu))
                child(0x252289, 0x4efa0);
            x[1] = local(0x25228e, 12);
            x[1] = product(x[1], scalar(0x252294, forward + 8));
            x[0] = local(0x25229c, 8);
            x[0] = product(x[0], scalar(0x2522a2, forward + 4));
            x[1] = sum(x[1], x[0]);
            x[0] = scalar(0x2522ae, forward);
            x[0] = product(x[0], local(0x2522b6, 4));
            x[1] = sum(x[1], x[0]);
            x[1] = product(x[1], scalar(0x2522c0, gp[esi] + 0x38));
        } else {
            spill(0x252351, 12, x[0]);
            x[0] = scalar(0x252357, up + 8);
            x[5] = product(x[0], x[1]);
            x[4] = _mm_sub_ss(product(x[2], x[3]), x[5]);
            x[5] = scalar(0x252371, up);
            spill(0x252379, 16, x[4]);
            x[4] = scalar(0x25237f, forward);
            x[0] = product(x[0], x[4]);
            x[3] = product(x[3], x[5]);
            x[1] = product(x[1], x[5]);
            x[2] = product(x[2], x[4]);
            x[0] = _mm_sub_ss(x[0], x[3]);
            x[1] = _mm_sub_ss(x[1], x[2]);
            gp[ecx] = gp[esp] + 4;
            spill(0x2523a3, 20, x[0]);
            spill(0x2523a9, 24, x[1]);
            if (!native_frame_vector3_normalize::transfer_port(*this, 0x2523afu, 0x2523b4u))
                child(0x2523af, 0x4efa0);
            x[0] = local(0x2523b4, 24);
            x[0] = product(x[0], local(0x2523ba, 12));
            x[1] = local(0x2523c0, 20);
            x[1] = product(x[1], local(0x2523c6, 8));
            x[0] = sum(x[0], x[1]);
            x[1] = local(0x2523d0, 16);
            x[1] = product(x[1], local(0x2523d6, 4));
            x[0] = sum(x[0], x[1]);
            x[1] = x[0] = product(x[0], scalar(0x2523e0, gp[esi] + 0x38));
        }
        spill(rotation ? 0x2523e8 : 0x2522c5, 0, x[1]);
        x[0] = local(rotation ? 0x2523ed : 0x2522ca, 0);
        gp[eax] = Word(_mm_cvttss_si32(x[0]));
        x[0] = _mm_cvtsi32_ss(x[0], std::bit_cast<int>(gp[eax]));
        x[0] = _mm_sub_ss(x[1], x[0]);
        x[1] = _mm_setzero_ps();
        return wrap_phase(!rotation);
    }
    Word wrap_phase(bool forward) {
        auto& x = s.xmm;
        flags.scalar_compare(x[1], x[0], false);
        if (flags.cf || flags.zf) return 0x25242c;
        x[0] = sum(x[0], scalar(forward ? 0x2522ea : 0x252409, one));
        return forward ? 0x2522f5 : 0x252414;
    }

    // The image jump table determines the input even for duplicate
    // selectors. The live branch resolver retains invalid-target faults.
    Word property_value() {
        auto& x = s.xmm;
        const auto missing = [&](unsigned reg) { return !flags.logic(gp[reg], 4); };
        constexpr Word end = 0x25242c;
        if (!flags.cf && !flags.zf) return end;
        const Word target = this->resolve(load(0x252112, 0x252430 + gp[eax] * 4), s.image);
        switch (target) {
        case 0x252119:
            if (missing(esi)) return end;
            x[0] = scalar(0x252121, gp[esi] + 8);
            return 0x252129;
        case 0x25212a:
            if (missing(esi)) return end;
            x[0] = scalar(0x252132, gp[esi] + 16);
            return 0x25213a;
        case 0x25213b:
        case 0x252158: {
            if (missing(esi)) return end;
            const bool upper = target == 0x25213b;
            const auto reg = upper ? eax : ecx;
            gp[reg] = read(upper ? 0x252143 : 0x252160,
                           gp[esi] + gp[eax] * 2 + (upper ? 16u : 0xfffffffcu), 2);
            x[0] = _mm_cvtsi32_ss(x[0], int(gp[reg]));
            x[0] = product(x[0], scalar(upper ? 0x25214c : 0x252169, 0x46a160));
            return upper ? 0x252157 : 0x252174;
        }
        case 0x252175:
            if (missing(ecx)) return end;
            x[0] = scalar(0x25217d, gp[ecx] + 4);
            return 0x252185;
        case 0x252186:
            if (missing(ecx)) return end;
            x[0] = scalar(0x25218e, gp[ecx] + 20 + gp[eax] * 4);
            return 0x252197;
        case 0x252198:
            if (missing(edx)) return end;
            x[0] = scalar(0x2521a0, gp[edx] + 0x1c);
            return 0x2521a8;
        case 0x2521a9:
            gp[eax] = load(0x2521a9, 0x51df54);
            x[0] = _mm_cvtsi32_ss(x[0], std::bit_cast<int>(load(0x2521ae, gp[eax] + 8)));
            x[0] = product(x[0], scalar(0x2521b3, gp[eax] + 4));
            return 0x2521bb;
        case 0x2521bc:
        case 0x2521e2: {
            const bool second = target == 0x2521e2;
            gp[eax] = load(target, gp[ecx] + 0x18);
            if (!flags.minus(gp[eax], none, 4)) return 0x25220e;
            gp[edx] = load(target + 8, effect_pool);
            gp[ecx] = load(target + 14, gp[edx] + 0x44);
            gp[eax] = offset(gp[eax], effect_size);
            x[0] = scalar(target + 28, gp[ecx] + gp[eax] + (second ? 0x70 : 0x6c));
            return second ? 0x252207 : 0x2521e1;
        }
        case 0x25220f:
            if (missing(esi)) return end;
            x[0] = scalar(0x252217, gp[esi] + 0x38);
            spill(0x25221c, 0, x[0]);
            x[0] = local(0x252221, 0);
            gp[eax] = Word(_mm_cvttss_si32(x[0]));
            x[0] = scalar(0x25222a, gp[esi] + 0x38);
            x[2] = _mm_cvtsi32_ss(x[2], std::bit_cast<int>(gp[eax]));
            x[0] = _mm_sub_ss(x[0], x[2]);
            return wrap_phase(false);
        case 0x25223c:
        case 0x2522f6:
            if (missing(esi) || missing(edx)) return end;
            return directional(target == 0x2522f6);
        case 0x252415:
            if (missing(edx)) return end;
            gp[edx] = read(0x252419, gp[edx] + 3, 1);
            x[0] = _mm_cvtsi32_ss(x[0], int(gp[edx]));
            x[0] = product(x[0], scalar(0x252421, 0x46a0c4));
            return end;
        default: throw std::runtime_error("Required original solver dispatch target unavailable");
        }
    }
    void evaluate_input() {
        s.xmm[1] = _mm_setzero_ps();
        gp[esp] = flags.minus(gp[esp], 28, 4);
        flags.minus(gp[eax], 16, 4);
        s.xmm[0] = s.xmm[1];
        const auto end = property_value();
        gp[esp] = flags.plus(gp[esp], 28, 4);
        finish(end);
    }

    // 17BEB0 tests the part environment, then any mode restriction
    // relative to the mark established by the actual owner callback.
    bool part_applicable() {
        gp[esi] = load(0x17bf20, gp[ebp] + 0x34);
        this->byte(edx, 0x17bf23, gp[edi] + 2);
        word(eax, read(0x17bf26, gp[esi] + gp[ebx] + 0x10, 2));
        gp[esi] = flags.plus(gp[esi], gp[ebx], 4);
        flags.minus(read(0x17bf2d, gp[esi] + 12, 2), 0, 2);
        set_low_byte(gp[ecx], !flags.zf);
        set_low_byte(gp[edx], flags.right(low_byte(gp[edx]), 5, 1, false));
        flags.logic(low_byte(gp[edx]) & 1, 1);
        store(0x17bf3b, gp[esp] + 0x18, 1, low_byte(gp[ecx]));
        flags.minus(gp[eax] & 0xffff, flags.zf ? 2 : 1, 2);
        gp[edx] = load(0x17bf4b, 0x4f54f0);
        set_low_byte(gp[eax], !flags.zf);
        this->low();
        gp[ecx] = 1;
        set_low_byte(gp[eax], !flags.zf);
        flags.minus(read(0x17bf5e, gp[edx] + 8, 2), 1, 2);
        const bool check_mode = flags.zf;
        if (!this->low()) return false;
        if (!check_mode) return true;
        word(eax, read(0x17bf6c, gp[esi] + 0x12, 2));
        if (!flags.minus(gp[eax] & 0xffff, 2, 2)) {
            gp[edx] = slot(0x17bf76, 0x10);
            if (flags.logic(gp[edx], 4)) return false;
        }
        if (flags.minus(gp[eax] & 0xffff, gp[ecx] & 0xffff, 2)) return true;
        return !flags.minus(slot(0x17bf83, 0x10), gp[ecx], 4);
    }
    void start_part() {
        gp[eax] = flags.logic(0, 4);
        gp[edx] = flags.logic(0, 4);
        gp[ecx] = gp[edi] + 0x110;
        do {
            if (!flags.minus(load(0x17bfa0, gp[ecx]), gp[esi], 4)) {
                gp[eax] = load(0x17bfaf, gp[ecx] + 4);
                gp[ecx] = load(0x17bfb2, element_pool);
                gp[edx] = load(0x17bfb8, gp[ecx] + 0x44);
                gp[eax] = offset(gp[eax], element_size);
                gp[eax] = flags.plus(gp[eax], gp[edx], 4);
                break;
            }
            gp[edx] = flags.increment(gp[edx], 4, false);
            gp[ecx] = flags.plus(gp[ecx], 8, 4);
            flags.minus(gp[edx], 16, 4);
        } while (flags.cf);
        if (!flags.logic(gp[eax], 4)) {
            gp[edx] = slot(0x17bfc9, 0x20);
            gp[eax] = slot(0x17bfcd, 0x14);
            push(0x17bfd1, gp[edx]);
            child(0x17bfd2, 0x17bd40);
            if (!flags.logic(gp[eax], 4)) return;
        }
        if (!flags.minus(load(0x17bfdb, gp[esi] + 8), none, 4)) return;
        gp[ecx] = slot(0x17bfe1, 0x18);
        gp[edx] = slot(0x17bfe5, 0x28);
        s.xmm[0] = local(0x17bfe9, 0x24);
        push(0x17bfef, gp[ecx]);
        push(0x17bff0, gp[edx]);
        push(0x17bff1, gp[esi]);
        push(0x17bff2, gp[eax]);
        push(0x17bff3, gp[edi]);
        child(0x17bff4, 0x17bb10);
    }
    void effect_parts() {
        gp[esp] = flags.minus(gp[esp], 12, 4);
        gp[eax] = load(0x17beb3, effect_pool);
        push(0x17beb8, gp[ebx]);
        push(0x17beb9, gp[ebp]);
        gp[ebp] = load(0x17beba, gp[eax] + 0x44);
        gp[edx] = load(0x17bebd, definition_table);
        push(0x17bec3, gp[edi]);
        gp[edi] = offset(slot(0x17bec4, 0x1c), effect_size);
        gp[ecx] = load(0x17bed4, gp[edi] + gp[ebp] + 4);
        gp[edi] = flags.plus(gp[edi], gp[ebp], 4);
        gp[ebp] = signed_short(read(0x17beda, gp[edi] + 0x5c, 2));
        gp[ebp] = flags.product(gp[ebp], 0x38);
        gp[ecx] = flags.shift(index(gp[ecx]), 4, 4);
        gp[eax] = load(0x17beea, gp[ecx] + gp[edx] + 8);
        gp[edx] = load(0x17beee, gp[eax] + 0x18);
        gp[eax] = load(0x17bef1, gp[edi] + 0x58);
        gp[ebx] = flags.logic(0, 4);
        gp[ebp] = flags.plus(gp[ebp], gp[edx], 4);
        flags.minus(gp[eax], none, 4);
        save(0x17befb, 12, gp[ebx]);
        if (!flags.zf) {
            child(0x17bf01, 0x158290);
            if (!flags.logic(gp[eax], 4)) save(0x17bf0a, 12, 1);
        }
        flags.minus(load(0x17bf12, gp[ebp] + 0x30), gp[ebx], 4);
        save(0x17bf15, 16, gp[ebx]);
        if (!flags.zf && !less()) {
            push(0x17bf1f, gp[esi]);
            do {
                if (part_applicable()) start_part();
                gp[eax] = slot(0x17bff9, 20);
                gp[ecx] = load(0x17bffd, gp[ebp] + 0x30);
                gp[eax] = flags.increment(gp[eax], 4, false);
                gp[ebx] = flags.plus(gp[ebx], 0x38, 4);
                flags.minus(gp[eax], gp[ecx], 4);
                save(0x17c006, 20, gp[eax]);
            } while (less());
            gp[esi] = pop(0x17c010);
        }
        gp[edi] = pop(0x17c011);
        gp[ebp] = pop(0x17c012);
        gp[ebx] = pop(0x17c013);
        gp[esp] = flags.plus(gp[esp], 12, 4);
        finish(0x17c017, 12);
    }

    void execute() {
        if constexpr (Entry == 0x176a40) particle_inputs();
        else if constexpr (Entry == 0x252100) evaluate_input();
        else if constexpr (Entry == 0x24ffe0) particle_property();
        else if constexpr (Entry == 0x17beb0) effect_parts();
        else static_assert(Entry == 0);
    }
};

template<Word Entry> bool firing_reference() {
    using native_small_queries_detail::flag;
    if (flag("HALO2_REFERENCE_EFFECT_RUNTIME")) return true;
    if constexpr (Entry == 0x176a40)
        return native_effect_owner_detail::owner_reference(Entry) || native_effect_owner_detail::verify_mode();
    if constexpr (Entry == 0x252100)
        return flag("HALO2_REFERENCE_EFFECT_PARTICLE_FRAME_EVALUATE_PARTICLE_PROPERTY_INPUT") ||
               flag("HALO2_VERIFY_EFFECT_PARTICLE_FRAME_EVALUATE_PARTICLE_PROPERTY_INPUT");
    if constexpr (Entry == 0x24ffe0)
        return flag("HALO2_REFERENCE_PARTICLE_PROPERTY") || flag("HALO2_VERIFY_PARTICLE_PROPERTY");
    return flag("HALO2_REFERENCE_EFFECT_PARTS") || flag("HALO2_VERIFY_EFFECT_PARTS");
}
template<Word Entry, Word End, class State, class Route>
Word firing(State& s, Spill spill, Resolve resolve, Route route) {
    if (!s.observe || !native_particle_birth_observer_detail::qualified(s.observe)) return none;
    static const bool reference = firing_reference<Entry>();
    if (reference || (_mm_getcsr() & 0x1f80) != 0x1f80) return none;
    Firing<Entry, Call<Entry, End, State, Route>> owner(s, spill, resolve, route);
    return owner.run([&] { owner.execute(); });
}

} // namespace halo2::native_effect_runtime
