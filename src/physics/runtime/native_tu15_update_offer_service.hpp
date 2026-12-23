#pragma once
#include "physics/runtime/native_tu15_update_shape_base.hpp"

namespace halo2::native_update_common::actions {

template<Word Entry, class State, class Route>
struct OfferService : ShapeCalls<Entry, State, Route> {
    using Base = ShapeCalls<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::x; using Base::flags;
    using Base::pop; using Base::call; using Base::tag; using Base::tag_offset; using Base::object_offset;
    struct Stock {
        std::int16_t reserve, loaded;
        std::byte padding[12];
    };
    struct Supply {
        std::byte prefix[8];
        std::int16_t enabled, capacity, reserve;
        std::byte rest[78];
    };
    static_assert(sizeof(Stock) == 16 && sizeof(Supply) == 92);
    static constexpr Word first_stock = 0x22a, quantities = 0x2c0;
    static constexpr Word item_slots = 0x218, current_slots = 0x212;
    static constexpr Word properties = 0x12c, owner = 0x13c;
    static constexpr Word object_headers = 0x4ecbd0, tags = 0x4f0414;

    // Stack locations while EBP is saved. Slot identifiers and the
    // four-byte result remain live across child calls and may alias.
    enum Local : Word {
        empty = 16, paired = 17, has_stock = 18, exclusive = 19,
        hand = 20, item = 24, index = 28, match = 32, definition = 36,
        total = 40, unit_offset = 44, unit = 48, mode = 52, count = 56,
        result_delta = 60, inverse = 64, carried = 68, output = 88
    };
    Word local(Word slot) const { return g[esp] + slot; }
    bool positive() const { return !flags.zf && flags.sf == flags.of; }

    void inspect_stock() {
        g[esi] = f.read(0xcfd27, g[esi] + quantities + 4);
        g[edi] = flags.plus(g[edi], first_stock, 4);
        g[esi] = flags.plus(g[esi], offsetof(Supply, enabled), 4);
        g[ebp] = g[ecx];
        do {
            flags.minus(f.read(0xcfd38, g[esi], 2), 0, 2);
            if (positive()) {
                const Fields stock(s.memory, g[edi], 4);
                if (flags.minus(f.template field<2>(0xcfd3e, stock, offsetof(Stock, loaded)), 0, 2) ||
                    flags.minus(f.template field<2>(0xcfd45, stock, offsetof(Stock, reserve)), 0, 2))
                    s.set(ebx, 1, 1);
                else s.set(edx, 1, 1);
            }
            g[esi] = flags.plus(g[esi], sizeof(Supply), 4);
            g[edi] = flags.plus(g[edi], sizeof(Stock), 4);
            g[ebp] = flags.increment(g[ebp], 4, true);
        } while (!flags.zf);
        if (flags.logic(g[edx], 1) && !flags.logic(g[ebx], 1)) f.store(0xcfd62, local(empty), 1, 1);
    }

    void prepare() {
        g[ecx] = f.read(0xcfcb2, object_headers);
        g[ecx] = f.read(0xcfcb8, g[ecx] + 68);
        g[eax] = flags.shift(object_offset(g[edi]), 2, 4);
        g[edx] = f.read(0xcfcc8, g[ecx] + g[eax] + 8);
        f.store(0xcfccc, g[esp] + 40, g[eax]);
        g[eax] = flags.shift(object_offset(g[esi]), 2, 4);
        g[edi] = f.read(0xcfcdd, g[ecx] + g[eax] + 8);
        g[ecx] = flags.logic(f.read(0xcfce1, g[edi]) & 0xffff, 4);
        f.store(0xcfce9, g[esp] + 44, g[edx]);
        g[edx] = f.read(0xcfced, tags);
        g[ecx] = flags.shift(g[ecx], 4, 4);
        g[esi] = tag(0xcfcf6, g[edx], g[ecx]);
        g[ecx] = f.read(0xcfcfa, g[esi] + quantities);
        s.set(edx, flags.logic(0, 1), 1);
        flags.logic(g[ecx], 4);
        f.push(0xcfd04, g[ebp]);
        f.store(0xcfd05, local(item), g[edi]);
        f.store(0xcfd09, local(definition), g[esi]);
        f.store(0xcfd0d, local(match), none);
        f.store(0xcfd15, local(empty), g[ebx], 1);
        f.store(0xcfd19, local(has_stock), g[ebx], 1);
        f.store(0xcfd1d, local(total), 0);
        if (positive()) inspect_stock();
        g[edx] = f.read(0xcfd67, object_headers);
        g[edx] = f.read(0xcfd6d, g[edx] + 68);
        g[eax] = f.read(0xcfd70, g[edx] + g[eax] + 8);
        g[edx] = f.read(0xcfd74, g[eax]);
        g[eax] = f.read(0xcfd76, tags);
        g[edx] = tag_offset(g[edx]);
        g[eax] = tag(0xcfd84, g[eax], g[edx]);
        g[esi] = f.read(0xcfd88, g[eax] + properties);
        g[edx] = flags.right(g[esi], 22, 4, false);
        if (!flags.logic(g[edx] & 1, 1)) {
            g[edx] = flags.right(g[esi], 23, 4, false);
            flags.logic(g[edx] & 1, 1);
            f.store(0xcfda0, local(paired), 0, 1);
        }
        if (!flags.zf) f.store(0xcfda7, local(paired), 1, 1);
        g[eax] = f.read(0xcfdac, g[eax] + properties);
        g[eax] = flags.right(g[eax], 23, 4, false);
        s.set(eax, flags.logic(g[eax] & 1, 1), 1);
        f.store(0xcfdb7, local(exclusive), g[eax], 1);
        g[eax] = f.read(0xcfdbb, local(unit));
        g[eax] = flags.plus(g[eax], item_slots, 4);
        f.store(0xcfdc4, local(index), 0);
        f.store(0xcfdcc, local(hand), g[eax]);
    }

    bool same_type() {
        g[edx] = f.read(0xcfdd0, local(hand));
        g[eax] = f.read(0xcfdd4, g[edx]);
        if (!flags.minus(g[eax], none, 4)) return false;
        g[edx] = f.read(0xcfddf, object_headers);
        g[edx] = f.read(0xcfde5, g[edx] + 68);
        g[eax] = object_offset(g[eax]);
        g[eax] = f.body(0xcfdf0, g[edx], g[eax]);
        g[edx] = f.read(0xcfdf4, local(item));
        g[eax] = f.read(0xcfdf8, g[eax]);
        if (!flags.minus(f.read(0xcfdfa, g[edx]), g[eax], 4)) return true;
        g[edx] = f.read(0xcfdfe, local(definition));
        return !flags.minus(f.read(0xcfe02, g[edx] + 0x304), g[eax], 4);
    }

    void accumulate() {
        g[ecx] = f.read(0xcfe30, local(hand));
        g[eax] = f.read(0xcfe34, g[ecx]);
        g[ecx] = flags.logic(g[eax] & 0xffff, 4);
        g[edx] = 3*g[ecx];
        g[ecx] = f.read(0xcfe41, object_headers);
        g[ecx] = f.read(0xcfe47, g[ecx] + 68);
        g[esi] = f.body(0xcfe4a, g[ecx], g[edx]);
        call(0xcfe4e, 0x10b0f0);
        if (flags.logic(g[eax], 1)) {
            g[edx] = f.read(0xcfe57, g[esi]);
            g[eax] = f.read(0xcfe59, tags);
            g[edx] = tag_offset(g[edx]);
            g[eax] = tag(0xcfe67, g[eax], g[edx]);
            flags.minus(f.read(0xcfe6b, g[eax] + quantities), g[edi], 4);
            if (!positive()) return;
            g[ecx] = f.read(0xcfe73, g[eax] + quantities + 4);
            g[eax] = signed_word(f.read(0xcfe79, g[ecx] + g[ebp] + offsetof(Supply, reserve), 2));
        } else g[eax] = signed_word(f.read(0xcfe80, g[esi] + g[ebx] + first_stock, 2));
        flags.logic(g[eax], 4);
        if (positive()) {
            g[ecx] = f.read(0xcfe8c, local(total));
            g[ecx] = flags.plus(g[ecx], g[eax], 4);
            f.store(0xcfe92, local(has_stock), 1, 1);
            f.store(0xcfe97, local(total), g[ecx]);
        }
    }

    void inventory() {
        do {
            if (same_type()) {
                if (!flags.minus(f.read(0xcfe0e, local(match)), none, 4)) {
                    g[eax] = f.read(0xcfe15, local(index));
                    f.store(0xcfe19, local(match), g[eax]);
                }
                g[edi] = flags.logic(0, 4);
                flags.logic(g[ecx], 4);
                if (positive()) {
                    g[ebp] = flags.logic(0, 4);
                    g[ebx] = flags.logic(0, 4);
                    do {
                        accumulate();
                        g[edx] = f.read(0xcfe9b, local(definition));
                        g[ecx] = f.read(0xcfe9f, g[edx] + quantities);
                        g[edi] = flags.increment(g[edi], 4, false);
                        g[ebx] = flags.plus(g[ebx], sizeof(Stock), 4);
                        g[ebp] = flags.plus(g[ebp], sizeof(Supply), 4);
                        flags.minus(g[edi], g[ecx], 4);
                    } while (flags.sf != flags.of);
                }
            }
            {
                const Fields slot(s.memory, local(hand), 12);
                g[eax] = f.field(0xcfeb0, slot, index - hand);
                g[esi] = f.field(0xcfeb4, slot, 0);
            }
            g[eax] = flags.increment(g[eax], 4, false);
            g[esi] = flags.plus(g[esi], 4, 4);
            flags.minus(g[eax], 4, 4);
            f.store(0xcfebf, local(index), g[eax]);
            f.store(0xcfec3, local(hand), g[esi]);
        } while (flags.sf != flags.of);
    }

    bool occupied() {
        g[edx] = f.read(0xcff3c, g[ebp] + 68);
        g[eax] = object_offset(g[eax]);
        g[eax] = f.body(0xcff47, g[edx], g[eax]);
        g[edx] = tag_offset(f.read(0xcff4b, g[eax]));
        g[edx] = tag(0xcff56, g[ebx], g[edx]);
        g[edx] = f.read(0xcff5a, g[edx] + properties);
        g[edx] = flags.right(g[edx], 3, 4, false);
        if (flags.logic(g[edx] & 1, 1)) return true;
        s.set(eax, f.read(0xcff68, g[eax] + 0x20c, 1), 1);
        return !flags.minus(g[eax], 1, 1) || !flags.minus(g[eax], 2, 1);
    }
    void inspect_hands() {
        g[eax] = f.read(0xcfecd, local(output));
        g[ebx] = f.read(0xcfed1, tags);
        g[ebp] = f.read(0xcfed7, object_headers);
        g[ecx] = g[eax] + 2;
        g[edx] = local(carried);
        g[edi] = flags.minus(none - 1, g[eax], 4);
        f.store(0xcfeeb, g[eax], 0);
        f.store(0xcfef1, local(index), g[ecx]);
        f.store(0xcfef5, local(hand), g[edx]);
        f.store(0xcfef9, local(inverse), g[edi]);
        do {
            g[edx] = f.read(0xcff00, local(unit_offset));
            f.store(0xcff04, g[ecx] - 2, 1, 1);
            f.store(0xcff08, g[ecx], 1, 1);
            g[eax] = f.read(0xcff0b, g[ebp] + 68);
            g[edx] = f.read(0xcff0e, g[eax] + g[edx] + 8);
            g[eax] = g[edi] + g[ecx];
            const auto slot = std::uint8_t(f.read(0xcff15, g[edx] + g[eax] + current_slots, 1));
            s.set(esi, Word(std::int32_t(std::bit_cast<std::int8_t>(slot))), 2);
            g[eax] = flags.logic(none, 4);
            if (flags.minus(g[esi], none, 2)) {
                g[eax] = signed_word(g[esi]);
                g[eax] = f.read(0xcff2a, g[edx] + item_slots + 4*g[eax]);
            }
            flags.minus(g[eax], none, 4);
            g[edx] = f.read(0xcff34, local(hand));
            f.store(0xcff38, g[edx], g[eax]);
            if (flags.zf) f.store(0xcff7c, g[ecx], 0, 1);
            else if (occupied()) f.store(0xcff76, g[ecx] - 2, 0, 1);
            g[eax] = f.read(0xcff7f, local(hand));
            g[eax] = flags.plus(g[eax], 4, 4);
            g[ecx] = flags.increment(g[ecx], 4, false);
            f.store(0xcff87, local(hand), g[eax]);
            g[eax] = g[edi] + g[ecx];
            flags.minus(g[eax], 2, 4);
        } while (flags.sf != flags.of);
    }

    bool pairs() {
        g[ecx] = f.read(0xcffa6, local(carried));
        if (!flags.minus(g[ecx], none, 4)) return false;
        g[eax] = flags.logic(g[ecx] & 0xffff, 4);
        g[edx] = 3*g[eax];
        g[eax] = f.read(0xcffb9, g[ebp] + 68);
        g[edx] = f.body(0xcffbc, g[eax], g[edx]);
        g[eax] = tag_offset(f.read(0xcffc0, g[edx]));
        g[eax] = tag(0xcffca, g[ebx], g[eax]);
        g[eax] = f.read(0xcffce, g[eax] + properties);
        g[edx] = flags.right(g[eax], 22, 4, false);
        if (flags.logic(g[edx] & 1, 1)) return true;
        g[eax] = flags.right(g[eax], 23, 4, false);
        return flags.logic(g[eax] & 1, 1);
    }
    void restrict_pair() {
        s.set(eax, f.read(0xcff97, local(paired), 1), 1);
        g[edi] = flags.logic(0, 4);
        flags.logic(g[eax], 1);
        f.store(0xcff9f, local(hand), g[edi], 2);
        if (flags.zf) {
            g[ebx] = f.read(0xd0021, local(output));
            f.store(0xd0025, g[ebx] + 1, 0, 1);
            f.store(0xd0029, g[ebx] + 3, 0, 1);
            return;
        }
        if (pairs()) g[ebx] = f.read(0xcfff3, local(output));
        else {
            g[ebx] = f.read(0xcffe5, local(output));
            f.store(0xcffe9, g[ebx] + 1, 0, 1);
            f.store(0xcffed, g[ebx] + 3, 0, 1);
        }
        s.set(eax, f.read(0xcfff7, local(exclusive), 1), 1);
        if (flags.logic(g[eax], 1)) {
            g[eax] = f.read(0xcffff, local(index));
            f.store(0xd0003, g[ebx], 0, 1);
            f.store(0xd0006, g[eax], 0, 1);
        }
        flags.minus(f.read(0xd0009, local(carried) + 4), none, 4);
        s.set(edx, !flags.zf, 1);
        flags.minus(g[ecx], none, 4);
        s.set(eax, !flags.zf, 1);
        f.store(0xd0017, local(hand), g[edx], 1);
        f.store(0xd001b, local(hand) + 1, g[eax], 1);
    }
    bool matches(Word pc) {
        return !flags.minus(g[edx], g[eax], 4) || !flags.minus(f.read(pc, g[ebp] + 0x304), g[eax], 4);
    }
    void compare_held() {
        g[eax] = f.read(0xd0060, local(carried) + g[edi]*4);
        g[edx] = f.read(0xd0064, object_headers);
        g[eax] = flags.logic(g[eax] & 0xffff, 4);
        g[ecx] = 3*g[eax];
        g[eax] = f.read(0xd0072, g[edx] + 68);
        g[ecx] = f.body(0xd0075, g[eax], g[ecx]);
        g[edx] = f.read(0xd0079, local(item));
        g[edx] = f.read(0xd007d, g[edx]);
        g[eax] = f.read(0xd007f, g[ecx]);
        if (matches(0xd0085)) {
            x[0] = f.scalar(0xd008d, g[ecx] + 0x184);
            g[ecx] = f.read(0xd0095, local(item));
            flags.scalar_compare(x[0], f.scalar(0xd0099, g[ecx] + 0x184), false);
            if (!flags.cf && !flags.zf) return;
        }
        if (!matches(0xd00a6) && flags.logic(g[ebx], 1)) return;
        f.store(0xd00b2, g[esi] + 2, 0, 1);
        f.store(0xd00b6, g[esi], 0, 1);
    }
    void check_alternatives() {
        if (!flags.minus(f.read(0xd002d, local(match)), none, 4)) return;
        g[ebp] = f.read(0xd0038, local(definition));
        g[eax] = flags.minus(local(hand), g[ebx], 4);
        g[esi] = g[ebx];
        f.store(0xd0044, local(unit_offset), g[eax]);
        for (;;) {
            s.set(ebx, f.read(0xd0050, g[eax] + g[esi], 1), 1);
            if (!flags.logic(g[ebx], 1)) f.store(0xd0057, g[esi], g[ebx], 1);
            s.set(eax, f.read(0xd0059, g[esi] + 2, 1), 1);
            if (flags.logic(g[eax], 1)) compare_held();
            g[edi] = flags.increment(g[edi], 4, false);
            g[esi] = flags.increment(g[esi], 4, false);
            flags.minus(g[edi], 2, 4);
            if (flags.sf == flags.of) break;
            g[eax] = f.read(0xd004a, local(unit_offset));
        }
        g[ebp] = f.read(0xd00c0, object_headers);
        g[ebx] = f.read(0xd00c6, local(output));
    }

    bool use_definition() {
        if (flags.minus(g[eax], 2, 4) || !flags.logic(f.read(0xd018f, g[edx] + properties, 1) & 1, 1)) return false;
        g[eax] = f.read(0xd019c, g[edx] + 0x154);
        if (!flags.minus(g[eax], none, 4)) return false;
        g[eax] = flags.logic(g[eax] & 0xffff, 4);
        g[ecx] = 3*g[eax];
        g[eax] = f.body(0xd01b3, g[ebx], g[ecx]);
        g[ecx] = f.read(0xd01b7, g[eax] + owner);
        if (!flags.minus(g[ecx], none, 4)) return false;
        g[eax] = f.read(0xd01c2, 0x4f63b8);
        g[eax] = f.read(0xd01c7, g[eax] + 0xc14);
        if (!flags.minus(f.read(0xd01cd, 0x56dfa0 + 4*g[eax]), g[edi], 4)) return false;
        g[eax] = f.read(0xd01d6, 0x4f3218);
        if (flags.minus(f.read(0xd01db, g[eax] + 0x180), 7, 4)) return false;
        g[eax] = flags.shift(1, g[ecx] & 255, 4);
        g[ecx] = f.read(0xd01eb, 0x51df9c);
        g[ecx] = f.read(0xd01f1, g[ecx], 2);
        if (!flags.logic(g[ecx] & g[eax], 4)) return false;
        g[eax] = f.read(0xd01f8, 0x4f3218);
        return flags.logic(f.read(0xd01fd, g[eax] + 0x22c, 1) & 32, 1);
    }
    void amount() {
        g[eax] = f.read(0xd0180, local(mode));
        g[edi] = flags.logic(0, 4);
        if (!use_definition()) {
            g[edi] = signed_word(f.read(0xd0233, g[edx] + g[ebp] + first_stock, 2));
            return;
        }
        g[ecx] = f.read(0xd0206, g[edx]);
        g[eax] = f.read(0xd0208, tags);
        g[ecx] = tag_offset(g[ecx]);
        g[eax] = tag(0xd0216, g[eax], g[ecx]);
        flags.minus(f.read(0xd021a, g[eax] + quantities), g[esi], 4);
        if (!positive()) return;
        g[ecx] = f.read(0xd0222, g[eax] + quantities + 4);
        g[eax] = f.read(0xd0228, local(definition));
        g[edi] = signed_word(f.read(0xd022c, g[ecx] + g[eax] + offsetof(Supply, reserve), 2));
    }

    void total_held() {
        g[eax] = f.read(0xd015f, 0x4f3218);
        g[edx] = f.read(0xd0164, g[eax] + 8);
        g[ecx] = flags.logic(g[ecx] & 0xffff, 4);
        g[eax] = 3*g[ecx];
        g[ebp] = flags.logic(0, 4);
        f.store(0xd0172, local(mode), g[edx]);
        g[edx] = f.body(0xd0176, g[ebx], g[eax]);
        f.store(0xd017a, local(definition), g[ebp]);
        do {
            amount();
            {
                const Fields sums(s.memory, local(match), count - match + 4);
                g[ecx] = f.field(0xd0240, sums, 0);
                g[eax] = f.field(0xd0244, sums, count - match);
            }
            g[ecx] = flags.plus(g[ecx], g[edi], 4);
            f.store(0xd024a, local(match), g[ecx]);
            g[ecx] = f.read(0xd024e, local(definition));
            g[esi] = flags.increment(g[esi], 4, false);
            g[ecx] = flags.plus(g[ecx], sizeof(Supply), 4);
            g[ebp] = flags.plus(g[ebp], sizeof(Stock), 4);
            flags.minus(g[esi], g[eax], 4);
            f.store(0xd025b, local(definition), g[ecx]);
        } while (flags.sf != flags.of);
        g[ebp] = f.read(0xd0265, object_headers);
        g[edi] = f.read(0xd026b, local(unit_offset));
    }
    void compare_totals() {
        s.set(eax, f.read(0xd00e8, local(has_stock), 1), 1);
        if (!flags.logic(g[eax], 1)) {
            f.store(0xd00f0, local(hand) + g[edi], 0, 1);
            return;
        }
        s.set(eax, f.read(0xd00fa, local(hand) + g[edi], 1), 1);
        if (!flags.logic(g[eax], 1)) return;
        g[ecx] = f.read(0xd0106, local(carried) + 4*g[edi]);
        if (!flags.minus(g[ecx], none, 4)) return;
        g[ebx] = f.read(0xd0113, g[ebp] + 68);
        g[esi] = f.read(0xd0116, tags);
        g[eax] = object_offset(g[ecx]);
        g[eax] = f.body(0xd0126, g[ebx], g[eax]);
        g[eax] = f.read(0xd012a, g[eax]);
        g[edx] = tag_offset(g[eax]);
        g[edx] = tag(0xd0137, g[esi], g[edx]);
        g[esi] = f.read(0xd013b, local(item));
        if (flags.minus(g[eax], f.read(0xd013f, g[esi]), 4)) {
            g[ebx] = f.read(0xd0284, local(output));
            return;
        }
        g[edx] = f.read(0xd0147, g[edx] + quantities);
        g[esi] = flags.logic(0, 4);
        flags.minus(g[edx], g[esi], 4);
        f.store(0xd0151, local(match), g[esi]);
        f.store(0xd0155, local(count), g[edx]);
        if (positive()) total_held();
        g[ecx] = f.read(0xd026f, local(match));
        flags.minus(g[ecx], f.read(0xd0273, local(total)), 4);
        g[ebx] = f.read(0xd0277, local(output));
        if (flags.zf) f.store(0xd027d, local(hand) + g[edi], 0, 1);
    }
    void restrict_empty() {
        s.set(eax, f.read(0xd00ca, local(empty), 1), 1);
        if (!flags.logic(g[eax], 1)) return;
        g[edi] = flags.logic(0, 4);
        g[edx] = local(hand);
        g[eax] = flags.minus(g[ebx], g[edx], 4);
        f.store(0xd00e0, local(unit_offset), g[edi]);
        f.store(0xd00e4, local(result_delta), g[eax]);
        do {
            compare_totals();
            s.set(ecx, f.read(0xd0288, local(hand) + g[edi], 1), 1);
            flags.logic(g[ecx], 1);
            g[eax] = local(hand) + g[edi];
            if (flags.zf) {
                g[edx] = f.read(0xd0294, local(result_delta));
                f.store(0xd0298, g[eax] + g[edx], 0, 1);
                g[eax] = f.read(0xd029c, local(index));
                f.store(0xd02a0, g[eax] + g[edi], 0, 1);
            }
            g[edi] = flags.increment(g[edi], 4, false);
            flags.minus(g[edi], 2, 4);
            f.store(0xd02a8, local(unit_offset), g[edi]);
        } while (flags.sf != flags.of);
    }

    bool reject() {
        g[ecx] = g[edi];
        call(0xd02c6, 0x106df0);
        if (flags.logic(g[eax], 1)) {
            g[ecx] = f.read(0xd02cf, local(item - 4));
            x[0] = f.scalar(0xd02d3, g[ecx] + 0x184);
            flags.scalar_compare(x[0], f.scalar(0xd02db, 0x46a0d0), true);
            s.set(eax, flags.bits() | 2u, 1, 8);
            flags.logic((g[eax] >> 8) & 0x44, 1);
            if (!flags.pf) return true;
        }
        s.set(eax, f.read(0xd02e8, local(empty - 4), 1), 1);
        return flags.logic(g[eax], 1);
    }
    Word finish(bool accepted) {
        const Word pc = accepted ? 0xd037e : 0xd0335;
        const Fields stack(s.memory, g[esp], 76);
        g[edi] = f.pop(pc, stack); g[esi] = f.pop(pc + 1, stack);
        s.set(eax, accepted ? g[ebx] : flags.logic(0, 1), 1);
        g[ebx] = f.pop(pc + 4, stack);
        return f.finish(pc + 8, 60, 12, stack);
    }
    bool available() {
        const Fields locals(s.memory, local(index - 4), inverse - index + 4);
        g[eax] = f.field(0xd0314, locals, 0);
        g[ecx] = f.field(0xd0318, locals, inverse - index);
        do {
            s.set(edx, f.read(0xd0320, g[eax] - 2, 1), 1);
            if (flags.logic(g[edx], 1) || flags.minus(f.read(0xd0327, g[eax], 1), 0, 1)) return true;
            g[eax] = flags.increment(g[eax], 4, false);
            g[edx] = g[ecx] + g[eax];
            flags.minus(g[edx], 2, 4);
        } while (flags.sf != flags.of);
        return false;
    }
    bool approve() {
        g[edx] = f.read(0xd0340, g[esi] + owner);
        flags.minus(g[edx], none, 4);
        s.set(ebx, 1, 1);
        if (flags.zf) return true;
        g[ecx] = f.read(0xd034d, 0x4f63b8);
        g[ecx] = f.read(0xd0353, g[ecx] + 0xc14);
        g[ecx] = f.read(0xd0359, 0x56dfa0 + 4*g[ecx]);
        flags.logic(g[ecx], 4);
        s.set(eax, g[ebx], 1);
        if (!flags.zf) {
            g[eax] = f.read(0xd0366, g[ecx]);
            f.push(0xd0368, g[edi]); f.push(0xd0369, g[edx]);
            this->indirect(0xd036a, 0xd036d, g[eax] + 64);
        }
        flags.logic(g[eax], 1);
        s.set(ebx, g[eax], 1);
        return !flags.zf;
    }
    Word run() {
        static_assert(Entry == 0xcfc90);
        g[esp] = flags.minus(g[esp], 60, 4);
        f.push(0xcfc93, g[ebx]); f.push(0xcfc94, g[esi]);
        g[esi] = f.read(0xcfc95, g[esp] + 76);
        f.push(0xcfc99, g[edi]);
        g[edi] = f.read(0xcfc9a, g[esp] + 76);
        f.push(0xcfc9e, none); f.push(0xcfca0, g[edi]);
        g[edx] = g[esi];
        s.set(ebx, flags.logic(0, 1), 1);
        call(0xcfca5, 0xcfb80);
        if (!flags.logic(g[eax], 1)) return finish(true);
        prepare();
        inventory();
        inspect_hands();
        restrict_pair();
        check_alternatives();
        restrict_empty();
        g[esi] = f.read(0xd02b2, local(unit));
        flags.minus(f.read(0xd02b6, g[esi] + properties), none, 4);
        g[edi] = f.read(0xd02bd, g[esp] + 84);
        g[ebp] = pop(0xd02c1);
        if (!flags.zf && reject()) {
            g[edx] = f.read(0xd02f0, local(index - 4));
            f.store(0xd02f4, g[ebx], 0, 1);
            f.store(0xd02f7, g[ebx] + 1, 0, 1);
            f.store(0xd02fb, g[edx], 0, 1);
            f.store(0xd02fe, g[ebx] + 3, 0, 1);
        }
        g[eax] = f.read(0xd0302, g[esi] + owner);
        if (flags.minus(g[eax], none, 4)) {
            f.push(0xd030d, g[ebx]);
            f.push(0xd030e, g[edi]);
            call(0xd030f, 0x153460);
        }
        if (!available()) return finish(false);
        if (approve()) {
            g[ecx] = f.read(0xd0373, g[esp] + 76);
            g[eax] = g[edi];
            call(0xd0379, 0x10b160);
        }
        return finish(true);
    }
};
} // namespace halo2::native_update_common::actions
