#pragma once

#include "physics/runtime/native_tu15_observed_contact_frame.hpp"
#include "physics/vehicles/physics_vehicle_motion_math_internal.hpp"
#include <cstdlib>

namespace halo2::native_vehicle_contact_updates {
using namespace native_tu15_contact;
using physics_vehicle_motion_math_detail::MathState;

inline bool admitted(SourcePhysicsContactImage image) {
    static const bool reference = std::getenv("HALO2_REFERENCE_VEHICLE_CONTACT_UPDATES") != nullptr;
    return !reference && image == SourcePhysicsContactImage::TitleUpdate15;
}

struct Contact : Frame<MathState, 0> {
    enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };

    static Word signed_byte(Word bits) { return Word(std::int32_t(std::int8_t(bits))); }
    static Word signed_short(Word bits) { return Word(std::int32_t(std::int16_t(bits))); }

    // The observer sees two 64-bit writes at the same instruction. Loading
    // the entire vector first preserves the aliased source case.
    void set_angular_velocity() {
        gp[eax] = read(0x323a00, gp[esp] + 4);
        at(0x323a04); s.xmm[0] = v(s.memory, gp[eax]);
        at(0x323a07); vw(s.memory, s.observe, 0x323a07, gp[ecx] + 0x50, s.xmm[0]);
        finish(0x323a0b, 4);
    }

    struct Component {
        Word header, flags;
        std::byte reserved[0x68];
        Word entries;
    };
    struct BodyEntry {
        std::byte reserved[0x40];
        Word body;
        std::byte tail[0x1c];
    };
    static_assert(offsetof(Component, entries) == 0x70 && sizeof(BodyEntry) == 0x60);

    // A component's flag and entries can share one ordinary mapping. The
    // second field is only sampled when enabled. Device and traced reads
    // keep the individual source callback and fault boundaries below.
    bool angular_entries(Word component) {
        const auto *cursor = s.literal_service_sites ? s.live_instruction_cursor() : nullptr;
        const bool quiet = !s.services.instruction ||
            (cursor && s.has_literal_service_sites(*cursor) && !(cursor->first_trace && *cursor->first_trace)
                    && !(cursor->second_trace && *cursor->second_trace));
        if (quiet && std::endian::native == std::endian::little) {
            constexpr auto span = sizeof(Component);
            const auto *page = s.memory.direct_page(component, span);
            auto bytes = page ? std::span<const std::byte>(page->bytes + (component & 4095u), span) :
                std::uint64_t(component) + span <= (std::uint64_t{1} << 32)
                    ? s.memory.try_read_view(component, span).value_or(std::span<const std::byte>{})
                    : std::span<const std::byte>{};
            if (!bytes.empty()) {
                Word bits;
                std::memcpy(&bits, bytes.data() + offsetof(Component, flags), 4);
                gp[edx] = bits >> 1;
                flags.logic(gp[edx] & 1, 1);
                if (!flags.zf) return false;
                std::memcpy(&gp[edx], bytes.data() + offsetof(Component, entries), 4);
                return true;
            }
        }
        gp[edx] = read(0x1d910d, component + offsetof(Component, flags));
        at(0x1d9110); gp[edx] = flags.right(gp[edx], 1, 4, false);
        at(0x1d9112); flags.logic(gp[edx] & 1, 1);
        at(0x1d9115);
        if (!flags.zf) return false;
        gp[edx] = read(0x1d9117, component + offsetof(Component, entries));
        return true;
    }

    bool angular_target() {
        gp[esi] = read(0x1d910a, gp[ebp] + 8);
        if (!angular_entries(gp[esi])) return false;
        at(0x1d911a); gp[eax] *= 3;
        at(0x1d911d); gp[eax] = flags.shift(gp[eax], 5, 4);
        at(0x1d9120); gp[eax] += gp[edx] + offsetof(BodyEntry, body);
        gp[edx] = read(0x1d9124, gp[eax]);
        s.set(edx, read(0x1d9126, gp[edx] + 0x40, 1), 1);
        at(0x1d9129); flags.logic(gp[edx] & 0xff, 1);
        at(0x1d912b);
        return flags.zf;
    }

    void stage_angular_velocity(Word source, Word destination) {
        // A caller can alias its input with the aligned frame. Each
        // component must be read after the preceding store, including
        // when an observer changes the mapping or enables tracing.
        constexpr Word loads[]{0x1d912d, 0x1d9137, 0x1d9142};
        constexpr Word stores[]{0x1d9131, 0x1d913c, 0x1d9147};
        for (Word i = 0; i < 3; ++i) {
            s.xmm[0] = _mm_set_ss(f(read(loads[i], source + i * 4)));
            store(stores[i], destination + i * 4, 4, u(_mm_cvtss_f32(s.xmm[0])));
        }
        at(0x1d914d); s.xmm[0] = _mm_setzero_ps();
        store(0x1d9150, destination + 12, 4, 0);
    }

    template<class Query, class Wake>
    void wake_angular_body(Query query, Wake wake) {
        gp[esi] = read(0x1d9156, gp[eax]); // The stack stores can also alias this slot.
        at(0x1d9158); gp[eax] = gp[esp] + 15;
        push(0x1d915c, gp[eax]);
        at(0x1d915d); gp[ecx] = gp[esi];
        push(0x1d915f, 0x1d9164);
        query(s);
        flags.minus(read(0x1d9164, gp[eax], 1), 0, 1);
        at(0x1d9167);
        if (!flags.zf) return;
        gp[eax] = read(0x1d9169, gp[esi] + 0x44);
        at(0x1d916c); flags.logic(gp[eax], 4);
        at(0x1d916e);
        if (flags.zf) return;
        at(0x1d9170); gp[ecx] = gp[esi];
        push(0x1d9172, 0x1d9177);
        wake(s);
    }

    template<class Query, class Wake>
    void set_body_angular_velocity(Query query, Wake wake) {
        push(0x1d9100, gp[ebp]);
        at(0x1d9101); gp[ebp] = gp[esp];
        at(0x1d9103); gp[esp] = flags.logic(gp[esp] & 0xfffffff0u, 4);
        at(0x1d9106); gp[esp] = flags.minus(gp[esp], 0x1c, 4);
        push(0x1d9109, gp[esi]);
        if (angular_target()) {
            stage_angular_velocity(gp[ecx], gp[esp] + 16);
            wake_angular_body(query, wake);
            gp[ecx] = read(0x1d9177, gp[esi] + 0x3c);
            gp[edx] = read(0x1d917a, gp[ecx]);
            at(0x1d917c); gp[eax] = gp[esp] + 16;
            push(0x1d9180, gp[eax]);
            const Word target = read(0x1d9181, gp[edx] + 0x54);
            s.push(0x1d9181, 0x1d9184);
            s.required(0x1d9181, target, false);
        }
        pop(0x1d9184, esi);
        at(0x1d9185); gp[esp] = gp[ebp];
        pop(0x1d9187, ebp);
        finish(0x1d9188, 4);
    }

    void required(Word pc, Word next, Word target) {
        push(pc, next);
        s.required(pc, target, false);
    }

    // Reference count one and type one take the three original owner
    // callbacks. They may change the data, so the decrement rereads it.
    void release_contact() {
        at(0x22e1b0); gp[esp] = flags.minus(gp[esp], 8, 4);
        push(0x22e1b3, gp[ebx]);
        at(0x22e1b4); gp[ebx] = gp[eax];
        at(0x22e1b6); gp[ecx] = 1;
        flags.minus(read(0x22e1bb, gp[ebx] + 8, 2), gp[ecx], 2);
        at(0x22e1bf);
        if (flags.zf) {
            s.set(eax, read(0x22e1c1, gp[ebx] + 0x10, 1), 1, 0);
            at(0x22e1c4); flags.minus(gp[eax] & 0xff, gp[ecx], 1);
            at(0x22e1c6);
            if (flags.sf == flags.of) {
                at(0x22e1c8);
                if (flags.zf) {
                    at(0x22e1ca); gp[ecx] = signed_byte(gp[eax]);
                }
            }
            at(0x22e1cd); gp[eax] = signed_byte(gp[eax]);
            at(0x22e1d0); flags.minus(gp[ecx], gp[eax], 4);
            at(0x22e1d2);
            if (flags.zf) {
                at(0x22e1d4); gp[ecx] = gp[esp] + 4;
                push(0x22e1d8, gp[ecx]);
                at(0x22e1d9); gp[edx] = gp[esp] + 12;
                push(0x22e1dd, gp[edx]);
                push(0x22e1de, gp[esi]);
                push(0x22e1df, gp[ebx]);
                required(0x22e1e0, 0x22e1e5, 0x22e390);
                s.xmm[0] = _mm_set_ss(f(read(0x22e1e5, gp[ebx] + 0x14)));
                at(0x22e1ea); gp[ecx] = gp[ebx];
                required(0x22e1ec, 0x22e1f1, 0x22fe30);
                gp[eax] = read(0x22e1f1, gp[esp] + 4);
                gp[ecx] = read(0x22e1f5, gp[esp] + 8);
                push(0x22e1f9, gp[eax]);
                push(0x22e1fa, gp[ecx]);
                push(0x22e1fb, gp[esi]);
                required(0x22e1fc, 0x22e201, 0x22fea0);
            }
        }
        const auto count = read(0x22e201, gp[ebx] + 8, 2);
        w(s.memory, s.observe, 0x22e201, gp[ebx] + 8, 2, flags.increment(count, 2, true));
        pop(0x22e205, ebx);
        at(0x22e206); gp[esp] = flags.plus(gp[esp], 8, 4);
        finish(0x22e209, 0);
    }

    // The cluster of 64-byte rows holds a signed count and contact datums.
    // A release can replace the list. Resolve the list and its limit afresh.
    bool next_contact() {
        gp[eax] = read(0x20fd00, gp[edi] + 0x20);
        at(0x20fd03); flags.minus(gp[eax], ~0u, 4);
        at(0x20fd06);
        if (flags.zf) {
            at(0x20fd08); gp[edx] = flags.logic(0, 4);
            at(0x20fd0a);
        } else {
            gp[esi] = read(0x20fd0c, gp[ecx] + 0x44);
            at(0x20fd0f); gp[edx] = gp[eax];
            at(0x20fd11); gp[edx] = flags.logic(gp[edx] & 0xffff, 4);
            at(0x20fd17); gp[edx] = flags.shift(gp[edx], 6, 4);
            gp[edx] = signed_short(read(0x20fd1a, gp[edx] + gp[esi] + 2, 2));
        }
        at(0x20fd1f); flags.minus(gp[ebx], gp[edx], 4);
        at(0x20fd21);
        return flags.sf != flags.of;
    }

    void release_matching() {
        gp[edx] = read(0x20fd23, gp[ecx] + 0x44);
        at(0x20fd26); gp[eax] = flags.logic(gp[eax] & 0xffff, 4);
        at(0x20fd2b); gp[eax] = flags.shift(gp[eax], 4, 4);
        at(0x20fd2e); gp[eax] = flags.plus(gp[eax], gp[ebx], 4);
        gp[esi] = read(0x20fd30, gp[edx] + gp[eax] * 4 + 4);
        gp[edx] = read(0x20fd34, 0x52d68c);
        at(0x20fd3a); gp[eax] = gp[esi];
        at(0x20fd3c); gp[eax] = flags.logic(gp[eax] & 0xffff, 4);
        at(0x20fd41); gp[eax] *= 5;
        at(0x20fd44); gp[eax] = flags.shift(gp[eax], 5, 4);
        gp[eax] = flags.plus(gp[eax], read(0x20fd47, gp[edx] + 0x44), 4);
        flags.minus(read(0x20fd4a, gp[eax] + 8, 2), 0, 2);
        at(0x20fd4f);
        if (flags.zf || flags.sf != flags.of) return;
        gp[edx] = signed_byte(read(0x20fd51, gp[eax] + 0xd, 1));
        at(0x20fd55); flags.minus(gp[edx], gp[ebp], 4);
        at(0x20fd57);
        if (!flags.zf) return;
        push(0x20fd59, 0x20fd5e);
        release_contact();
        gp[ecx] = read(0x20fd5e, 0x52d690);
    }

    void visit_contacts() {
        gp[eax] = read(0x20fcb0, gp[eax]);
        gp[edx] = read(0x20fcb2, 0x4ecbd0);
        at(0x20fcb8); gp[eax] = flags.logic(gp[eax] & 0xffff, 4);
        at(0x20fcbd); gp[ecx] = gp[eax] * 3;
        gp[eax] = read(0x20fcc0, gp[edx] + 0x44);
        gp[ecx] = read(0x20fcc3, gp[eax] + gp[ecx] * 4 + 8);
        gp[eax] = read(0x20fcc7, gp[ecx] + 0xb4);
        gp[edx] = read(0x20fccd, 0x52be5c);
        gp[ecx] = read(0x20fcd3, gp[edx] + 0x44);
        push(0x20fcd6, gp[ebp]);
        gp[ebp] = read(0x20fcd7, gp[esp] + 8);
        at(0x20fcdb); gp[eax] = flags.logic(gp[eax] & 0xffff, 4);
        push(0x20fce0, gp[edi]);
        at(0x20fce1); gp[edi] = gp[eax] * 5;
        s.set(eax, read(0x20fce4, gp[esp] + 0x10, 1), 1, 0);
        at(0x20fce8); gp[edi] = flags.shift(gp[edi], 5, 4);
        at(0x20fceb); gp[edi] = flags.plus(gp[edi], gp[ecx], 4);
        at(0x20fced); flags.logic(gp[eax] & 0xff, 1);
        at(0x20fcef);
        if (flags.zf) {
            gp[ecx] = read(0x20fcf1, 0x52d690);
            push(0x20fcf7, gp[ebx]);
            at(0x20fcf8); gp[ebx] = flags.logic(0, 4);
            push(0x20fcfa, gp[esi]);
            at(0x20fcfb);
            while (next_contact()) {
                release_matching();
                at(0x20fd64); gp[ebx] = flags.increment(gp[ebx], 4, false);
                at(0x20fd65);
            }
            pop(0x20fd67, esi);
            pop(0x20fd68, ebx);
        }
        pop(0x20fd69, edi);
        pop(0x20fd6a, ebp);
        finish(0x20fd6b, 8);
    }

    // 20FDF2-20FE1B clamps with two ordered scalar comparisons. The
    // second path reloads the extent, including for unordered operands.
    void clamp_contact_distance() {
        auto &x = s.xmm;
        x[0] = _mm_set_ss(f(read(0x20fdf2, gp[eax] + 12)));
        x[0] = _mm_sub_ss(x[0], _mm_set_ss(f(read(0x20fdf7, gp[esi] + 4))));
        at(0x20fdfc); flags.scalar_compare(x[1], x[0], false);
        at(0x20fdff);
        if (!flags.cf && !flags.zf) {
            at(0x20fe01); x[0] = x[1];
            at(0x20fe04);
        } else {
            x[1] = _mm_set_ss(f(read(0x20fe06, gp[eax] + 12)));
            x[1] = _mm_sub_ss(x[1], _mm_set_ss(f(read(0x20fe0b, gp[esi] + 4))));
            flags.scalar_compare(x[1], _mm_set_ss(f(read(0x20fe10, gp[eax] + 12))), false);
            at(0x20fe14);
            if (!flags.cf && !flags.zf)
                x[0] = _mm_set_ss(f(read(0x20fe16, gp[eax] + 12)));
        }
        store(0x20fe1b, gp[ecx] + 0x84, 4, u(_mm_cvtss_f32(x[0])));
    }

    void copy_contact() {
        s.set(edi, read(0x20fdcc, gp[esi] + 8, 2), 2, 0);
        s.xmm[1] = _mm_set_ss(f(read(0x20fdd0, 0x46a180)));
        store(0x20fdd8, gp[ecx] + 0xb0, 2, gp[edi] & 0xffff);
        at(0x20fddf); gp[edi] = gp[esi] + 0x18;
        gp[ebx] = read(0x20fde2, gp[edi]);
        store(0x20fde4, gp[edx], 4, gp[ebx]);
        gp[ebx] = read(0x20fde6, gp[edi] + 4);
        store(0x20fde9, gp[edx] + 4, 4, gp[ebx]);
        gp[edi] = read(0x20fdec, gp[edi] + 8);
        store(0x20fdef, gp[edx] + 8, 4, gp[edi]);
        clamp_contact_distance();
        store(0x20fe23, gp[ecx] + 0xac, 4, ~0u);
        s.set(eax, read(0x20fe2d, gp[esi] + 0x2c, 1), 1, 0);
        store(0x20fe30, gp[ecx] + 0x70, 1, gp[eax] & 0xff);
        at(0x20fe33); gp[esi] = flags.plus(gp[esi], 0x30, 4);
        gp[edx] = read(0x20fe36, gp[esi]);
        at(0x20fe38); gp[ecx] = flags.plus(gp[ecx], 0x74, 4);
        store(0x20fe3b, gp[ecx], 4, gp[edx]);
        gp[eax] = read(0x20fe3d, gp[esi] + 4);
        store(0x20fe40, gp[ecx] + 4, 4, gp[eax]);
        gp[edx] = read(0x20fe43, gp[esi] + 8);
        store(0x20fe46, gp[ecx] + 8, 4, gp[edx]);
    }

    void assign_contact() {
        push(0x20fd70, gp[ebx]);
        push(0x20fd71, gp[ebp]);
        push(0x20fd72, gp[esi]);
        at(0x20fd73); gp[esi] = gp[ecx];
        at(0x20fd75); gp[ecx] = gp[eax];
        at(0x20fd77); gp[eax] = flags.product(gp[eax], 0x4c);
        at(0x20fd7a); s.xmm[0] = _mm_setzero_ps();
        at(0x20fd7d); gp[ecx] = flags.product(gp[ecx], 0xd8);
        at(0x20fd83); gp[ecx] += gp[edx] + 0xb10;
        gp[edx] = read(0x20fd8a, gp[edx] + 4);
        gp[ebp] = read(0x20fd8d, gp[edx] + 0x48);
        push(0x20fd90, gp[edi]);
        gp[edi] = read(0x20fd91, 0x474d10);
        at(0x20fd97); gp[eax] = flags.plus(gp[eax], gp[ebp], 4);
        gp[ebp] = read(0x20fd99, gp[edi]);
        at(0x20fd9b); gp[edx] = gp[ecx] + 0xa0;
        at(0x20fda1); gp[ebx] = gp[edx];
        store(0x20fda3, gp[ebx], 4, gp[ebp]);
        gp[ebp] = read(0x20fda5, gp[edi] + 4);
        store(0x20fda8, gp[ebx] + 4, 4, gp[ebp]);
        gp[edi] = read(0x20fdab, gp[edi] + 8);
        store(0x20fdae, gp[ebx] + 8, 4, gp[edi]);
        s.set(edi, read(0x20fdb1, 0x55d728, 2), 2, 0);
        store(0x20fdb8, gp[ecx] + 0xb0, 2, gp[edi] & 0xffff);
        store(0x20fdbf, gp[ecx] + 0x84, 4, u(_mm_cvtss_f32(s.xmm[0])));
        flags.minus(read(0x20fdc7, gp[esi], 1), 0, 1);
        at(0x20fdca);
        if (!flags.zf) copy_contact();
        pop(0x20fe49, edi);
        pop(0x20fe4a, esi);
        pop(0x20fe4b, ebp);
        pop(0x20fe4c, ebx);
        finish(0x20fe4d, 0);
    }
};
} // namespace halo2::native_vehicle_contact_updates
