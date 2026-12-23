#pragma once

#include "rendering/renderer/native_tu15_render_table_access.hpp"

namespace halo2::native_lens_frame_texture {
using native_render_table::Word;
using native_object_update::none;
using native_object_update::widen16;
using native_object_update::widen8;
using enum native_object_tick_detail::boundary::Register;

struct Bitmap {
    Word signature;
    std::int16_t width, height;
    std::int8_t depth;
    std::uint8_t unused;
    std::int16_t type, format;
    std::uint16_t flags;
    Word registration;
    std::int16_t mip_count;
    std::byte reserved[0x2a];
    Word addresses[3];
};
struct Format { std::int16_t index; std::uint16_t flags; };
struct Mip {
    std::int8_t depth;
    std::uint8_t unused;
    std::int16_t type, format;
    std::uint16_t flags;
    Word registration;
    std::int16_t mip_count;
};
struct Texture { Word common, data, lock, format, size; };
struct Command { Word method, payload[6]; };
static_assert(offsetof(Bitmap, width) == 4 && offsetof(Bitmap, height) == 6 &&
    offsetof(Bitmap, depth) == 8 && offsetof(Bitmap, format) == 12 && offsetof(Bitmap, flags) == 14 &&
    offsetof(Bitmap, mip_count) == 20 && offsetof(Bitmap, addresses) == 0x40);
static_assert(sizeof(Texture) == 20 && sizeof(Command) == 0x1c && sizeof(Format) == 4);
static_assert(offsetof(Mip, format) == 4 && offsetof(Mip, mip_count) == 12);
inline constexpr Word tiled_formats = 0x45c488, linear_formats = 0x45c4e8, bit_widths = 0x45f290;
inline constexpr Word command_table = 0x40ef08, command_stride = 128, device_mode = 0x784;
inline constexpr Word method = 0x181b68, method_stride = 64;
inline constexpr Word linear = 0x10, override_format = 0x20, align_width = 2;

inline bool reference() {
    static const bool enabled = [] {
        const auto *p = std::getenv("HALO2_REFERENCE_LENS_FRAME_TEXTURE");
        return p && *p;
    }();
    return enabled;
}

template<class State> struct Frame : native_render_table::Access<State> {
    using Base = native_render_table::Access<State>;
    using Base::Base;
    using Base::s;
    using Base::gp;
    using Base::flags;
    using Base::read;
    using Base::store;
    using Base::push;
    using Base::pop;
    using Base::finish;
    using Base::admitted;

    void word(unsigned reg, Word value) { s.set(reg, value, 2, 0); }
    void byte(unsigned reg, Word value) { s.set(reg, value, 1, 0); }
    Word bitmap(Word offset) const { return gp[esi] + offset; }
    bool special_format(Word value) {
        flags.minus(value, 10, 2);
        if (!flags.zf) flags.minus(value, 11, 2);
        return flags.zf;
    }

    // 139080. Signed mip width, optional four-pixel alignment, then a
    // truncating division of the bit count by eight. Leave the original
    // partial registers observable on each refused read.
    Word pitch() {
        if (reference() || !admitted(0x139080, 0x1390d7)) return none;
        gp[eax] = flags.logic(0, 4);
        {
            const auto image = this->template fields<BitmapPrefix>(bitmap(0));
            word(eax, image ? image->width : read(0x139082, bitmap(offsetof(Bitmap, width)), 2));
            gp[edx] = gp[eax];
            word(edx, flags.right(gp[edx], gp[ecx] & 255, 2, true));
            flags.minus(gp[edx], 1, 2);
            if (flags.zf || flags.sf != flags.of) gp[edx] = 1;
            else {
                word(eax, flags.right(gp[eax], gp[ecx] & 255, 2, true));
                gp[edx] = gp[eax];
            }
            const auto options = image ? image->flags : read(0x13909d, bitmap(offsetof(Bitmap, flags)), 1);
            if (flags.logic(options & align_width, 1)) {
                gp[eax] = flags.logic(0, 4);
                byte(eax, gp[edx]);
                byte(eax, flags.minus(0, gp[eax], 1));
                gp[eax] = flags.logic(gp[eax] & 3, 4);
                gp[edx] = flags.plus(gp[edx], gp[eax], 4);
            }
            word(eax, image ? image->format : read(0x1390ae, bitmap(offsetof(Bitmap, format)), 2));
        }
        gp[ecx] = flags.logic(0, 4);
        flags.minus(gp[eax], 0xffff, 2);
        if (!flags.zf) {
            gp[ecx] = widen16(gp[eax]);
            gp[ecx] = widen16(read(0x1390bd, bit_widths + 2 * gp[ecx], 2));
        }
        gp[edx] = widen16(gp[edx]);
        gp[eax] = flags.product(widen16(gp[ecx]), gp[edx]);
        gp[edx] = flags.logic((gp[eax] >> 31) ? 7 : 0, 4);
        gp[eax] = flags.plus(gp[eax], gp[edx], 4);
        gp[eax] = flags.right(gp[eax], 3, 4, true);
        return finish(0x1390d7);
    }
    struct BitmapPrefix {
        Word signature;
        std::uint16_t width, height;
        std::int8_t depth;
        std::uint8_t unused;
        std::uint16_t type, format, flags;
    };
    static_assert(sizeof(BitmapPrefix) == 16 &&
        offsetof(BitmapPrefix, format) == offsetof(Bitmap, format));

    // 1301E0. A linear texture carries its pitch in the size word.
    template<class Pitch> bool linear_texture(Pitch child, std::optional<Format> info) {
        const bool override = flags.logic(gp[ecx] & override_format, 1);
        word(edx, info ? Word(info->index) : read(0x130205, bitmap(offsetof(Bitmap, format)), 2));
        gp[eax] = widen16(gp[edx]);
        gp[eax] = read(0x13020c, linear_formats + 4 * gp[eax]);
        if (override && special_format(gp[edx])) gp[eax] = 0x36;
        gp[eax] = flags.shift(gp[eax], 8, 4);
        gp[eax] = flags.logic(gp[eax] | 0x10029, 4);
        gp[ecx] = flags.logic(0, 4);
        store(0x130230, gp[edi] + offsetof(Texture, format), gp[eax]);
        push(0x130233, 0x130238);
        child(s);
        if (!admitted(0x1301e0, 0x1303b1)) return false;
        {
            const auto size = this->template fields<std::array<std::uint16_t, 2>>(bitmap(offsetof(Bitmap, width)));
            gp[ecx] = widen16(size ? (*size)[1] : read(0x130238, bitmap(offsetof(Bitmap, height)), 2));
            gp[eax] = flags.increment(gp[eax], 4, true);
            gp[edx] = flags.logic((gp[eax] >> 31) ? 63 : 0, 4);
            gp[eax] = flags.plus(gp[eax], gp[edx], 4);
            gp[edx] = widen16(size ? (*size)[0] : read(0x130243, bitmap(offsetof(Bitmap, width)), 2));
        }
        gp[eax] = flags.right(gp[eax], 6, 4, true);
        gp[eax] = flags.shift(gp[eax], 12, 4);
        gp[ecx] = flags.increment(gp[ecx], 4, true);
        gp[eax] = flags.logic(gp[eax] | gp[ecx], 4);
        gp[eax] = flags.shift(gp[eax], 12, 4);
        gp[edx] = flags.increment(gp[edx], 4, true);
        gp[eax] = flags.logic(gp[eax] | gp[edx], 4);
        store(0x130256, gp[edi] + offsetof(Texture, size), gp[eax]);
        return true;
    }

    // The original repeated unsigned shifts reduce a nonzero dimension
    // to one. The count is floor(log2(dimension)), even for negative
    // signed inputs viewed as unsigned words by this particular loop.
    void reduce(unsigned source, unsigned count) {
        gp[count] = flags.logic(0, 4);
        if (flags.logic(gp[source], 4)) {
            gp[count] = Word(std::bit_width(gp[source]) - 1);
            gp[source] = 1;
            flags.minus(1, 1, 4);
        }
    }
    void tiled_inputs() {
        auto &scale = s.xmm[0];
        scale = _mm_setzero_ps();
        gp[eax] = read(0x130261, gp[esp] + 0x20);
        gp[edi] = widen16(read(0x130265, bitmap(offsetof(Bitmap, width)), 2));
        push(0x130269, gp[ebx]);
        store(0x13026a, gp[esp] + 0x14, 0);
        scale = _mm_set_ss(physics_step_detail::f(read(0x130270, 0x46a0d0)));
        push(0x130278, gp[ebp]);
        gp[ebp] = widen16(read(0x130279, bitmap(offsetof(Bitmap, height)), 2));
        store(0x13027d, gp[esp] + 0x1c, physics_step_detail::u(_mm_cvtss_f32(scale)));
        scale = _mm_set_ss(physics_step_detail::f(read(0x130283, 0x46a11c)));
        store(0x13028b, gp[esp] + 0x20, physics_step_detail::u(_mm_cvtss_f32(scale)));
        const auto level = read(0x130291, gp[esp] + 0x18 + gp[eax] * 4);
        gp[eax] = Word(_mm_cvttss_si32(_mm_set_ss(physics_step_detail::f(level))));
        gp[ebx] = widen16(gp[eax]);
        byte(ecx, gp[ebx]);
        {
            const auto fields = this->template fields<Mip>(bitmap(offsetof(Bitmap, depth)));
            const auto depth = fields ? Word(fields->depth) : read(0x13029c, bitmap(offsetof(Bitmap, depth)), 1);
            gp[ebx] = widen8(depth);
            gp[ebp] = flags.right(gp[ebp], gp[ecx] & 255, 4, true);
            gp[edx] = flags.logic(0, 4);
            word(edx, fields ? Word(fields->mip_count) : read(0x1302a4, bitmap(offsetof(Bitmap, mip_count)), 2));
            gp[edi] = flags.right(gp[edi], gp[ecx] & 255, 4, true);
            byte(ecx, gp[eax]);
            gp[ebx] = flags.right(gp[ebx], gp[ecx] & 255, 4, true);
            word(edx, flags.minus(gp[edx], gp[eax], 2));
            gp[ecx] = flags.logic(0, 4);
            word(ecx, fields ? Word(fields->format) : read(0x1302b3, bitmap(offsetof(Bitmap, format)), 2));
        }
        gp[eax] = gp[ebx];
        push(0x1302b9, gp[edx]);
        push(0x1302ba, 0);
        push(0x1302bc, gp[ecx]);
        push(0x1302bd, gp[ebp]);
        gp[ecx] = gp[edi];
    }
    void tiled_result() {
        gp[eax] = widen16(gp[eax]);
        store(0x1302c8, gp[esp] + 0x14, gp[eax]);
        word(eax, read(0x1302cc, bitmap(offsetof(Bitmap, format)), 2));
        gp[ecx] = widen16(gp[eax]);
        gp[edx] = read(0x1302d3, tiled_formats + 4 * gp[ecx]);
        flags.logic(read(0x1302da, bitmap(offsetof(Bitmap, flags)), 1) & override_format, 1);
        store(0x1302de, gp[esp] + 0x10, gp[edx]);
        if (!flags.zf && special_format(gp[eax])) store(0x1302f0, gp[esp] + 0x10, 0x33);
        reduce(edi, edx);
        reduce(ebp, edi);
        reduce(ebx, ecx);
        word(eax, read(0x130338, bitmap(offsetof(Bitmap, type)), 2));
        // The three exponents share the high twelve bits. The remaining
        // texture kind bits straddle the two saved-register pops.
        gp[ecx] = flags.logic((gp[ecx] << 4) | gp[edi], 4);
        gp[edi] = read(0x13034a, gp[esp] + 0x10);
        gp[ecx] = ((((gp[ecx] << 4) | gp[edx]) << 12) | gp[edi]) << 4;
        word(edx, gp[eax]);
        word(edx, flags.increment(gp[edx], 2, true));
        word(edx, flags.minus(0, gp[edx], 2));
        gp[ebp] = pop(0x130363);
        gp[ebx] = pop(0x130364);
        gp[edx] = flags.borrow(gp[edx], gp[edx], 4);
        gp[edx] = flags.plus(gp[edx], 3, 4);
        gp[ecx] = flags.shift(gp[ecx] | gp[edx], 4, 4);
        gp[edx] = flags.logic(0, 4);
        flags.minus(gp[eax], 2, 2);
        gp[eax] = read(0x130375, gp[esp] + 12);
        gp[edx] = flags.logic((Word(!flags.zf) - 1u) & 4, 4);
        gp[ecx] = flags.logic(gp[ecx] | gp[edx], 4);
        gp[eax] = flags.increment(gp[eax], 4, false);
        gp[eax] = flags.shift(gp[eax], 16, 4);
        gp[ecx] = flags.logic(gp[ecx] | gp[eax], 4);
        gp[eax] = read(0x130388, gp[esp] + 0x24);
        gp[ecx] = flags.logic(gp[ecx] | 9, 4);
        store(0x13038f, gp[eax] + offsetof(Texture, format), gp[ecx]);
        store(0x130392, gp[eax] + offsetof(Texture, size), 0);
        gp[edi] = gp[eax];
    }
    template<class Pitch, class Mips> Word texture(Pitch pitch_child, Mips mip_child) {
        if (reference() || !admitted(0x1301e0, 0x1303b1)) return none;
        gp[esp] = flags.minus(gp[esp], 0x14, 4);
        push(0x1301e3, gp[esi]);
        gp[esi] = gp[eax];
        gp[eax] = flags.logic(0, 4);
        push(0x1301e8, gp[edi]);
        gp[edi] = read(0x1301e9, gp[esp] + 0x24);
        store(0x1301ed, gp[edi] + offsetof(Texture, data), gp[eax]);
        store(0x1301f0, gp[edi] + offsetof(Texture, lock), gp[eax]);
        store(0x1301f3, gp[edi] + offsetof(Texture, common), 0x40001);
        const auto info = this->template fields<Format>(bitmap(offsetof(Bitmap, format)));
        word(ecx, info ? info->flags : read(0x1301f9, bitmap(offsetof(Bitmap, flags)), 2));
        if (flags.logic(gp[ecx] & linear, 1)) {
            if (!linear_texture(pitch_child, info)) return 0x130238;
        } else {
            tiled_inputs();
            push(0x1302c0, 0x1302c5);
            mip_child(s);
            if (!admitted(0x1301e0, 0x1303b1)) return 0x1302c5;
            tiled_result();
        }
        gp[ecx] = read(0x13039b, gp[esp] + 0x20);
        gp[esi] = read(0x13039f, bitmap(offsetof(Bitmap, addresses) + gp[ecx] * 4));
        gp[esi] = flags.logic(gp[esi] & 0x0fffffff, 4);
        store(0x1303a9, gp[edi] + offsetof(Texture, data), gp[esi]);
        gp[edi] = pop(0x1303ac);
        gp[esi] = pop(0x1303ad);
        gp[esp] = flags.plus(gp[esp], 0x14, 4);
        return finish(0x1303b1, 8);
    }

    // 4000D0. Three 7-word device commands. A source may overlap the
    // destination, and an observed write can change the next payload.
    // Resolve only the current word before publishing each store.
    Word payload(Word pc, Word offset) {
        const Word at = gp[edi] + offset;
        if (const auto value = this->template fields<Word>(at)) return *value;
        return read(pc, at);
    }
    Word commands() {
        if (reference() || !admitted(0x4000d0, 0x400137)) return none;
        push(0x4000d0, gp[ebx]);
        gp[ebx] = read(0x4000d1, gp[edx] + device_mode);
        gp[ecx] = flags.logic(0, 4);
        flags.logic(gp[ebx], 4);
        byte(ecx, !flags.zf);
        push(0x4000de, gp[ebp]);
        push(0x4000df, gp[esi]);
        push(0x4000e0, gp[edi]);
        gp[edx] = gp[eax] + offsetof(Command, payload);
        gp[esi] = flags.shift(gp[ecx], 7, 4);
        gp[esi] = flags.plus(gp[esi], command_table, 4);
        gp[ecx] = method;
        constexpr Word reads[]{0x4000f8, 0x4000fe, 0x400104, 0x40010a, 0x400110};
        constexpr Word stores[]{0x4000fc, 0x400101, 0x400107, 0x40010d, 0x400113};
        do {
            store(0x4000f4, gp[eax], gp[ecx]);
            gp[edi] = gp[esi];
            for (unsigned word = 0; word < 5; ++word) {
                gp[ebp] = payload(reads[word], word * 4);
                if (word == 0) gp[ebx] = gp[edx];
                store(stores[word], gp[ebx] + word * 4, gp[ebp]);
            }
            gp[edi] = payload(0x400116, 20);
            gp[ecx] = flags.plus(gp[ecx], method_stride, 4);
            gp[eax] = flags.plus(gp[eax], sizeof(Command), 4);
            gp[edx] = flags.plus(gp[edx], sizeof(Command), 4);
            gp[esi] = flags.plus(gp[esi], command_stride, 4);
            flags.minus(gp[ecx], method + 2 * method_stride, 4);
            store(0x40012e, gp[ebx] + 20, gp[edi]);
        } while (flags.cf || flags.zf);
        gp[edi] = pop(0x400133);
        gp[esi] = pop(0x400134);
        gp[ebp] = pop(0x400135);
        gp[ebx] = pop(0x400136);
        return finish(0x400137);
    }
};
} // namespace halo2::native_lens_frame_texture
