#pragma once

#include "gameplay/units/native_tu15_effect_runtime_call.hpp"
#include <array>
#include <cstddef>
#include <cstring>

namespace halo2::native_tu15_notice {
using namespace native_object_tick_detail::boundary;
using native_effect_runtime::Word;
using native_effect_runtime::none;

struct Slot {
    Word tick;
    std::array<char16_t, 63> text;
    std::uint8_t occupied, sequence, repeatable, locked;
    std::uint16_t count;
};
static_assert(sizeof(Slot) == 0x88 && offsetof(Slot, occupied) == 0x82 &&
              offsetof(Slot, count) == 0x86);
struct StringRow { Word id, offset; };
struct StringTable { Word index, text, count; };
struct LanguageRange { std::uint16_t first, count; };

// A group ends before a store, callback or child call can change its mapping.
// A nonordinary provider keeps the original widths and fault boundaries.
template<class Layout, class Owner>
struct Fields {
    Owner& frame;
    Word address;
    const std::byte* bytes{};
    Fields(Owner& owner, Word base) : frame(owner), address(base) {
        if (const auto *page = frame.s.memory.direct_page(base, sizeof(Layout)))
            bytes = page->bytes + (base & 4095u);
    }
    template<class T> Word get(Word site, std::size_t offset) const {
        if (!bytes) return frame.read(site, address + Word(offset), sizeof(T));
        frame.at(site);
        T value;
        std::memcpy(&value, bytes + offset, sizeof(T));
        return value;
    }
};

template<Word Entry, class Base>
struct Notice : Base {
    using Base::Base;
    using Base::gp;
    using Base::flags;
    using Base::load;
    using Base::read;
    using Base::store;
    using Base::push;
    using Base::pop;
    using Base::finish;
    using Base::child;
    using Base::less;
    using Base::byte;
    using Base::word;
    using Base::signed_short;

    static constexpr Word notice_table = 0x50eecc, time_table = 0x51df54;
    static constexpr Word player_stride = 0x4e0, capacity = 4;
    static constexpr Word characters = 63;
    void write(Word site, Word base, std::size_t field, Word value) {
        store(site, base + Word(field), 1, value);
    }
    Word argument(Word site, Word offset) {
        return load(site, gp[ebp] + offset);
    }
    void begin(Word site) {
        push(site, gp[ebp]);
        gp[ebp] = gp[esp];
    }
    void end(Word site) {
        gp[esp] = gp[ebp];
        gp[ebp] = pop(site);
        finish(site + 1, 12);
    }
    // Both candidate strings must be present. The comparison reads the
    // singular argument even when the count selects the plural version.
    bool matches() {
        {
            const Fields<Slot, Notice> slot(*this, gp[esi]);
            const auto same = [&](Word pc, std::size_t offset) {
                flags.minus(slot.template get<std::uint8_t>(pc, offset), low_byte(gp[ebx]), 1);
                return flags.zf;
            };
            if (same(0x25ac00, offsetof(Slot, occupied))) return true;
            if (same(0x25ac08, offsetof(Slot, repeatable)) || !same(0x25ac10, offsetof(Slot, locked))) return false;
        }
        flags.minus(argument(0x25ac18, 12), gp[ebx], 4);
        if (flags.zf) return false;
        gp[eax] = argument(0x25ac1d, 16);
        flags.minus(gp[eax], gp[ebx], 4);
        if (flags.zf) return false;
        flags.minus(read(0x25ac24, gp[esi] + offsetof(Slot, count), 2), 1, 2);
        push(0x25ac2c, characters);
        const auto singular = argument(0x25ac2e, 12);
        if (flags.zf || less()) gp[eax] = singular;
        push(0x25ac32, gp[eax]);
        gp[eax] = gp[esi] + offsetof(Slot, text);
        push(0x25ac36, gp[eax]);
        child(0x25ac37, 0x32bde4);
        gp[esp] = flags.plus(gp[esp], 12, 4);
        return flags.logic(gp[eax], 4) == 0;
    }
    // The oldest tick wins only after all four slots have been tried.
    // The comparison child can replace a slot, its arguments or the
    // saved replacement index. Read the live values on each continuation.
    void choose() {
        begin(0x25abde);
        push(0x25abe1, gp[ecx]);
        push(0x25abe2, gp[ecx]);
        push(0x25abe3, gp[ebx]);
        push(0x25abe4, gp[esi]);
        gp[ebx] = flags.logic(0, 4);
        push(0x25abe7, gp[edi]);
        store(0x25abe8, gp[ebp] - 4, 4, 0x7fffffff);
        store(0x25abef, gp[ebp] - 8, 4, gp[ebx]);
        gp[edi] = flags.logic(0, 4);
        for (;;) {
            gp[esi] = signed_short(gp[edi] & 0xffff);
            gp[esi] = flags.product(gp[esi], sizeof(Slot));
            gp[esi] = flags.plus(gp[esi], argument(0x25abfd, 8), 4);
            if (!matches()) {
                flags.minus(read(0x25ac43, gp[esi] + offsetof(Slot, occupied), 1), low_byte(gp[ebx]), 1);
                if (!flags.zf) {
                    gp[esi] = load(0x25ac4b, gp[esi]);
                    flags.minus(load(0x25ac4d, gp[ebp] - 4), gp[esi], 4);
                    if (!flags.zf && !less()) {
                        store(0x25ac52, gp[ebp] - 4, 4, gp[esi]);
                        store(0x25ac55, gp[ebp] - 8, 4, gp[edi]);
                    }
                    gp[edi] = flags.increment(gp[edi], 4, false);
                    flags.minus(gp[edi] & 0xffff, capacity, 2);
                    if (flags.cf) continue;
                    gp[eax] = signed_short(read(0x25ac5f, gp[ebp] - 8, 2));
                    gp[eax] = flags.product(gp[eax], sizeof(Slot));
                    gp[eax] = flags.plus(gp[eax], argument(0x25ac69, 8), 4);
                    write(0x25ac6c, gp[eax], offsetof(Slot, occupied), gp[ebx]);
                    break;
                }
            }
            gp[eax] = gp[esi];
            break;
        }
        gp[edi] = pop(0x25ac72);
        gp[esi] = pop(0x25ac73);
        gp[ebx] = pop(0x25ac74);
        end(0x25ac75);
    }
    void publish() {
        begin(0x25a9af);
        push(0x25a9b2, gp[ecx]);
        flags.minus(gp[eax], none, 4);
        if (flags.zf) return end(0x25aa53);
        push(0x25a9bc, gp[ebx]);
        gp[eax] = flags.product(gp[eax], player_stride);
        gp[eax] = flags.plus(gp[eax], load(0x25a9c3, notice_table), 4);
        push(0x25a9c9, gp[esi]);
        push(0x25a9ca, gp[edi]);
        push(0x25a9cb, argument(0x25a9cb, 12));
        store(0x25a9ce, gp[ebp] - 4, 4, gp[eax]);
        push(0x25a9d1, argument(0x25a9d1, 8));
        push(0x25a9d4, gp[eax]);
        child(0x25a9d5, 0x25abde);
        gp[ebx] = gp[eax];
        flags.minus(read(0x25a9dc, gp[ebx] + offsetof(Slot, occupied), 1), 0, 1);
        const auto count = gp[ebx] + Word(offsetof(Slot, count));
        if (flags.zf) {
            // AND through memory must still read before clearing the count.
            (void)read(0x25a9e5, count, 2);
            store(0x25a9e5, count, 2, flags.logic(0, 2));
        }
        word(ecx, read(0x25a9ed, gp[ebp] + 16, 2));
        gp[eax] = count;
        const auto previous = read(0x25a9f7, count, 2);
        store(0x25a9f7, count, 2, flags.plus(previous, gp[ecx] & 0xffff, 2));
        word(eax, read(0x25a9fa, count, 2));
        gp[ecx] = argument(0x25a9fd, 12);
        push(0x25aa00, characters);
        flags.minus(gp[eax] & 0xffff, 1, 2);
        const auto singular = argument(0x25aa06, 8);
        if (flags.zf || less()) gp[ecx] = singular;
        gp[edi] = gp[ebx] + offsetof(Slot, text);
        gp[esi] = pop(0x25aa0d);
        child(0x25aa0e, 0x1425a0);
        gp[eax] = load(0x25aa13, time_table);
        write(0x25aa18, gp[ebx], offsetof(Slot, repeatable), 1);
        write(0x25aa1f, gp[ebx], offsetof(Slot, locked), 0);
        gp[eax] = load(0x25aa26, gp[eax] + 8);
        store(0x25aa29, gp[ebx], 4, gp[eax]);
        gp[eax] = load(0x25aa2b, notice_table);
        write(0x25aa30, gp[ebx], offsetof(Slot, occupied), 1);
        gp[eax] = flags.plus(gp[eax], 0x1385, 4);
        byte(ecx, 0x25aa3c, gp[eax]);
        write(0x25aa3e, gp[ebx], offsetof(Slot, sequence), low_byte(gp[ecx]));
        const auto sequence = read(0x25aa44, gp[eax], 1);
        store(0x25aa44, gp[eax], 1, flags.increment(sequence, 1, false));
        gp[eax] = load(0x25aa46, gp[ebp] - 4);
        gp[edi] = pop(0x25aa49);
        gp[esi] = pop(0x25aa4a);
        store(0x25aa4b, gp[eax] + 0x44e, 1, 0);
        gp[ebx] = pop(0x25aa52);
        end(0x25aa53);
    }
    void copy() {
        gp[eax] = gp[esi] - 1;
        push(0x1425a3, gp[eax]);
        push(0x1425a4, gp[ecx]);
        push(0x1425a5, gp[edi]);
        child(0x1425a6, 0x32a8ed);
        gp[esp] = flags.plus(gp[esp], 12, 4);
        store(0x1425ae, gp[edi] + 2 * gp[esi] - 2, 2, 0);
        finish(0x1425b5);
    }
    // A missing string resolves to the game's empty string. The index
    // and byte buffer pointers can alias the caller's saved operands.
    void lookup() {
        push(0x1a9ee0, gp[esi]);
        gp[esi] = gp[eax] + gp[ecx];
        flags.minus(gp[eax], gp[esi], 4);
        while (less()) {
            flags.logic(gp[eax], 4);
            bool in_range = false;
            if (less()) gp[ecx] = flags.logic(0, 4);
            else {
                gp[ecx] = load(0x1a9ef0, gp[edx] + offsetof(StringTable, count));
                gp[ecx] = flags.increment(gp[ecx], 4, true);
                flags.minus(gp[eax], gp[ecx], 4);
                in_range = flags.zf || less();
            }
            if (!in_range) {
                flags.minus(gp[ecx], gp[eax], 4);
                in_range = flags.zf;
            }
            if (in_range) {
                gp[ecx] = load(0x1a9efc, gp[edx]);
                const auto offset = Word(sizeof(StringRow)) * gp[eax];
                flags.minus(load(0x1a9efe, gp[ecx] + offset), gp[edi], 4);
                if (flags.zf) {
                    gp[ecx] = load(0x1a9f0f, gp[edx]);
                    gp[eax] = load(0x1a9f11, gp[ecx] + offset + offsetof(StringRow, offset));
                    gp[ecx] = load(0x1a9f15, gp[edx] + offsetof(StringTable, text));
                    gp[esi] = pop(0x1a9f18);
                    gp[eax] = flags.plus(gp[eax], gp[ecx], 4);
                    return finish(0x1a9f1b);
                }
            }
            gp[eax] = flags.increment(gp[eax], 4, false);
            flags.minus(gp[eax], gp[esi], 4);
        }
        gp[esi] = pop(0x1a9f08);
        gp[eax] = 0x4486a1;
        finish(0x1a9f0e);
    }
    void resolve() {
        push(0x1a9d90, gp[esi]);
        gp[esi] = gp[eax];
        flags.minus(gp[esi], none, 4);
        if (!flags.zf) {
            constexpr Word language = 0x48c750;
            gp[eax] = load(0x1a9d98, language);
            flags.minus(gp[eax], none, 4);
            if (flags.zf) {
                child(0x1a9da2, 0x33a4a6);
                child(0x1a9da7, 0x11f440);
                store(0x1a9dac, language, 4, gp[eax]);
            }
            gp[ecx] = load(0x1a9db1, native_effect_runtime::definition_table);
            gp[esi] = this->definition_index(gp[esi]);
            gp[esi] = load(0x1a9dc0, gp[esi] + gp[ecx] + 8);
            {
                const Fields<LanguageRange, Notice> language_row(*this, gp[esi] + 16 + 4 * gp[eax]);
                gp[edx] = signed_short(language_row.template get<std::uint16_t>(0x1a9dc4, offsetof(LanguageRange, first)));
                gp[ecx] = signed_short(language_row.template get<std::uint16_t>(0x1a9dc9, offsetof(LanguageRange, count)));
            }
            gp[esi] = load(0x1a9dce, gp[esp] + 8);
            push(0x1a9dd2, gp[edx]);
            gp[edx] = gp[eax] + 14;
            gp[eax] = load(0x1a9dd6, 0x4ecc1c);
            gp[edx] = flags.product(gp[edx], 28);
            gp[edx] = flags.plus(gp[edx], gp[eax], 4);
            child(0x1a9de0, 0x1a9f60);
        }
        gp[esi] = pop(0x1a9de5);
        finish(0x1a9de6, 4);
    }
    void format() {
        byte(eax, 0x1a9f60, gp[edx] + 24);
        gp[esp] = flags.minus(gp[esp], 512, 4);
        if (this->low()) {
            push(0x1a9f6d, 256);
            gp[eax] = gp[esp] + 4;
            push(0x1a9f76, gp[eax]);
            gp[eax] = load(0x1a9f77, gp[esp] + 524);
            child(0x1a9f7e, 0x1a9ee0);
            push(0x1a9f83, gp[eax]);
            child(0x1a9f84, 0x142f40);
            push(0x1a9f89, 255);
            gp[ecx] = gp[esp] + 4;
            push(0x1a9f92, gp[ecx]);
            push(0x1a9f93, gp[esi]);
            child(0x1a9f94, 0x32a8ed);
            gp[esp] = flags.plus(gp[esp], 12, 4);
            store(0x1a9f9c, gp[esi] + 510, 2, 0);
        }
        gp[esp] = flags.plus(gp[esp], 512, 4);
        finish(0x1a9fab, 4);
    }
    // TU1.5 consumes just the lead byte on a malformed sequence. Even
    // a four-byte sequence occupies one 16-bit output element. Keep the
    // original cursor updates when the input and output buffers overlap.
    bool decode() {
        gp[eax] = read(0x142f6e, gp[edi], 1);
        flags.logic(low_byte(gp[eax]), 1);
        set_low_byte(gp[ebx], 1);
        unsigned width = 1;
        if (flags.sf) {
            constexpr std::uint32_t masks[]{0xe0, 0xf0, 0xf8};
            constexpr std::uint32_t prefixes[]{0xc0, 0xe0, 0xf0};
            for (unsigned i = 0; i < 3; ++i) {
                gp[edx] = flags.logic(gp[eax] & masks[i], 4);
                flags.minus(low_byte(gp[edx]), prefixes[i], 1);
                if (flags.zf) {
                    width = i + 2;
                    gp[eax] = flags.logic(gp[eax] & ~masks[i], 4);
                    break;
                }
            }
            if (width == 1) {
                this->clear_low(gp[ebx]);
                return false;
            }
        }
        gp[ecx] = gp[eax];
        gp[esi] = width;
        gp[edx] = 1;
        for (;;) {
            flags.minus(gp[edx], gp[esi], 4);
            if (!less()) return this->low(ebx);
            gp[eax] = read(0x142f8b, gp[edi] + gp[edx], 1);
            gp[ebp] = flags.logic(gp[eax] & ~0xc0u, 4);
            gp[ecx] = flags.shift(gp[ecx], 6, 4);
            set_low_byte(gp[eax], flags.logic(gp[eax] & 0xc0, 1));
            gp[ecx] = flags.logic(gp[ecx] | gp[ebp], 4);
            flags.minus(low_byte(gp[eax]), 0x80, 1);
            if (!flags.zf) this->clear_low(gp[ebx]);
            gp[ebp] = load(0x142fa4, gp[esp] + 20);
            gp[edx] = flags.increment(gp[edx], 4, false);
            if (!this->low(ebx)) return false;
        }
    }
    void convert_text() {
        gp[ecx] = load(0x142f5c, gp[esp] + 20);
        push(0x142f60, gp[ebx]);
        push(0x142f61, gp[esi]);
        push(0x142f62, gp[edi]);
        do {
            gp[eax] = load(0x142f63, gp[esp] + 28);
            gp[edx] = load(0x142f67, gp[esp] + 16);
            gp[edi] = gp[edx] + gp[eax];
            if (decode()) {
                gp[eax] = load(0x14303d, gp[esp] + 16);
                gp[eax] = flags.plus(gp[eax], gp[esi], 4);
            } else {
                gp[eax] = load(0x142fad, gp[esp] + 16);
                gp[eax] = flags.increment(gp[eax], 4, false);
            }
            const auto valid = this->low(ebx);
            store(0x142fb4, gp[esp] + 16, 4, gp[eax]);
            if (valid) {
                flags.minus(gp[ebp], load(0x142fbe, gp[esp] + 36), 4);
                if (less()) {
                    flags.minus(gp[ecx], none, 4);
                    gp[eax] = load(0x142fcd, gp[esp] + 32);
                    store(0x142fd1, gp[eax] + gp[ebp] * 2, 2, gp[ecx] & 0xffff);
                    gp[ebp] = flags.increment(gp[ebp], 4, false);
                    store(0x143053, gp[esp] + 20, 4, gp[ebp]);
                }
            }
            gp[eax] = load(0x143057, gp[esp] + 28);
            gp[edx] = load(0x14305b, gp[esp] + 16);
            flags.minus(read(0x14305f, gp[edx] + gp[eax], 1), 0, 1);
        } while (!flags.zf);
        gp[edi] = pop(0x143069);
        gp[esi] = pop(0x14306a);
        gp[ebx] = pop(0x14306b);
    }
    void convert() {
        gp[esp] = flags.minus(gp[esp], 8, 4);
        gp[eax] = load(0x142f43, gp[esp] + 12);
        byte(ecx, 0x142f47, gp[eax]);
        push(0x142f49, gp[ebp]);
        gp[ebp] = flags.logic(0, 4);
        const auto present = this->low(ecx);
        store(0x142f4e, gp[esp] + 4, 4, gp[ebp]);
        store(0x142f52, gp[esp] + 8, 4, gp[ebp]);
        if (present) convert_text();
        flags.minus(gp[ebp], load(0x14306c, gp[esp] + 24), 4);
        const bool space = less();
        if (space) {
            gp[eax] = load(0x143072, gp[esp] + 20);
            store(0x143076, gp[eax] + gp[ebp] * 2, 2, 0);
        } else if (this->positive(gp[ebp])) {
            gp[ecx] = load(0x143087, gp[esp] + 20);
            store(0x14308b, gp[ecx] + gp[ebp] * 2 - 2, 2, 0);
        }
        gp[ebp] = pop(space ? 0x14307c : 0x143092);
        gp[esp] = flags.plus(gp[esp], 8, 4);
        finish(space ? 0x143080 : 0x143096, 12);
    }
    void execute() {
        if constexpr (Entry == 0x25abde) choose();
        else if constexpr (Entry == 0x25a9af) publish();
        else if constexpr (Entry == 0x1425a0) copy();
        else if constexpr (Entry == 0x1a9ee0) lookup();
        else if constexpr (Entry == 0x1a9d90) resolve();
        else if constexpr (Entry == 0x1a9f60) format();
        else if constexpr (Entry == 0x142f40) convert();
        else static_assert(Entry == 0, "Unknown TU1.5 notice entry");
    }
};

template<Word Entry, Word End, class State, class Route>
Word bridge(State& state, Route route) {
    static const bool reference = native_small_queries_detail::flag("HALO2_REFERENCE_FRAME_NOTICES");
    if (reference) return none;
    using Base = native_effect_runtime::Call<Entry, End, State, Route>;
    Notice<Entry, Base> notice(state, nullptr, nullptr, route);
    return notice.run([&] { notice.execute(); });
}
} // namespace halo2::native_tu15_notice
