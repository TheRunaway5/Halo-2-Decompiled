#pragma once
#include "physics/runtime/native_tu15_observed_contact_frame.hpp"
#include <cstdlib>

namespace halo2::native_contact_notifications {
using namespace native_tu15_contact;
enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };

inline bool admitted(SourcePhysicsContactImage image) {
    static const bool reference = std::getenv("HALO2_REFERENCE_CONTACT_NOTIFICATIONS") != nullptr;
    return !reference && image == SourcePhysicsContactImage::TitleUpdate15;
}

// 31FEE0 and 3224D0 walk the per-body and shared listener arrays in
// reverse order, then compact null entries. A listener can remove itself
// or relocate the entire array. Reload the pointer for every iteration.
template<class State, Word Delta> struct Contacts : Frame<State, Delta> {
    using Base = Frame<State, Delta>;
    using Base::s;
    using Base::gp;
    using Base::at;
    using Base::push;
    using Base::pop;
    using Base::read;
    using Base::store;
    using Base::finish;
    using Base::flags;
    using Base::indirect;

    template<bool Shared, class Dispatch> void notify(Dispatch dispatch) {
        constexpr Word list = Shared ? 0xb4 : 0x60;
        constexpr Word start = Shared ? 0x3224d0 : 0x31fee0;
        push(start, gp[ebx]);
        gp[ebx] = read(start + 1, gp[esp] + 12);
        push(start + 5, gp[esi]);
        gp[esi] = read(start + 6, gp[esp] + 12);
        push(start + 10, gp[edi]);
        store(start + 11, gp[ebx] + 16, 4, Shared ? 0 : gp[esi]);
        gp[edi] = read(Shared ? 0x3224e2 : 0x31feee, gp[esi] + list + 4);
        at(Shared ? 0x3224e8 : 0x31fef1); gp[edi] = flags.increment(gp[edi], 4, true);
        at(Shared ? 0x3224e9 : 0x31fef2);
        if (!flags.sf) {
            if constexpr (Shared) at(0x3224eb);
            constexpr Word fetch = Shared ? 0x3224f6 : 0x31fef7;
            do {
                gp[eax] = read(Shared ? 0x3224f0 : 0x31fef4, gp[esi] + list);
                gp[ecx] = read(fetch, gp[eax] + gp[edi] * 4);
                at(fetch + 3); flags.logic(gp[ecx], 4);
                at(fetch + 5);
                if (!flags.zf) {
                    gp[edx] = read(fetch + 7, gp[ecx]);
                    push(fetch + 9, gp[ebx]);
                    indirect(fetch + 10, fetch + 13, gp[edx] + 4, dispatch);
                }
                at(fetch + 13); gp[edi] = flags.increment(gp[edi], 4, true);
                at(fetch + 14);
            } while (!flags.sf);
        }
        gp[edx] = read(Shared ? 0x322506 : 0x31ff07, gp[esi] + list + 4);
        at(Shared ? 0x32250c : 0x31ff0a); gp[edx] = flags.increment(gp[edx], 4, true);
        at(Shared ? 0x32250d : 0x31ff0b);
        if (!flags.sf) {
            at(Shared ? 0x32250f : 0x31ff0d);
            do {
                gp[eax] = read(Shared ? 0x322510 : 0x31ff10, gp[esi] + list);
                flags.minus(read(Shared ? 0x322516 : 0x31ff13, gp[eax] + gp[edx] * 4), 0, 4);
                at(Shared ? 0x32251a : 0x31ff17);
                if (flags.zf) {
                    gp[ebx] = read(Shared ? 0x32251c : 0x31ff19, gp[esi] + list + 4);
                    at(Shared ? 0x322522 : 0x31ff1c); gp[ebx] = flags.increment(gp[ebx], 4, true);
                    at(Shared ? 0x322523 : 0x31ff1d); gp[ecx] = gp[ebx];
                    at(Shared ? 0x322525 : 0x31ff1f); flags.minus(gp[edx], gp[ecx], 4);
                    store(Shared ? 0x322527 : 0x31ff21, gp[esi] + list + 4, 4, gp[ebx]);
                    at(Shared ? 0x32252d : 0x31ff24); gp[eax] = gp[edx];
                    at(Shared ? 0x32252f : 0x31ff26);
                    if (flags.sf != flags.of) shift_tail<Shared>();
                }
                at(Shared ? 0x32254b : 0x31ff44); gp[edx] = flags.increment(gp[edx], 4, true);
                at(Shared ? 0x32254c : 0x31ff45);
            } while (!flags.sf);
        }
        constexpr Word end = Shared ? 0x32254e : 0x31ff47;
        pop(end, edi);
        pop(end + 1, esi);
        pop(end + 2, ebx);
        finish(end + 3, 0);
    }

    template<bool Shared> void shift_tail() {
        constexpr Word list = Shared ? 0xb4 : 0x60;
        if constexpr (!Shared) at(0x31ff28);
        do {
            gp[ecx] = read(Shared ? 0x322531 : 0x31ff30, gp[esi] + list);
            gp[edi] = read(Shared ? 0x322537 : 0x31ff33, gp[ecx] + gp[eax] * 4 + 4);
            at(Shared ? 0x32253b : 0x31ff37); gp[ecx] += gp[eax] * 4;
            store(Shared ? 0x32253e : 0x31ff3a, gp[ecx], 4, gp[edi]);
            gp[ecx] = read(Shared ? 0x322540 : 0x31ff3c, gp[esi] + list + 4);
            at(Shared ? 0x322546 : 0x31ff3f); gp[eax] = flags.increment(gp[eax], 4, false);
            at(Shared ? 0x322547 : 0x31ff40); flags.minus(gp[eax], gp[ecx], 4);
            at(Shared ? 0x322549 : 0x31ff42);
        } while (flags.sf != flags.of);
    }

    template<class Global, class Each, class Point, class Queue>
    void removed(Global global, Each each, Point point, Queue queue) {
        at(0x322f70); gp[esp] = flags.minus(gp[esp], 20, 4);
        push(0x322f73, gp[ebx]);
        push(0x322f74, gp[ebp]);
        gp[ebp] = read(0x322f75, gp[esp] + 32);
        push(0x322f79, gp[esi]);
        at(0x322f7a); gp[esi] = gp[ecx];
        gp[ecx] = read(0x322f7c, gp[esi] + 8);
        gp[ebx] = read(0x322f7f, gp[esi] + 32);
        push(0x322f82, gp[edi]);
        gp[edi] = read(0x322f83, gp[esi] + 28);
        at(0x322f86); gp[eax] = gp[esp] + 16;
        push(0x322f8a, gp[eax]);
        push(0x322f8b, gp[ecx]);
        store(0x322f8c, gp[esp] + 24, 2, gp[ebp] & 0xffff);
        store(0x322f91, gp[esp] + 28, 4, gp[esi]);
        store(0x322f95, gp[esp] + 32, 4, gp[edi]);
        store(0x322f99, gp[esp] + 36, 4, gp[ebx]);
        push(0x322f9d, 0x322fa2); global(s);
        gp[eax] = read(0x322fa2, gp[edi] + 0x64);
        at(0x322fa5); gp[esp] = flags.plus(gp[esp], 8, 4);
        at(0x322fa8); flags.logic(gp[eax], 4);
        at(0x322faa);
        if (!flags.zf) {
            at(0x322fac); gp[edx] = gp[esp] + 16;
            push(0x322fb0, gp[edx]);
            push(0x322fb1, gp[edi]);
            push(0x322fb2, 0x322fb7); each(s);
            at(0x322fb7); gp[esp] = flags.plus(gp[esp], 8, 4);
        }
        gp[eax] = read(0x322fba, gp[ebx] + 0x64);
        at(0x322fbd); flags.logic(gp[eax], 4);
        at(0x322fbf);
        if (!flags.zf) {
            at(0x322fc1); gp[eax] = gp[esp] + 16;
            push(0x322fc5, gp[eax]);
            push(0x322fc6, gp[ebx]);
            push(0x322fc7, 0x322fcc); each(s);
            at(0x322fcc); gp[esp] = flags.plus(gp[esp], 8, 4);
        }
        at(0x322fcf); gp[edi] = gp[esi] + 16;
        push(0x322fd2, gp[ebp]);
        at(0x322fd3); gp[ecx] = gp[edi];
        push(0x322fd5, 0x322fda); point(s);
        gp[eax] = read(0x322fda, gp[esi] + 0xa4);
        at(0x322fe0); flags.logic(gp[eax], 4);
        at(0x322fe2);
        if (flags.zf) {
            gp[eax] = read(0x322fe4, gp[esi] + 8);
            gp[ebx] = Word(std::bit_cast<std::int8_t>(std::uint8_t(read(0x322fe7, gp[eax] + 0x12c, 1))));
            push(0x322fee, gp[edi]);
            at(0x322fef); gp[ecx] = gp[esp] + 44;
            store(0x322ff3, gp[eax] + 0x12c, 1, 0);
            push(0x322ffa, gp[ecx]);
            gp[ecx] = read(0x322ffb, gp[esi] + 8);
            push(0x322ffe, 0x323003); queue(s);
            gp[edx] = read(0x323003, gp[esi] + 8);
            store(0x323006, gp[edx] + 0x12c, 1, gp[ebx] & 0xff);
        }
        pop(0x32300c, edi);
        pop(0x32300d, esi);
        pop(0x32300e, ebp);
        pop(0x32300f, ebx);
        at(0x323010); gp[esp] = flags.plus(gp[esp], 20, 4);
        finish(0x323013, 4);
    }

    void accumulate() {
        gp[edx] = read(0x3200b0, gp[esp] + 8);
        gp[eax] = read(0x3200b4, gp[edx]);
        push(0x3200b6, gp[esi]);
        gp[esi] = read(0x3200b7, gp[ecx] + 8);
        at(0x3200ba); flags.minus(gp[esi], gp[eax], 4);
        at(0x3200bc);
        if (!flags.zf && flags.sf == flags.of) { at(0x3200be); gp[eax] = gp[esi]; }
        store(0x3200c0, gp[ecx] + 8, 4, gp[eax]);
        gp[esi] = read(0x3200c3, gp[edx] + 4);
        at(0x3200c6); flags.minus(gp[eax], gp[esi], 4);
        at(0x3200c8);
        if (flags.zf || flags.sf != flags.of) { at(0x3200ca); gp[eax] = gp[esi]; }
        gp[esi] = read(0x3200cc, gp[ecx] + 12);
        store(0x3200cf, gp[ecx] + 8, 4, gp[eax]);
        gp[eax] = read(0x3200d2, gp[edx] + 4);
        at(0x3200d5); gp[esi] = flags.plus(gp[esi], gp[eax], 4);
        store(0x3200d7, gp[ecx] + 12, 4, gp[esi]);
        gp[eax] = read(0x3200da, gp[edx] + 8);
        gp[esi] = read(0x3200dd, gp[ecx] + 16);
        at(0x3200e0); gp[esi] = flags.plus(gp[esi], gp[eax], 4);
        gp[eax] = read(0x3200e2, gp[ecx] + 24);
        store(0x3200e5, gp[ecx] + 16, 4, gp[esi]);
        gp[edx] = read(0x3200e8, gp[edx] + 12);
        at(0x3200eb); gp[eax] = flags.plus(gp[eax], gp[edx], 4);
        store(0x3200ed, gp[ecx] + 24, 4, gp[eax]);
        pop(0x3200f0, esi);
        finish(0x3200f1, 8);
    }

    // 20D8B0 initializes the pair record in field order. Its two vector
    // sources can alias the destination. The final pair of halfwords is
    // one unaligned store only when the caller supplied the pair.
    void packet() {
        store(0x20d8b0, gp[eax], 1, gp[edx] & 0xff);
        const auto field = [&](Word offset, Word load_pc, Word store_pc, Word size) {
            s.set(edx, read(load_pc, gp[esp] + offset, size), size, 0);
            store(store_pc, gp[eax] + offset, size, s.reg(edx, size, 0));
        };
        field(4, 0x20d8b2, 0x20d8b6, 4);
        field(8, 0x20d8b9, 0x20d8bd, 4);
        field(12, 0x20d8c0, 0x20d8c5, 2);
        field(16, 0x20d8c9, 0x20d8cd, 4);
        field(20, 0x20d8d0, 0x20d8d4, 4);
        field(24, 0x20d8d7, 0x20d8dc, 2);
        push(0x20d8e0, gp[ebx]);
        push(0x20d8e1, gp[esi]);
        gp[esi] = read(0x20d8e2, gp[esp] + 0x24);
        gp[ebx] = read(0x20d8e6, gp[esi]);
        at(0x20d8e8); gp[edx] = gp[eax] + 0x1c;
        store(0x20d8eb, gp[edx], 4, gp[ebx]);
        gp[ebx] = read(0x20d8ed, gp[esi] + 4);
        store(0x20d8f0, gp[edx] + 4, 4, gp[ebx]);
        gp[esi] = read(0x20d8f3, gp[esi] + 8);
        store(0x20d8f6, gp[edx] + 8, 4, gp[esi]);
        gp[esi] = read(0x20d8f9, gp[ecx]);
        at(0x20d8fb); gp[edx] = gp[eax] + 0x28;
        store(0x20d8fe, gp[edx], 4, gp[esi]);
        gp[esi] = read(0x20d900, gp[ecx] + 4);
        store(0x20d903, gp[edx] + 4, 4, gp[esi]);
        gp[ecx] = read(0x20d906, gp[ecx] + 8);
        push(0x20d909, gp[edi]);
        gp[edi] = read(0x20d90a, gp[esp] + 0x30);
        at(0x20d90e); flags.logic(gp[edi], 4);
        store(0x20d910, gp[edx] + 8, 4, gp[ecx]);
        gp[edx] = read(0x20d913, gp[esp] + 0x2c);
        store(0x20d917, gp[eax] + 0x34, 4, gp[edx]);
        store(0x20d91a, gp[eax] + 0x38, 1, 0);
        at(0x20d91e);
        if (flags.zf) {
            pop(0x20d920, edi);
            at(0x20d921); gp[ecx] = flags.logic(~0u, 4);
            pop(0x20d924, esi);
            store(0x20d925, gp[eax] + 0x3a, 2, 0xffff);
            store(0x20d929, gp[eax] + 0x3c, 2, 0xffff);
            pop(0x20d92d, ebx);
            finish(0x20d92e, 36);
        } else {
            gp[ecx] = read(0x20d931, gp[edi]);
            pop(0x20d933, edi);
            pop(0x20d934, esi);
            store(0x20d935, gp[eax] + 0x3a, 4, gp[ecx]);
            pop(0x20d938, ebx);
            finish(0x20d939, 36);
        }
    }

    // 22E0D0, both sides use the object type byte as the x86 shift
    // count. Only those selecting bit zero test bit 11 of the body.
    template<bool Second> void check_type() {
        constexpr auto value = Second ? edx : ebx;
        constexpr auto body = Second ? ebp : esi;
        constexpr Word start = Second ? 0x22e128 : 0x22e0ee;
        at(Second ? 0x22e121 : 0x22e0e9);
        if (!flags.zf) {
            gp[ecx] = read(Second ? 0x22e123 : 0x22e0eb, gp[edi] + 0x44);
            if constexpr (Second) {
                at(0x22e126); gp[eax] = gp[body];
            }
            at(start); gp[eax] = flags.logic(gp[eax] & 65535, 4);
            at(start + 5); gp[eax] *= 5;
            at(start + 8); gp[eax] = flags.shift(gp[eax], 5, 4);
            gp[eax] = read(start + 11, gp[eax] + gp[ecx] + 8);
            gp[ecx] = read(start + 15, gp[edx] + 0x44);
            at(start + 18); gp[eax] = flags.logic(gp[eax] & 65535, 4);
            at(start + 23); gp[eax] *= 3;
            s.set(ecx, read(start + 26, gp[ecx] + 4 * gp[eax] + 3, 1), 1, 0);
            at(start + 30); gp[value] = 1;
            at(start + 35); gp[value] = flags.shift(gp[value], gp[ecx] & 255, 4);
            at(start + 37); flags.logic(gp[value] & 1, 1);
            at(start + 40);
            if (!flags.zf) {
                at(start + 42); s.set(value, 1, 1, 0);
                at(start + 44);
                return;
            }
        }
        at(start + 46); s.set(value, flags.logic(0, 1), 1, 0);
    }

    void eligible() {
        gp[edx] = read(0x22e0d0, 0x4ecbd0);
        push(0x22e0d6, gp[ebx]);
        push(0x22e0d7, gp[ebp]);
        gp[ebp] = read(0x22e0d8, gp[esp] + 12);
        push(0x22e0dc, gp[esi]);
        at(0x22e0dd); gp[esi] = gp[eax];
        at(0x22e0df); flags.minus(gp[esi], ~0u, 4);
        push(0x22e0e2, gp[edi]);
        gp[edi] = read(0x22e0e3, 0x52be5c);
        check_type<false>();
        at(0x22e11e); flags.minus(gp[ebp], ~0u, 4);
        check_type<true>();
        at(0x22e158); flags.logic(gp[ebx] & 255, 1);
        at(0x22e15a); s.set(eax, 1, 1, 0);
        at(0x22e15c); s.set(ecx, gp[eax] & 255, 1, 0);
        at(0x22e15e);
        if (!flags.zf) {
            at(0x22e160); gp[esi] = flags.logic(gp[esi] & 65535, 4);
            at(0x22e166); gp[eax] = gp[esi] * 5;
            gp[esi] = read(0x22e169, gp[edi] + 0x44);
            at(0x22e16c); gp[eax] = flags.shift(gp[eax], 5, 4);
            gp[eax] = read(0x22e16f, gp[eax] + gp[esi] + 4);
            at(0x22e173); gp[eax] = flags.right(gp[eax], 11, 4, false);
            at(0x22e176); s.set(eax, flags.logic(gp[eax] & gp[ecx] & 255, 1), 1, 0);
        }
        at(0x22e178); flags.logic(gp[edx] & 255, 1);
        at(0x22e17a);
        if (!flags.zf) {
            gp[edx] = read(0x22e17c, gp[edi] + 0x44);
            at(0x22e17f); gp[ebp] = flags.logic(gp[ebp] & 65535, 4);
            at(0x22e185); gp[ecx] = gp[ebp];
            at(0x22e187); gp[ecx] *= 5;
            at(0x22e18a); gp[ecx] = flags.shift(gp[ecx], 5, 4);
            gp[ecx] = read(0x22e18d, gp[ecx] + gp[edx] + 4);
            at(0x22e191); gp[ecx] = flags.right(gp[ecx], 11, 4, false);
            at(0x22e194); s.set(ecx, flags.logic(gp[ecx] & 1, 1), 1, 0);
        }
        at(0x22e197); flags.logic(gp[eax] & 255, 1);
        pop(0x22e199, edi);
        pop(0x22e19a, esi);
        pop(0x22e19b, ebp);
        pop(0x22e19c, ebx);
        at(0x22e19d);
        if (!flags.zf) {
            at(0x22e19f); flags.logic(gp[ecx] & 255, 1);
            at(0x22e1a1);
            if (!flags.zf) {
                at(0x22e1a3); gp[eax] = 1;
                finish(0x22e1a8, 4);
                return;
            }
        }
        at(0x22e1ab); gp[eax] = flags.logic(0, 4);
        finish(0x22e1ad, 4);
    }

    // 2F3140 selects the 32-by-32 shape dispatch entry from both virtual
    // type calls. The dispatch table uses cdecl even though the queries
    // themselves are thiscall.
    template<class Dispatch> void select_pair(Dispatch dispatch) {
        push(0x2f3140, gp[ebx]);
        push(0x2f3141, gp[ebp]);
        gp[ebp] = read(0x2f3142, gp[esp] + 12);
        gp[ecx] = read(0x2f3146, gp[ebp]);
        gp[eax] = read(0x2f3149, gp[ecx]);
        push(0x2f314b, gp[esi]);
        push(0x2f314c, gp[edi]);
        gp[edi] = read(0x2f314d, gp[esp] + 28);
        gp[ebx] = read(0x2f3151, gp[edi]);
        indirect(0x2f3153, 0x2f3156, gp[eax] + 0x14, dispatch);
        gp[ecx] = read(0x2f3156, gp[esp] + 24);
        gp[ecx] = read(0x2f315a, gp[ecx]);
        gp[edx] = read(0x2f315c, gp[ecx]);
        at(0x2f315e); gp[esi] = gp[eax];
        indirect(0x2f3160, 0x2f3163, gp[edx] + 0x14, dispatch);
        gp[ecx] = read(0x2f3163, gp[esp] + 24);
        at(0x2f3167); gp[esi] = flags.shift(gp[esi], 5, 4);
        at(0x2f316a); gp[esi] = flags.plus(gp[esi], gp[eax], 4);
        gp[eax] = read(0x2f316c, gp[esp] + 32);
        gp[esi] = read(0x2f3170, gp[ebx] + 4 * gp[esi] + 0x18c);
        push(0x2f3177, gp[eax]);
        push(0x2f3178, gp[edi]);
        push(0x2f3179, gp[ecx]);
        push(0x2f317a, gp[ebp]);
        this->call(0x2f317b, 0x2f317d, gp[esi], dispatch);
        at(0x2f317d); gp[esp] = flags.plus(gp[esp], 16, 4);
        pop(0x2f3180, edi);
        pop(0x2f3181, esi);
        pop(0x2f3182, ebp);
        pop(0x2f3183, ebx);
        finish(0x2f3184, 0);
    }

    // 2F8300 installs the real FS exception record while the temporary
    // transform is live. The type-five branch has its own child and return PC.
    template<class Dispatch, class Transform, class Initialize>
    void construct(Dispatch dispatch, Transform transform, Initialize initialize) {
        push(0x2f8300, gp[ebp]);
        at(0x2f8301); gp[ebp] = gp[esp];
        at(0x2f8303); gp[esp] = flags.logic(gp[esp] & ~15u, 4);
        push(0x2f8306, ~0u);
        push(0x2f8308, 0x37ea08);
        gp[eax] = read(0x2f830d, s.fs_base);
        push(0x2f8313, gp[eax]);
        store(0x2f8314, s.fs_base, 4, gp[esp]);
        at(0x2f831b); gp[esp] = flags.minus(gp[esp], 0x48, 4);
        gp[eax] = read(0x2f831e, gp[ebp] + 16);
        push(0x2f8321, gp[ebx]);
        push(0x2f8322, gp[esi]);
        at(0x2f8323); gp[esi] = gp[ecx];
        push(0x2f8325, gp[edi]);
        store(0x2f8326, gp[esp] + 12, 4, gp[esi]);
        store(0x2f832a, gp[esi] + 8, 4, gp[eax]);
        gp[ecx] = read(0x2f832d, gp[ebp] + 12);
        gp[eax] = read(0x2f8330, gp[ebp] + 8);
        store(0x2f8333, gp[esi], 4, 0x41cd08);
        gp[edi] = read(0x2f8339, gp[ecx]);
        gp[ecx] = read(0x2f833b, gp[ecx] + 8);
        gp[edx] = read(0x2f833e, gp[eax] + 8);
        gp[ebx] = read(0x2f8341, gp[eax]);
        at(0x2f8343); gp[ecx] = flags.plus(gp[ecx], 32, 4);
        push(0x2f8346, gp[ecx]);
        at(0x2f8347); gp[edx] = flags.plus(gp[edx], 32, 4);
        push(0x2f834a, gp[edx]);
        at(0x2f834b); gp[ecx] = gp[esp] + 24;
        store(0x2f834f, gp[esp] + 0x64, 4, 0);
        push(0x2f8357, 0x2f835c); transform(s);
        gp[eax] = read(0x2f835c, gp[edi]);
        at(0x2f835e); gp[ecx] = gp[edi];
        indirect(0x2f8360, 0x2f8363, gp[eax] + 0x14, dispatch);
        at(0x2f8363); flags.minus(gp[eax], 5, 4);
        at(0x2f8366);
        if (flags.zf) {
            at(0x2f8368); gp[ecx] = gp[esp] + 16;
            push(0x2f836c, gp[ecx]);
            push(0x2f836d, gp[edi]);
            push(0x2f836e, gp[ebx]);
            at(0x2f836f); gp[ecx] = gp[esi] + 12;
            this->call(0x2f8372, 0x2f8377, 0x309150, dispatch);
            at(0x2f8377);
        } else {
            at(0x2f8379); gp[edx] = gp[esp] + 16;
            push(0x2f837d, gp[edx]);
            push(0x2f837e, gp[edi]);
            push(0x2f837f, gp[ebx]);
            at(0x2f8380); gp[ecx] = gp[esi] + 12;
            push(0x2f8383, 0x2f8388); initialize(s);
        }
        gp[ecx] = read(0x2f8388, gp[esp] + 0x54);
        store(0x2f838c, gp[esi] + 0x18, 4, 0);
        pop(0x2f8393, edi);
        store(0x2f8394, gp[esi] + 0x2c, 4, 0xbf800000);
        at(0x2f839b); gp[eax] = gp[esi];
        pop(0x2f839d, esi);
        store(0x2f839e, s.fs_base, 4, gp[ecx]);
        pop(0x2f83a5, ebx);
        at(0x2f83a6); gp[esp] = gp[ebp];
        pop(0x2f83a8, ebp);
        finish(0x2f83a9, 12);
    }

    template<class Dispatch, class Construct>
    void allocate(Dispatch dispatch, Construct construct_pair) {
        push(0x2e4eb0, ~0u);
        push(0x2e4eb2, 0x37deeb);
        gp[eax] = read(0x2e4eb7, s.fs_base);
        push(0x2e4ebd, gp[eax]);
        store(0x2e4ebe, s.fs_base, 4, gp[esp]);
        push(0x2e4ec5, gp[ecx]);
        gp[ecx] = read(0x2e4ec6, 0x48c938);
        gp[eax] = read(0x2e4ecc, gp[ecx]);
        push(0x2e4ece, gp[esi]);
        push(0x2e4ecf, 0x1a);
        push(0x2e4ed1, 0x100);
        indirect(0x2e4ed6, 0x2e4ed9, gp[eax] + 16, dispatch);
        at(0x2e4ed9); gp[esi] = gp[eax];
        store(0x2e4edb, gp[esi] + 4, 2, 0x100);
        store(0x2e4ee1, gp[esp] + 4, 4, gp[esi]);
        gp[ecx] = read(0x2e4ee5, gp[esp] + 36);
        gp[edx] = read(0x2e4ee9, gp[esp] + 28);
        gp[eax] = read(0x2e4eed, gp[esp] + 24);
        push(0x2e4ef1, gp[ecx]);
        push(0x2e4ef2, gp[edx]);
        push(0x2e4ef3, gp[eax]);
        at(0x2e4ef4); gp[ecx] = gp[esi];
        store(0x2e4ef6, gp[esp] + 28, 4, 0);
        push(0x2e4efe, 0x2e4f03); construct_pair(s);
        gp[ecx] = read(0x2e4f03, gp[esp] + 8);
        store(0x2e4f07, gp[esi], 4, 0x41c370);
        store(0x2e4f0d, gp[esi] + 0xf0, 4, 0);
        at(0x2e4f17); gp[eax] = gp[esi];
        pop(0x2e4f19, esi);
        store(0x2e4f1a, s.fs_base, 4, gp[ecx]);
        at(0x2e4f21); gp[esp] = flags.plus(gp[esp], 16, 4);
        finish(0x2e4f24, 0);
    }

    void property_2002() {
        gp[edx] = read(0x1d75b0, gp[ecx] + 0x34);
        push(0x1d75b3, gp[esi]);
        at(0x1d75b4); gp[eax] = flags.logic(0, 4);
        at(0x1d75b6); flags.logic(gp[edx], 4);
        at(0x1d75b8);
        if (!flags.zf && flags.sf == flags.of) {
            gp[esi] = read(0x1d75ba, gp[ecx] + 0x30);
            at(0x1d75bd); gp[ecx] = gp[esi];
            at(0x1d75bf);
            do {
                flags.minus(read(0x1d75c0, gp[ecx]), 0x2002, 4);
                at(0x1d75c6);
                if (flags.zf) {
                    gp[eax] = read(0x1d75d4, gp[esi] + 8 * gp[eax] + 4);
                    pop(0x1d75d8, esi);
                    finish(0x1d75d9, 0);
                    return;
                }
                at(0x1d75c8); gp[eax] = flags.increment(gp[eax], 4, false);
                at(0x1d75c9); gp[ecx] = flags.plus(gp[ecx], 8, 4);
                at(0x1d75cc); flags.minus(gp[eax], gp[edx], 4);
                at(0x1d75ce);
            } while (flags.sf != flags.of);
        }
        at(0x1d75d0); gp[eax] = flags.logic(0, 4);
        pop(0x1d75d2, esi);
        finish(0x1d75d3, 0);
    }

    // 1D8970 fills the removed slot with the last 72-byte row. REP
    // re-enters the observation site after every committed dword, including
    // the last one. Aliases, DF and a fault partway through are observable.
    template<class Release, class Notify> void remove_row(Release release, Notify notify) {
        gp[eax] = read(0x1d8970, gp[esp] + 4);
        push(0x1d8974, gp[ebx]);
        push(0x1d8975, gp[ebp]);
        gp[ebp] = read(0x1d8976, gp[esp] + 16);
        push(0x1d897a, gp[esi]);
        push(0x1d897b, gp[edi]);
        gp[edi] = read(0x1d897c, gp[eax] + 0x88);
        at(0x1d8982); gp[ebp] *= 9;
        at(0x1d8986); gp[ebp] = flags.shift(gp[ebp], 3, 4);
        s.set(ebx, read(0x1d8989, gp[edi] + gp[ebp] + 0x44, 1), 1, 0);
        const Word index = read(0x1d898d, gp[edi] + gp[ebp] + 0x45, 1);
        gp[edx] = (index ^ 128u) - 128u;
        gp[esi] = read(0x1d8992, gp[edi] + gp[ebp] + 8);
        at(0x1d8996); gp[edi] = flags.plus(gp[edi], gp[ebp], 4);
        at(0x1d8998); s.set(ebx, flags.right(gp[ebx] & 255, 5, 1, false), 1, 0);
        at(0x1d899b); s.set(ebx, flags.logic(gp[ebx] & 1, 1), 1, 0);
        at(0x1d899e); flags.minus(gp[esi], ~0u, 4);
        store(0x1d89a1, gp[esp] + 24, 4, gp[edx]);
        at(0x1d89a5);
        if (!flags.zf) {
            gp[ecx] = read(0x1d89a7, 0x52d68c);
            gp[edx] = read(0x1d89ad, gp[ecx] + 0x44);
            at(0x1d89b0); gp[eax] = gp[esi];
            at(0x1d89b2); gp[eax] = flags.logic(gp[eax] & 65535, 4);
            at(0x1d89b7); gp[eax] *= 5;
            at(0x1d89ba); gp[eax] = flags.shift(gp[eax], 5, 4);
            at(0x1d89bd); gp[eax] = flags.plus(gp[eax], gp[edx], 4);
            push(0x1d89bf, 0x1d89c4); release(s);
            gp[edx] = read(0x1d89c4, gp[esp] + 24);
            gp[eax] = read(0x1d89c8, gp[esp] + 20);
            store(0x1d89cc, gp[edi] + 8, 4, ~0u);
        }
        gp[esi] = read(0x1d89d3, gp[eax] + 0x8c);
        gp[edi] = read(0x1d89d9, gp[eax] + 0x88);
        at(0x1d89df); gp[esi] = flags.increment(gp[esi], 4, true);
        at(0x1d89e0); gp[ecx] = gp[esi];
        at(0x1d89e2); gp[ecx] *= 9;
        store(0x1d89e5, gp[eax] + 0x8c, 4, gp[esi]);
        at(0x1d89eb); gp[esi] = gp[edi] + 8 * gp[ecx];
        at(0x1d89ee); gp[edi] = flags.plus(gp[edi], gp[ebp], 4);
        at(0x1d89f0); gp[ecx] = 18;
        at(0x1d89f5);
        while (gp[ecx]) {
            const Word value = r(s.memory, gp[esi], 4);
            w(s.memory, s.observe, this->pc(0x1d89f5), gp[edi], 4, value);
            const Word stride = s.other_flags & 1024 ? -4u : 4u;
            gp[esi] += stride;
            gp[edi] += stride;
            --gp[ecx];
            at(0x1d89f5);
        }
        pop(0x1d89f7, edi);
        pop(0x1d89f8, esi);
        pop(0x1d89f9, ebp);
        at(0x1d89fa); flags.logic(gp[ebx] & 255, 1);
        pop(0x1d89fc, ebx);
        at(0x1d89fd);
        if (!flags.zf) {
            gp[ecx] = read(0x1d89ff, gp[eax] + 0x70);
            push(0x1d8a02, gp[eax]);
            push(0x1d8a03, gp[edx]);
            at(0x1d8a04); gp[edx] *= 3;
            at(0x1d8a07); gp[edx] = flags.shift(gp[edx], 5, 4);
            at(0x1d8a0a); gp[edx] = flags.plus(gp[edx], gp[ecx], 4);
            push(0x1d8a0c, gp[edx]);
            push(0x1d8a0d, 0x1d8a12); notify(s);
        }
        finish(0x1d8a12, 8);
    }

    // 281F10 asks the virtual shape owners before either 1D7530 lookup.
    // A callback can change the other owner, so take each read in order.
    template<class Dispatch, class Lookup> void test_pair(Dispatch dispatch, Lookup lookup) {
        gp[eax] = read(0x281f10, gp[esp] + 4);
        gp[edx] = read(0x281f14, gp[eax] + 24);
        push(0x281f17, gp[ebx]);
        at(0x281f18); gp[ecx] = 1;
        at(0x281f1d); flags.minus(gp[edx], gp[ecx], 4);
        push(0x281f1f, gp[esi]);
        push(0x281f20, gp[edi]);
        at(0x281f21);
        if (flags.zf) {
            gp[esi] = read(0x281f23, gp[eax] + 32);
            at(0x281f26);
        } else {
            at(0x281f28); gp[esi] = flags.logic(0, 4);
        }
        gp[eax] = read(0x281f2a, gp[esp] + 20);
        flags.minus(read(0x281f2e, gp[eax] + 24), gp[ecx], 4);
        at(0x281f31);
        if (flags.zf) {
            gp[edi] = read(0x281f33, gp[eax] + 32);
            at(0x281f36);
        } else {
            at(0x281f38); gp[edi] = flags.logic(0, 4);
        }
        at(0x281f3a); s.set(ebx, flags.logic(0, 1), 1, 0);
        const auto missing = [&] {
            pop(0x282001, edi);
            pop(0x282002, esi);
            at(0x282003); s.set(eax, gp[ebx] & 255, 1, 0);
            pop(0x282005, ebx);
            finish(0x282006, 8);
        };
        const auto accepted = [&] {
            pop(0x281ff9, edi);
            pop(0x281ffa, esi);
            at(0x281ffb); s.set(eax, 1, 1, 0);
            pop(0x281ffd, ebx);
            finish(0x281ffe, 8);
        };
        at(0x281f3c); flags.logic(gp[esi], 4);
        at(0x281f3e);
        if (flags.zf) return missing();
        at(0x281f44); flags.logic(gp[edi], 4);
        at(0x281f46);
        if (flags.zf) return missing();
        s.set(eax, read(0x281f4c, gp[esi] + 64, 1), 1, 0);
        at(0x281f4f); flags.logic(gp[eax] & 255, 1);
        at(0x281f51);
        if (!flags.zf) return accepted();
        s.set(eax, read(0x281f57, gp[edi] + 64, 1), 1, 0);
        at(0x281f5a); flags.logic(gp[eax] & 255, 1);
        at(0x281f5c);
        if (!flags.zf) return accepted();
        gp[ecx] = read(0x281f62, gp[esi] + 60);
        gp[eax] = read(0x281f65, gp[ecx]);
        indirect(0x281f67, 0x281f6a, gp[eax] + 24, dispatch);
        at(0x281f6a); flags.minus(gp[eax], 6, 4);
        at(0x281f6d);
        if (flags.zf) return accepted();
        gp[ecx] = read(0x281f73, gp[edi] + 60);
        gp[edx] = read(0x281f76, gp[ecx]);
        indirect(0x281f78, 0x281f7b, gp[edx] + 24, dispatch);
        at(0x281f7b); flags.minus(gp[eax], 6, 4);
        at(0x281f7e);
        if (flags.zf) return accepted();
        at(0x281f80); gp[ecx] = gp[esi];
        push(0x281f82, 0x281f87); lookup(s);
        at(0x281f87); gp[esi] = gp[eax];
        at(0x281f89); flags.minus(gp[esi], ~0u, 4);
        at(0x281f8c);
        if (flags.zf) return missing();
        at(0x281f8e); gp[ecx] = gp[edi];
        push(0x281f90, 0x281f95); lookup(s);
        at(0x281f95); flags.minus(gp[eax], ~0u, 4);
        at(0x281f98);
        if (flags.zf) return missing();
        gp[ecx] = read(0x281f9a, 0x52be5c);
        gp[edx] = read(0x281fa0, gp[ecx] + 0x44);
        gp[ecx] = read(0x281fa3, 0x4ecbd0);
        at(0x281fa9); gp[esi] = flags.logic(gp[esi] & 65535, 4);
        at(0x281faf); gp[eax] = gp[esi] * 5;
        at(0x281fb2); gp[eax] = flags.shift(gp[eax], 5, 4);
        gp[eax] = read(0x281fb5, gp[eax] + gp[edx] + 8);
        gp[edx] = read(0x281fb9, gp[ecx] + 0x44);
        at(0x281fbc); gp[eax] = flags.logic(gp[eax] & 65535, 4);
        at(0x281fc1); gp[eax] *= 3;
        s.set(ecx, read(0x281fc4, gp[edx] + 4 * gp[eax] + 3, 1), 1, 0);
        at(0x281fc8); flags.minus(gp[ecx] & 255, 1, 1);
        at(0x281fcb); gp[eax] = gp[edx] + 4 * gp[eax];
        at(0x281fce);
        if (!flags.zf) {
            at(0x281fd0); s.set(edx, gp[ecx] & 255, 1, 0);
            at(0x281fd2); flags.minus(gp[edx] & 255, 1, 1);
            at(0x281fd5);
        }
        if (flags.zf) {
            at(0x281fdb); s.set(edx, flags.logic(0, 1), 1, 0);
        } else {
            at(0x281fd7); s.set(edx, 1, 1, 0);
            at(0x281fd9);
        }
        at(0x281fdd); flags.minus(gp[ecx] & 255, 1, 1);
        at(0x281fe0);
        if (!flags.zf) {
            flags.minus(read(0x281fe2, gp[eax] + 3, 1), 1, 1);
            at(0x281fe6);
        }
        if (flags.zf) {
            flags.minus(gp[ecx] & 255, read(0x281fe8, gp[eax] + 3, 1), 1);
            at(0x281feb);
            if (!flags.zf) return accepted();
        }
        at(0x281fed); flags.logic(gp[edx] & 255, 1);
        at(0x281fef);
        if (!flags.zf) return accepted();
        pop(0x281ff1, edi);
        pop(0x281ff2, esi);
        at(0x281ff3); s.set(eax, flags.logic(0, 1), 1, 0);
        pop(0x281ff5, ebx);
        finish(0x281ff6, 8);
    }
};
} // namespace halo2::native_contact_notifications
