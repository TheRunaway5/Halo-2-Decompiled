#pragma once

#include "rendering/effects/native_tu15_lens_frame_projection_systems.hpp"
#include "rendering/effects/native_tu15_lens_frame_projection_rotation.hpp"

namespace halo2::native_lens_frame_projection {
inline bool reference() {
    static const bool enabled = [] {
        const auto *p = std::getenv("HALO2_REFERENCE_LENS_FRAME_PROJECTION");
        return p && *p;
    }();
    return enabled;
}

// The generated caller owns the fallback and continuation labels. A new
// instruction subscriber installed by a child starts at its actual return
// site. All memory effects, including stack stores, remain ordered.
template<class State> struct Frame {
    State &s;
    decltype(State::gp) &gp = s.gp;
    decltype(State::flags) &flags = s.flags;
    decltype(State::xmm) &x = s.xmm;
    Word *cursor{};

    bool admitted() {
        if (reference() || !sse::available || s.active_mmx ||
            s.image != SourcePhysicsContactImage::TitleUpdate15) return false;
        cursor = nullptr;
        if (!s.services.instruction) return !s.observe;
        if (!s.instruction_cursor)
            return !s.observe && native_census_detail::uncursored(s, 0x12310, 0x134ac6);
        const auto *policy = s.live_instruction_cursor();
        if (!policy || !State::has_literal_service_sites(*policy)) return false;
        return native_object_tick_detail::admitted(s, 0x12310, 0x134ac6, cursor, false);
    }
    void at(Word pc) const { if (cursor) *cursor = pc; }
    Word read(Word pc, Word address, unsigned width = 4) const {
        at(pc);
        return physics_step_detail::r(s.memory, address, width);
    }
    void store(Word pc, Word address, Word value, unsigned width = 4) const {
        at(pc);
        physics_step_detail::w(s.memory, s.observe, pc, address, width, value);
    }
    void push(Word pc, Word value) { at(pc); s.push(pc, value); }
    Word pop(Word pc) { at(pc); return s.pop(); }
    Word finish(Word pc, Word arguments = 0) {
        pop(pc);
        gp[esp] += arguments;
        return 0;
    }
    template<class Child> bool call(Word site, Child child) {
        push(site, site + 5);
        child(s);
        return admitted();
    }
    bool present(Word value) {
        flags.logic(value, 4);
        return value != 0;
    }
    Word signed_field(Word site, Word address) const { return widen16(read(site, address, 2)); }
    void dimensions_of(Word w_pc, Word h_pc, bool extend) {
        const auto address = gp[edi] + Word(offsetof(Bitmap, width));
        Group pair{};
        pair.bind(s.memory, address, 4);
        const auto field = [&](unsigned offset, Word pc, unsigned reg) {
            const auto value = pair.data.empty() ? read(pc, address + offset, 2) :
                Word(pair.load<std::uint16_t>(offset));
            if (extend) gp[reg] = widen16(value);
            else s.set(reg, value, 2, 0);
        };
        field(0, w_pc, extend ? ecx : eax);
        field(2, h_pc, extend ? eax : ecx);
    }

    // 12310 and 12360 differ only in their resource request class.
    // A current, non-null texture skips both services. The stale path
    // tries the resident lookup before it requests the bitmap.
    template<unsigned Kind, class Dispatch> Word resource(Dispatch dispatch) {
        if (!admitted()) return none;
        static_assert(Kind == 2 || Kind == 3);
        constexpr Word start = Kind == 3 ? 0x12310 : 0x12360;
        gp[edx] = read(start, current_frame);
        push(start + 6, gp[esi]);
        gp[esi] = gp[eax];
        bool current;
        {
            const Word address = gp[esi] + Word(offsetof(Bitmap, texture));
            constexpr Word age = offsetof(Bitmap, valid_until) - offsetof(Bitmap, texture);
            Group fields{};
            fields.bind(s.memory, address, age + 4);
            const auto field = [&](Word pc, Word offset) {
                return fields.data.empty() ? read(pc, address + offset) : fields.load(offset);
            };
            gp[ecx] = field(start + 9, age);
            gp[eax] = flags.logic(0, 4);
            flags.minus(gp[ecx], gp[edx], 4);
            if (std::int32_t(gp[ecx]) > std::int32_t(gp[edx])) gp[eax] = field(start + 0x12, 0);
            current = present(gp[eax]);
            if (!current) gp[eax] = field(start + 0x19, 0);
        }
        if (!current) {
            gp[edx] = Kind;
            x[1] = x[2];
            if (!call(start + 0x37, [&](State &v) { dispatch(v, 0x12f800, start + 0x37, false); }))
                return start + 0x3c;
            if (!present(gp[eax])) {
                push(start + 0x40, Kind);
                push(start + 0x42, gp[esi]);
                x[1] = x[2];
                if (!call(start + 0x46, [&](State &v) { dispatch(v, 0x12f910, start + 0x46, false); }))
                    return start + 0x4b;
            }
        }
        gp[esi] = pop(start + 0x4b);
        return finish(start + 0x4c);
    }

    // 14370. The stage may be negative after the signed-word conversion.
    template<class Resolve> Word publish_bitmap(Resolve resolve) {
        if (!admitted()) return none;
        if (present(gp[edi])) {
            gp[eax] = gp[edi];
            gp[esi] = widen16(gp[esi]);
            if (!call(0x14379, resolve)) return 0x1437e;
            store(0x1437e, textures + gp[esi] * 4, gp[eax]);
            dimensions_of(0x14385, 0x14389, true);
            store(0x1438d, widths + gp[esi] * 4, gp[ecx]);
            store(0x14394, heights + gp[esi] * 4, gp[eax]);
        }
        s.set(eax, 1, 1, 0);
        return finish(0x1439d);
    }
    Word bitmap_result(bool pending) {
        const Word restore = pending ? 0x145d7 : 0x145ce;
        gp[edi] = pop(restore);
        gp[esi] = pop(restore + 1);
        gp[ebp] = pop(restore + 2);
        s.set(eax, pending ? 1 : gp[ebx], 1, 0);
        gp[ebx] = pop(restore + 5);
        return finish(restore + 6, 12);
    }
    // 14540. Resolve the requested sequence by signed remainder. The
    // empty-resource exit bypasses the fallback bitmap and dimension stores.
    template<class Lookup, class Resolve, class Publish>
    Word select_bitmap(Lookup lookup, Resolve resolve, Publish publish) {
        if (!admitted()) return none;
        push(0x14540, gp[ebx]);
        push(0x14541, gp[ebp]);
        gp[ebp] = read(0x14542, gp[esp] + 12);
        push(0x14546, gp[esi]);
        push(0x14547, gp[edi]);
        gp[edi] = gp[eax];
        s.set(ebx, flags.logic(0, 1), 1, 0);
        flags.minus(gp[edi], none, 4);
        gp[esi] = gp[ecx];
        bool selected = false;
        if (gp[edi] != none) {
            gp[ecx] = read(0x14553, tag_table);
            const auto index = flags.logic(handle_index(gp[eax]), 4);
            gp[eax] = flags.shift(index, 4, 4);
            gp[eax] = read(0x14561, gp[ecx] + gp[eax] + 8);
            gp[ecx] = read(0x14565, gp[eax] + 0x44);
            flags.logic(gp[ecx], 4);
            if (std::int32_t(gp[ecx]) > 0) {
                gp[eax] = signed_field(0x1456c, gp[esp] + 28);
                gp[edx] = std::int32_t(gp[eax]) < 0 ? none : 0;
                s.quotient(gp[ecx], true);
                gp[eax] = gp[edi];
                gp[ecx] = gp[edx];
                if (!call(0x14578, lookup)) return 0x1457d;
                x[2] = _mm_setzero_ps();
                gp[edi] = gp[eax];
                if (!call(0x14582, resolve)) return 0x14587;
                if (!present(gp[eax])) return bitmap_result(true);
                gp[edx] = signed_field(0x1458b, gp[edi] + offsetof(Bitmap, type));
                flags.minus(gp[edx], gp[ebp], 4);
                selected = gp[edx] == gp[ebp];
            }
        }
        if (!selected) {
            gp[edx] = read(0x14593, bitmap_defaults);
            gp[eax] = read(0x14599, gp[edx] + gp[ebp] * 8 + 0x64);
            flags.minus(gp[eax], none, 4);
            if (gp[eax] == none) return bitmap_result(false);
            gp[ecx] = read(0x145a2, gp[esp] + 24);
            if (!call(0x145a6, lookup)) return 0x145ab;
            gp[edi] = gp[eax];
            if (!present(gp[edi])) return bitmap_result(false);
        }
        x[2] = _mm_setzero_ps();
        if (!call(0x145b4, publish)) return 0x145b9;
        dimensions_of(0x145b9, 0x145bd, false);
        store(0x145c1, dimensions, gp[eax] & 0xffff, 2);
        store(0x145c7, dimensions + 2, gp[ecx] & 0xffff, 2);
        return bitmap_result(false);
    }

    // 47FC0. Bind a supplied bitmap or the default. An incomplete bitmap
    // skips sampler setup. The child's low byte survives the stage call.
    template<class Select, class Default, class Configure>
    Word set_stage(Select select, Default fallback, Configure configure) {
        if (!admitted()) return none;
        flags.minus(gp[eax], none, 4);
        push(0x47fc3, gp[ebx]);
        push(0x47fc4, gp[ecx]);
        if (!flags.zf) {
            push(0x47fc7, 1);
            push(0x47fc9, 0);
            gp[ecx] = gp[esi];
            if (!call(0x47fcd, select)) return 0x47fd2;
        } else {
            gp[eax] = read(0x47fd4, bitmap_defaults);
            gp[eax] = read(0x47fd9, gp[eax] + 0x34);
            push(0x47fdc, gp[esi]);
            if (!call(0x47fdd, fallback)) return 0x47fe2;
        }
        s.set(ebx, gp[eax], 1, 0);
        flags.logic(gp[ebx] & 255, 1);
        if (flags.zf) {
            gp[ecx] = read(0x47fe8, gp[esp] + 8);
            push(0x47fec, gp[ecx]);
            gp[eax] = gp[esi];
            if (!call(0x47fef, configure)) return 0x47ff4;
        }
        s.set(eax, gp[ebx], 1, 0);
        gp[ebx] = pop(0x47ff6);
        return finish(0x47ff7, 4);
    }

    // 47E90. Each redundant OR produces the same mask. Preserve the
    // stores, their order, and the address and flags exposed by a fault.
    Word sampler() {
        if (!admitted()) return none;
        const auto options = read(0x47e90, gp[esp] + 4, 1);
        s.set(edx, options, 1, 0);
        push(0x47e94, gp[ebx]);
        const auto stage = gp[ecx] = widen16(gp[eax]);
        gp[eax] = read(0x47e98, dirty_samplers);
        gp[ebx] = 1;
        push(0x47ea2, gp[esi]);
        const auto mask = gp[esi] = flags.shift(1, stage, 4);
        const auto dirty = gp[eax] = flags.logic(gp[eax] | mask, 4);
        const auto mode = Sampling::decode(options);
        const auto offset = [&] {
            flags.logic(dirty, 4);
            return flags.shift(stage, 7, 4);
        };
        const Word address = sampler_base + stage * Word(sizeof(Sampler));
        flags.logic(options & 1, 1);
        if (mode.address == 4) {
            push(0x47ead, gp[edi]);
            gp[edi] = offset();
            gp[esi] = mode.address;
            store(0x47eb8, address + offsetof(Sampler, address_u), mode.address);
            gp[edi] = offset();
            store(0x47ec9, address + offsetof(Sampler, address_v), mode.address);
            gp[edi] = pop(0x47ecf);
        } else {
            gp[esi] = offset();
            store(0x47ed7, address + offsetof(Sampler, address_u), mode.address);
            gp[esi] = offset();
            store(0x47ee8, address + offsetof(Sampler, address_v), mode.address);
        }
        constexpr Word filters[2][3]{{0x47efe, 0x47f0f, 0x47f20}, {0x47f36, 0x47f47, 0x47f58}};
        for (unsigned i = 0; i != 3; ++i) {
            if (mode.filter == 1) gp[edx] = offset();
            else if (!i) {
                gp[esi] = stage << 7;
                flags.logic(dirty, 4);
                gp[edx] = 2;
            } else gp[esi] = offset();
            store(filters[mode.filter - 1][i], address + offsetof(Sampler, mag_filter) + i * 4, mode.filter);
        }
        gp[esi] = stage << 7;
        gp[edx] = flags.logic(0, 4);
        store(0x47f6b, address + offsetof(Sampler, anisotropy), 0);
        gp[esi] = offset();
        store(0x47f7c, address + offsetof(Sampler, mip_bias), 0);
        gp[esi] = offset();
        store(0x47f8d, address + offsetof(Sampler, max_mip), 0);
        gp[ebx] = mask;
        gp[esi] = offset();
        store(0x47fa0, address + offsetof(Sampler, extra_u), 0);
        gp[ecx] = offset();
        gp[esi] = pop(0x47fab);
        store(0x47fac, dirty_samplers, dirty);
        store(0x47fb1, address + offsetof(Sampler, extra_v), 0);
        gp[ebx] = pop(0x47fb7);
        return finish(0x47fb8, 4);
    }

    Word pack_argb() {
        if (!admitted()) return none;
        Color<State>{s, cursor, nullptr}.pack();
        return 0;
    }
    void copy_point(Word target, const Word (&reads)[3], const Word (&stores)[3]) {
        // A destination can overlap subsequent source channels.
        for (unsigned i = 0; i != 3; ++i) {
            auto &value = gp[i == 2 ? ecx : edx];
            value = read(reads[i], gp[ecx] + 4 * i);
            store(stores[i], target + 4 * i, value);
        }
    }
    void direction() {
        constexpr Word reads[]{0x2e416, 0x2e432, 0x2e447};
        constexpr Word stores[]{0x2e42e, 0x2e442, 0x2e457};
        for (unsigned i = 0; i != 3; ++i) {
            gp[edx] = read(reads[i], gp[esi] + offsetof(Flare, direction) + i, 1);
            if (!i) x[1] = scalar(read(0x2e41a, direction_scale));
            x[2] = subtract(mul_ss(_mm_cvtsi32_ss(x[2], int(gp[edx])), x[1]), x[0]);
            store(stores[i], gp[ecx] + i * 4, bits(x[2]));
        }
    }
    Word flare_argument(Word pc, Word offset) {
        gp[eax] = read(pc, gp[esp] + offset);
        present(gp[eax]);
        return gp[eax];
    }
    void byte_channel(Word pc, Word write, unsigned reg, Word offset) {
        gp[reg] = read(pc, gp[esi] + offset, 1);
        x[2] = mul_ss(_mm_cvtsi32_ss(x[2], int(gp[reg])), x[1]);
        store(write, gp[eax], bits(x[2]));
    }
    // 2E3D0. The definition flag selects the global color and a raw
    // intensity output, or the entry's packed RGB and normalized bytes.
    template<class Unpack> Word unpack_flare(Unpack unpack) {
        if (!admitted()) return none;
        gp[ecx] = read(0x2e3d0, gp[esi] + offsetof(Flare, tag));
        push(0x2e3d2, gp[ebx]);
        gp[ebx] = flags.logic(handle_index(gp[ecx]), 4);
        push(0x2e3db, gp[ebp]);
        gp[ebp] = read(0x2e3dc, tag_table);
        gp[ebx] = flags.shift(gp[ebx], 4, 4);
        const bool copy_tag = present(gp[edx]);
        gp[ebx] = read(0x2e3e7, gp[ebx] + gp[ebp] + 8);
        if (copy_tag) store(0x2e3ed, gp[edx], gp[ecx]);
        if (present(gp[edi])) {
            gp[ecx] = gp[esi] + offsetof(Flare, position);
            copy_point(gp[edi], {0x2e3f6, 0x2e3fa, 0x2e400}, {0x2e3f8, 0x2e3fd, 0x2e403});
        }
        gp[ecx] = read(0x2e406, gp[esp] + 12);
        const bool copy_direction = present(gp[ecx]);
        x[0] = scalar(read(0x2e40c, one));
        if (copy_direction) direction();
        const bool global = flags.logic(read(0x2e45c, gp[ebx] + 0x28, 1) & 0x40, 1) != 0;
        gp[ebp] = pop(0x2e460);
        gp[ebx] = pop(0x2e461);
        if (global) {
            if (present(gp[eax])) {
                gp[ecx] = read(0x2e468, 0x474c2c);
                gp[ecx] = flags.plus(gp[ecx], 4, 4);
                copy_point(gp[eax], {0x2e471, 0x2e475, 0x2e47b}, {0x2e473, 0x2e478, 0x2e47e});
            }
            if (flare_argument(0x2e481, 8)) {
                gp[edx] = read(0x2e489, gp[esi] + offsetof(Flare, intensity), 1);
                x[1] = _mm_cvtsi32_ss(x[1], int(gp[edx]));
                x[1] = mul_ss(x[1], scalar(read(0x2e491, byte_scale)));
                store(0x2e499, gp[eax], bits(x[1]));
            }
            if (flare_argument(0x2e49d, 12)) store(0x2e4a5, gp[eax], bits(x[0]));
            if (flare_argument(0x2e4a9, 16)) {
                gp[ecx] = read(0x2e4b1, gp[esi] + offsetof(Flare, color));
                store(0x2e4b4, gp[eax], gp[ecx]);
                return finish(0x2e4b6, 16);
            }
        } else {
            if (present(gp[eax])) {
                gp[ecx] = read(0x2e4bd, gp[esi] + offsetof(Flare, color));
                gp[ecx] = flags.logic(gp[ecx] & 0xffffff, 4);
                if (!call(0x2e4c6, unpack)) return 0x2e4cb;
            }
            const auto alpha = flare_argument(0x2e4cb, 8);
            x[1] = scalar(read(0x2e4d1, byte_scale));
            if (alpha) byte_channel(0x2e4db, 0x2e4e7, edx, offsetof(Flare, color) + 3);
            if (flare_argument(0x2e4eb, 12))
                byte_channel(0x2e4f3, 0x2e4ff, ecx, offsetof(Flare, intensity));
            if (flare_argument(0x2e503, 16)) store(0x2e50b, gp[eax], bits(x[0]));
        }
        return finish(0x2e50f, 16);
    }
    template<class Branch, class Angle, class Spill>
    Word rotation(Branch branch, Angle angle, Spill spill) {
        if (!admitted()) return none;
        return Rotation<Frame>{*this}.run(branch, angle, spill);
    }
};
} // namespace halo2::native_lens_frame_projection
