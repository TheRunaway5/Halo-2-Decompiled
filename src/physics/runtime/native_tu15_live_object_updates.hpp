#pragma once
#include "physics/runtime/native_tu15_observed_contact_frame.hpp"

#include "physics/runtime/native_tu15_portal_predicate_leaves.hpp"
#include "physics/runtime/native_tu15_register_block.hpp"

namespace halo2::native_live_object {
using namespace native_tu15_contact;
enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };

// Motion callbacks share the live object and stack with their callers.
// Publish each store in order, including successive changes to the same
// record. An observer can inspect or reject any one of those writes.
template<class State> struct Update : Frame<State, 0> {
    using Base = Frame<State, 0>;
    using Base::s;
    using Base::gp;
    using Base::flags;
    using Base::at;
    using Base::read;
    using Base::store;
    using Base::push;
    using Base::pop;
    using Base::finish;
    using Base::indirect;

    void byte(unsigned reg, Word value) { gp[reg] = (gp[reg] & ~0xffu) | (value & 0xffu); }
    void half(unsigned reg, Word value) { gp[reg] = (gp[reg] & ~0xffffu) | (value & 0xffffu); }

    // 1EEB50. The four stack booleans modify the existing bits one at
    // a time. Reload the record after every write, including the first
    // provisional mask and the intervening one-byte clear.
    template<Word Site, Word Offset, Word Mask, unsigned Reg>
    void update_flag() {
        flags.minus(read(Site, gp[esp] + Offset, 1), gp[ecx] & 0xffu, 1);
        gp[Reg] = read(Site + 4, gp[eax] + 24);
        if constexpr (Mask == 2) store(0x1eeb9b, gp[eax] + 20, 1, gp[ecx] & 0xffu);
        constexpr Word branch = Site + (Mask == 2 ? 10 : 7);
        at(branch);
        if (flags.zf) {
            at(branch + 7); gp[Reg] = flags.logic(gp[Reg] & ~Mask, 4);
        } else {
            at(branch + 2); gp[Reg] = flags.logic(gp[Reg] | Mask, 4);
            at(branch + 5);
        }
        store(branch + 10, gp[eax] + 24, 4, gp[Reg]);
    }

    void motion_record() {
        gp[edx] = read(0x1eeb50, gp[ecx] + 8);
        store(0x1eeb53, gp[eax] + 4, 4, gp[edx]);
        gp[edx] = read(0x1eeb56, gp[ecx] + 12);
        store(0x1eeb59, gp[eax] + 8, 4, gp[edx]);
        gp[edx] = read(0x1eeb5c, gp[esp] + 12);
        store(0x1eeb60, gp[eax] + 12, 4, gp[edx]);
        gp[ecx] = read(0x1eeb63, gp[ecx], 1);
        gp[edx] = read(0x1eeb66, gp[esp] + 4);
        store(0x1eeb6a, gp[eax], 4, gp[edx]);
        gp[edx] = read(0x1eeb6c, gp[esp] + 8);
        store(0x1eeb70, gp[eax] + 64, 4, gp[edx]);
        at(0x1eeb73); gp[edx] = flags.logic(0, 4);
        store(0x1eeb75, gp[eax] + 16, 4, gp[ecx]);
        at(0x1eeb78); gp[ecx] = flags.logic(0, 4);
        at(0x1eeb7a); flags.minus(gp[ebx] & 0xffu, gp[ecx] & 0xffu, 1);
        at(0x1eeb7c); byte(edx, !flags.zf);
        push(0x1eeb7f, gp[ebp]);
        gp[ebp] = read(0x1eeb80, gp[esp] + 36);
        store(0x1eeb84, gp[eax] + 24, 4, gp[ecx]);
        push(0x1eeb87, gp[esi]);
        gp[esi] = read(0x1eeb88, gp[esp] + 48);
        push(0x1eeb8c, gp[edi]);
        gp[edi] = read(0x1eeb8d, gp[esp] + 48);
        store(0x1eeb91, gp[eax] + 24, 4, gp[edx]);
        update_flag<0x1eeb94, 28, 2, edx>();
        update_flag<0x1eebab, 32, 4, edx>();
        update_flag<0x1eebbf, 36, 8, edx>();
        update_flag<0x1eebd3, 40, 16, ecx>();

        // All three sources may alias the destination or one another.
        gp[edx] = read(0x1eebe7, gp[ebp]);
        at(0x1eebea); gp[ecx] = gp[eax] + 28;
        store(0x1eebed, gp[ecx], 4, gp[edx]);
        gp[edx] = read(0x1eebef, gp[ebp] + 4);
        store(0x1eebf2, gp[ecx] + 4, 4, gp[edx]);
        gp[edx] = read(0x1eebf5, gp[ebp] + 8);
        store(0x1eebf8, gp[ecx] + 8, 4, gp[edx]);
        gp[edx] = read(0x1eebfb, gp[edi]);
        at(0x1eebfd); gp[ecx] = gp[eax] + 40;
        store(0x1eec00, gp[ecx], 4, gp[edx]);
        gp[edx] = read(0x1eec02, gp[edi] + 4);
        store(0x1eec05, gp[ecx] + 4, 4, gp[edx]);
        gp[edx] = read(0x1eec08, gp[edi] + 8);
        store(0x1eec0b, gp[ecx] + 8, 4, gp[edx]);
        gp[ecx] = read(0x1eec0e, gp[esi]);
        at(0x1eec10); gp[eax] = flags.plus(gp[eax], 52, 4);
        store(0x1eec13, gp[eax], 4, gp[ecx]);
        gp[edx] = read(0x1eec15, gp[esi] + 4);
        store(0x1eec18, gp[eax] + 4, 4, gp[edx]);
        gp[ecx] = read(0x1eec1b, gp[esi] + 8);
        pop(0x1eec1e, edi);
        pop(0x1eec1f, esi);
        store(0x1eec20, gp[eax] + 8, 4, gp[ecx]);
        pop(0x1eec23, ebp);
        finish(0x1eec24, 40);
    }

    // 1F47E0. Select a movement event by the signed remainder of the
    // tick plus the low object index. Preserve negative remainders and
    // the high 24 bits of the caller's result on the suppressed path.
    template<class Event> void movement_event(Event emit) {
        push(0x1f47e0, gp[ebx]);
        push(0x1f47e1, gp[esi]);
        gp[esi] = read(0x1f47e2, 0x4ecc20);
        gp[ecx] = read(0x1f47e8, gp[esi] + 0x230);
        at(0x1f47ee); byte(ebx, flags.logic(0, 1));
        at(0x1f47f0); flags.logic(gp[ecx], 4);
        at(0x1f47f2);
        if (!flags.zf && flags.sf == flags.of) {
            gp[eax] = read(0x1f47f4, 0x51df54);
            gp[eax] = read(0x1f47f9, gp[eax] + 8);
            at(0x1f47fc); gp[edx] = gp[edi];
            at(0x1f47fe); gp[edx] = flags.logic(gp[edx] & 0xffffu, 4);
            at(0x1f4804); gp[eax] = flags.plus(gp[eax], gp[edx], 4);
            at(0x1f4806); gp[edx] = si(gp[eax]) < 0 ? ~0u : 0u;
            at(0x1f4807); s.quotient(gp[ecx], true);
            at(0x1f4809); gp[eax] = 1;
            push(0x1f480e, gp[ebp]);
            gp[ebp] = read(0x1f480f, 0x52be6c);
            at(0x1f4815); gp[ecx] = gp[edx];
            at(0x1f4817); gp[ecx] = flags.logic(gp[ecx] & 31, 4);
            at(0x1f481a); gp[eax] = flags.shift(gp[eax], gp[ecx], 4);
            at(0x1f481c); gp[ecx] = gp[edx];
            at(0x1f481e); gp[ecx] = flags.right(gp[ecx], 5, 4, true);
            flags.logic(read(0x1f4821, gp[ebp] + gp[ecx] * 4) & gp[eax], 4);
            pop(0x1f4825, ebp);
            at(0x1f4826);
            if (flags.zf) {
                gp[eax] = read(0x1f4828, gp[esi] + 0x234);
                at(0x1f482e); gp[eax] += gp[edx] * 2;
                half(eax, read(0x1f4831, gp[eax], 2));
                at(0x1f4834); flags.minus(gp[eax] & 0xffffu, 0xffffu, 2);
                at(0x1f4838);
                if (!flags.zf) {
                    at(0x1f483a); gp[ecx] = Word(std::int16_t(gp[eax]));
                    push(0x1f483d, gp[ecx]);
                    at(0x1f483e); gp[eax] = gp[edi];
                    push(0x1f4840, 0x1f4845);
                    emit(s);
                    pop(0x1f4845, esi);
                    pop(0x1f4846, ebx);
                    return finish(0x1f4847, 0);
                }
            }
        }
        pop(0x1f4848, esi);
        at(0x1f4849); byte(eax, gp[ebx]);
        pop(0x1f484b, ebx);
        finish(0x1f484c, 0);
    }

    // 1DF5B0. Ask twice, reloading the owner between virtual calls.
    // The old reference can be retained, revived at count one, or freed.
    template<class Replace, class Dispatch>
    void replace_reference(Replace replace, Dispatch dispatch) {
        byte(eax, read(0x1df5b0, 0x48b887, 1));
        at(0x1df5b5); flags.logic(gp[eax] & 0xffu, 1);
        push(0x1df5b7, gp[ebx]);
        gp[ebx] = read(0x1df5b8, gp[esp] + 8);
        at(0x1df5bc);
        if (!flags.zf) {
            gp[ecx] = read(0x1df5be, gp[edi] + 60);
            gp[eax] = read(0x1df5c1, gp[ecx]);
            indirect(0x1df5c3, 0x1df5c6, gp[eax] + 24, dispatch);
            at(0x1df5c6); flags.minus(gp[eax], 7, 4);
            at(0x1df5c9);
        }
        if (!flags.zf) {
            gp[ecx] = read(0x1df5cb, gp[edi] + 60);
            gp[edx] = read(0x1df5ce, gp[ecx]);
            indirect(0x1df5d0, 0x1df5d3, gp[edx] + 24, dispatch);
            at(0x1df5d3); flags.minus(gp[eax], 6, 4);
            at(0x1df5d6);
        }
        if (!flags.zf) {
            gp[eax] = read(0x1df5d8, gp[esp] + 12);
            push(0x1df5dc, gp[ebp]);
            push(0x1df5dd, gp[esi]);
            gp[esi] = read(0x1df5de, gp[edi] + 12);
            push(0x1df5e1, gp[eax]);
            push(0x1df5e2, gp[edi]);
            push(0x1df5e3, gp[esi]);
            at(0x1df5e4); gp[ecx] = gp[ebx];
            push(0x1df5e6, 0x1df5eb);
            replace(s);

            const Word before = read(0x1df5eb, gp[esi] + 6, 2);
            w(s.memory, s.observe, 0x1df5eb, gp[esi] + 6, 2, flags.increment(before, 2, true));
            flags.minus(read(0x1df5ef, gp[esi] + 6, 2), 0, 2);
            at(0x1df5f4); gp[ebp] = gp[eax];
            at(0x1df5f6);
            if (flags.zf) {
                push(0x1df5f8, gp[esi]);
                this->call(0x1df5f9, 0x1df5fe, 0x283450, dispatch);
                at(0x1df5fe); gp[esp] = flags.plus(gp[esp], 4, 4);
                at(0x1df601); flags.logic(gp[eax] & 0xffu, 1);
                at(0x1df603);
                if (!flags.zf) {
                    store(0x1df605, gp[esi] + 6, 2, 1);
                    store(0x1df60b, gp[edi] + 12, 4, gp[ebp]);
                    gp[eax] = read(0x1df60e, gp[ebx] + 4);
                    pop(0x1df611, esi);
                    at(0x1df612); gp[eax] = flags.logic(gp[eax] | 16, 4);
                    store(0x1df615, gp[ebx] + 4, 4, gp[eax]);
                    pop(0x1df618, ebp);
                    at(0x1df619); gp[eax] = gp[edi];
                    pop(0x1df61b, ebx);
                    return finish(0x1df61c, 8);
                }
                gp[edx] = read(0x1df61f, gp[esi]);
                push(0x1df621, 1);
                at(0x1df623); gp[ecx] = gp[esi];
                indirect(0x1df625, 0x1df627, gp[edx], dispatch);
            }
            store(0x1df627, gp[edi] + 12, 4, gp[ebp]);
            gp[eax] = read(0x1df62a, gp[ebx] + 4);
            at(0x1df62d); gp[eax] = flags.logic(gp[eax] | 16, 4);
            pop(0x1df630, esi);
            store(0x1df631, gp[ebx] + 4, 4, gp[eax]);
            pop(0x1df634, ebp);
        }
        at(0x1df635); gp[eax] = gp[edi];
        pop(0x1df637, ebx);
        finish(0x1df638, 8);
    }

    // 1EDD10. Reuse the image's checked jump-table decoder. The child can
    // change both indices, so compare them only after it has returned.
    template<class Lookup, class Decode, class Dispatch>
    void contact_record(Lookup lookup, Decode decode, Dispatch dispatch) {
        push(0x1edd10, gp[esi]);
        at(0x1edd11); gp[esi] = gp[ecx];
        push(0x1edd13, gp[edi]);
        at(0x1edd14); gp[edi] = gp[eax];
        store(0x1edd16, gp[esi] + 8, 4, ~0u);
        store(0x1edd1d, gp[esi] + 12, 4, ~0u);
        store(0x1edd24, gp[esi], 4, ~0u);
        store(0x1edd2a, gp[esi] + 4, 4, 1);
        gp[eax] = read(0x1edd31, gp[ebx], 1);
        at(0x1edd34); gp[eax] = flags.increment(gp[eax], 4, true);
        switch (decode(read(0x1edd35, 0x1edd84 + gp[eax] * 4), s.image)) {
        case 0x1edd3c:
            push(0x1edd3c, gp[esi]);
            at(0x1edd3d); gp[ecx] = gp[ebx] + 16;
            push(0x1edd40, gp[ecx]);
            push(0x1edd41, 0x1edd46);
            lookup(s);
            at(0x1edd46);
            break;
        case 0x1edd48:
            push(0x1edd48, gp[edi]);
            push(0x1edd49, gp[esi]);
            at(0x1edd4a); gp[edi] = gp[ebx] + 16;
            this->call(0x1edd4d, 0x1edd52, 0x1f5780, dispatch);
            at(0x1edd52);
            break;
        case 0x1edd54:
            at(0x1edd54); gp[edi] = flags.plus(gp[edi], 76, 4);
            gp[eax] = read(0x1edd57, gp[edi]);
            at(0x1edd59); gp[edx] = gp[ebx] + 16;
            store(0x1edd5c, gp[edx], 4, gp[eax]);
            gp[ecx] = read(0x1edd5e, gp[edi] + 4);
            store(0x1edd61, gp[edx] + 4, 4, gp[ecx]);
            gp[eax] = read(0x1edd64, gp[edi] + 8);
            store(0x1edd67, gp[edx] + 8, 4, gp[eax]);
            break;
        case 0x1edd6a:
            break;
        default:
            throw std::runtime_error("Required original solver dispatch target unavailable");
        }
        gp[eax] = read(0x1edd6a, gp[ebx] + 8);
        gp[esi] = read(0x1edd6d, gp[esi]);
        at(0x1edd6f); flags.minus(gp[esi], gp[eax], 4);
        at(0x1edd71);
        if (flags.zf) {
            store(0x1edd73, gp[ebx] + 12, 4, gp[esi]);
        } else {
            at(0x1edd79); flags.minus(gp[eax], ~0u, 4);
            at(0x1edd7c);
            if (flags.zf) {
                pop(0x1edd7e, edi);
                store(0x1edd7f, gp[ebx] + 12, 4, gp[eax]);
                pop(0x1edd82, esi);
                return finish(0x1edd83, 0);
            }
        }
        pop(0x1edd76, edi);
        pop(0x1edd77, esi);
        finish(0x1edd78, 0);
    }

    // Repeat stores are restartable. The observer gets the initial PC,
    // and then the same PC once more after each completed iteration.
    template<Word Site, Word Width> void clear_units() {
        at(Site);
        while (gp[ecx]) {
            w(s.memory, s.observe, Site, gp[edi], Width, gp[eax]);
            gp[edi] += (s.other_flags & 0x400u) ? 0u - Width : Width;
            --gp[ecx];
            at(Site);
        }
    }

    void mark_activity() {
        half(ecx, read(0x1d1e60, gp[eax] + 0x254, 2));
        at(0x1d1e67); flags.logic(gp[ecx] & 0xffffu, 2);
        at(0x1d1e6a);
        if (flags.sf != flags.of) return;
        at(0x1d1e6c); flags.minus(gp[ecx] & 0xffffu, gp[ebp] & 0xffffu, 2);
        at(0x1d1e6f);
        if (flags.sf == flags.of) return;
        at(0x1d1e71); gp[ecx] = Word(std::int16_t(gp[ecx]));
        at(0x1d1e74); gp[edx] = gp[ecx];
        at(0x1d1e76); gp[edx] = flags.right(gp[edx], 5, 4, true);
        at(0x1d1e79); gp[eax] = gp[ebx] + gp[edx] * 4;
        at(0x1d1e7c); gp[ecx] = flags.logic(gp[ecx] & 31, 4);
        at(0x1d1e7f); gp[edx] = 1;
        at(0x1d1e84); gp[edx] = flags.shift(gp[edx], gp[ecx], 4);
        const Word bits = read(0x1d1e86, gp[eax]);
        w(s.memory, s.observe, 0x1d1e86, gp[eax], 4, flags.logic(bits | gp[edx], 4));
    }

    // 1D1E00. Clear the supplied bitmap and enumerate the active entries.
    // The index and limit comparisons are signed 16-bit operations.
    template<class Next> void activity_bitmap(Next next) {
        at(0x1d1e00); gp[esp] = flags.minus(gp[esp], 24, 4);
        push(0x1d1e03, gp[ebp]);
        half(ebp, read(0x1d1e04, gp[esp] + 32, 2));
        at(0x1d1e09); gp[ecx] = Word(std::int16_t(gp[ebp]));
        at(0x1d1e0c); gp[ecx] = flags.plus(gp[ecx], 31, 4);
        at(0x1d1e0f); gp[ecx] = flags.right(gp[ecx], 5, 4, true);
        at(0x1d1e12); gp[ecx] = flags.shift(gp[ecx], 2, 4);
        at(0x1d1e15); gp[edx] = gp[ecx];
        at(0x1d1e17); gp[ecx] = flags.right(gp[ecx], 2, 4, false);
        push(0x1d1e1a, gp[edi]);
        at(0x1d1e1b); gp[eax] = flags.logic(0, 4);
        at(0x1d1e1d); gp[edi] = gp[ebx];
        clear_units<0x1d1e1f, 4>();
        at(0x1d1e21); gp[ecx] = gp[edx];
        at(0x1d1e23); gp[ecx] = flags.logic(gp[ecx] & 3, 4);
        clear_units<0x1d1e26, 1>();
        gp[eax] = read(0x1d1e28, 0x5020a8);
        byte(ecx, read(0x1d1e2d, gp[eax] + 1, 1));
        at(0x1d1e30); flags.logic(gp[ecx] & 0xffu, 1);
        at(0x1d1e32);
        if (flags.zf) {
            pop(0x1d1ea0, edi);
            at(0x1d1ea1); byte(eax, 1);
            pop(0x1d1ea3, ebp);
            at(0x1d1ea4); gp[esp] = flags.plus(gp[esp], 24, 4);
            return finish(0x1d1ea7, 4);
        }
        gp[ecx] = read(0x1d1e34, 0x5020c8);
        at(0x1d1e3a); gp[eax] = flags.logic(~0u, 4);
        push(0x1d1e3d, gp[esi]);
        at(0x1d1e3e); gp[esi] = gp[esp] + 12;
        store(0x1d1e42, gp[esp] + 16, 4, gp[ecx]);
        store(0x1d1e46, gp[esp] + 24, 4, gp[eax]);
        store(0x1d1e4a, gp[esp] + 20, 4, gp[eax]);
        store(0x1d1e4e, gp[esp] + 28, 1, 1);
        push(0x1d1e53, 0x1d1e58);
        next(s);
        at(0x1d1e58); flags.logic(gp[eax], 4);
        at(0x1d1e5a);
        if (!flags.zf) {
            at(0x1d1e5c);
            do {
                mark_activity();
                at(0x1d1e88); gp[esi] = gp[esp] + 12;
                push(0x1d1e8c, 0x1d1e91);
                next(s);
                at(0x1d1e91); flags.logic(gp[eax], 4);
                at(0x1d1e93);
            } while (!flags.zf);
        }
        pop(0x1d1e95, esi);
        pop(0x1d1e96, edi);
        at(0x1d1e97); byte(eax, 1);
        pop(0x1d1e99, ebp);
        at(0x1d1e9a); gp[esp] = flags.plus(gp[esp], 24, 4);
        finish(0x1d1e9d, 4);
    }

    // 1DE810. A group with no entries sets its bit. For a populated
    // group, only a failed test on an enabled entry sets it. A negative
    // length is distinct from zero and leaves the cleared bit alone.
    template<class Test> bool group_matches(Test test) {
        gp[eax] = read(0x1de860, gp[esi] + 8);
        at(0x1de863); flags.minus(gp[eax], gp[edx], 4);
        at(0x1de865);
        if (flags.zf) return true;
        store(0x1de867, gp[esp] + 24, 4, gp[edx]);
        at(0x1de86b);
        if (flags.zf || flags.sf != flags.of) return false;
        store(0x1de86d, gp[esp] + 16, 4, gp[edx]);
        do {
            gp[ecx] = read(0x1de871, gp[esi] + 12);
            gp[edx] = read(0x1de874, gp[esp] + 16);
            byte(eax, read(0x1de878, gp[ecx] + gp[edx] + 4, 1));
            at(0x1de87c); gp[ecx] = flags.plus(gp[ecx], gp[edx], 4);
            at(0x1de87e); flags.logic(gp[eax] & 1, 1);
            at(0x1de880);
            if (!flags.zf) {
                gp[edx] = read(0x1de882, gp[esp] + 32);
                gp[eax] = read(0x1de886, gp[edx] + 8);
                gp[edx] = Word(std::int16_t(read(0x1de889, gp[ecx] + 2, 2)));
                gp[ecx] = Word(std::int16_t(read(0x1de88d, gp[ecx], 2)));
                push(0x1de890, gp[edx]);
                push(0x1de891, gp[ecx]);
                push(0x1de892, 0x1de897);
                test(s);
                at(0x1de897); flags.logic(gp[eax] & 0xffu, 1);
                at(0x1de899);
                if (flags.zf) return true;
            }
            gp[eax] = read(0x1de89b, gp[esp] + 24);
            gp[edx] = read(0x1de89f, gp[esp] + 16);
            gp[ecx] = read(0x1de8a3, gp[esi] + 8);
            at(0x1de8a6); gp[eax] = flags.increment(gp[eax], 4, false);
            at(0x1de8a7); gp[edx] = flags.plus(gp[edx], 12, 4);
            at(0x1de8aa); flags.minus(gp[eax], gp[ecx], 4);
            store(0x1de8ac, gp[esp] + 24, 4, gp[eax]);
            store(0x1de8b0, gp[esp] + 16, 4, gp[edx]);
            at(0x1de8b4);
        } while (flags.sf != flags.of);
        at(0x1de8b6);
        return false;
    }

    template<class Test> void group_bitmap(Test test) {
        gp[eax] = read(0x1de810, gp[esp] + 8);
        gp[eax] = read(0x1de814, gp[eax] + 72);
        gp[ecx] = read(0x1de817, gp[eax] + 48);
        at(0x1de81a); gp[esp] = flags.minus(gp[esp], 12, 4);
        push(0x1de81d, gp[ebx]);
        at(0x1de81e); gp[edx] = flags.logic(0, 4);
        at(0x1de820); gp[ebx] = flags.logic(0, 4);
        at(0x1de822); flags.minus(gp[ecx], gp[edx], 4);
        at(0x1de824);
        if (!flags.zf && flags.sf == flags.of) {
            push(0x1de82a, gp[ebp]);
            push(0x1de82b, gp[esi]);
            push(0x1de82c, gp[edi]);
            store(0x1de82d, gp[esp] + 20, 4, gp[edx]);
            at(0x1de831);
            for (;;) {
                gp[esi] = read(0x1de835, gp[eax] + 52);
                gp[ebp] = read(0x1de838, gp[esp] + 20);
                gp[eax] = read(0x1de83c, gp[esp] + 40);
                at(0x1de840); gp[esi] = flags.plus(gp[esi], gp[ebp], 4);
                at(0x1de842); gp[ecx] = gp[ebx];
                at(0x1de844); gp[ecx] = flags.logic(gp[ecx] & 31, 4);
                at(0x1de847); gp[ebp] = 1;
                at(0x1de84c); gp[ebp] = flags.shift(gp[ebp], gp[ecx], 4);
                at(0x1de84e); gp[ecx] = gp[ebx];
                at(0x1de850); gp[ecx] = flags.right(gp[ecx], 5, 4, true);
                at(0x1de853); gp[edi] = gp[eax] + gp[ecx] * 4;
                gp[eax] = read(0x1de856, gp[edi]);
                at(0x1de858); gp[ecx] = gp[ebp];
                at(0x1de85a); gp[ecx] = ~gp[ecx];
                at(0x1de85c); gp[eax] = flags.logic(gp[eax] & gp[ecx], 4);
                store(0x1de85e, gp[edi], 4, gp[eax]);
                if (group_matches(test)) {
                    const Word mask = read(0x1de8b8, gp[edi]);
                    w(s.memory, s.observe, 0x1de8b8, gp[edi], 4, flags.logic(mask | gp[ebp], 4));
                }
                const Word offset = read(0x1de8ba, gp[esp] + 20);
                w(s.memory, s.observe, 0x1de8ba, gp[esp] + 20, 4, flags.plus(offset, 24, 4));
                gp[edx] = read(0x1de8bf, gp[esp] + 36);
                gp[eax] = read(0x1de8c3, gp[edx] + 72);
                gp[ecx] = read(0x1de8c6, gp[eax] + 48);
                at(0x1de8c9); gp[ebx] = flags.increment(gp[ebx], 4, false);
                at(0x1de8ca); flags.minus(gp[ebx], gp[ecx], 4);
                at(0x1de8cc);
                if (flags.sf == flags.of) break;
                at(0x1de833); gp[edx] = flags.logic(0, 4);
            }
            pop(0x1de8d2, edi);
            pop(0x1de8d3, esi);
            pop(0x1de8d4, ebp);
        }
        pop(0x1de8d5, ebx);
        at(0x1de8d6); gp[esp] = flags.plus(gp[esp], 12, 4);
        finish(0x1de8d9, 12);
    }

    // 1CE720. Initialize only when both identifiers are present. Keep
    // the two initial halfword sentinels even though a later store replaces
    // them together. The last argument is a signed byte extended to 16 bits.
    void initialize_pair() {
        push(0x1ce720, gp[esi]);
        at(0x1ce721); gp[esi] = gp[ecx];
        at(0x1ce723); gp[ecx] = flags.logic(~0u, 4);
        at(0x1ce726); flags.minus(gp[esi], gp[ecx], 4);
        at(0x1ce728);
        if (!flags.zf) {
            push(0x1ce72a, gp[edi]);
            gp[edi] = read(0x1ce72b, gp[esp] + 12);
            at(0x1ce72f); gp[edi] = flags.right(gp[edi], 16, 4, false);
            at(0x1ce732); flags.minus(gp[edi] & 0xffffu, gp[ecx] & 0xffffu, 2);
            pop(0x1ce735, edi);
            at(0x1ce736);
        }
        if (flags.zf) {
            at(0x1ce7a0); byte(eax, flags.logic(0, 1));
            pop(0x1ce7a2, esi);
            return finish(0x1ce7a3, 20);
        }
        store(0x1ce738, gp[eax] + 4, 2, gp[ecx] & 0xffffu);
        store(0x1ce73c, gp[eax] + 6, 2, gp[ecx] & 0xffffu);
        at(0x1ce740); s.xmm[0] = _mm_setzero_ps();
        at(0x1ce743); gp[ecx] = flags.logic(0, 4);
        store(0x1ce745, gp[eax] + 16, 1, gp[ecx]);
        store(0x1ce748, gp[eax] + 17, 1, gp[ecx]);
        store(0x1ce74b, gp[eax] + 20, 2, gp[ecx]);
        store(0x1ce74f, gp[eax] + 22, 2, gp[ecx]);
        gp[ecx] = read(0x1ce753, gp[esp] + 12);
        store(0x1ce757, gp[eax] + 8, 4, gp[ecx]);
        byte(ecx, read(0x1ce75a, gp[esp] + 16, 1));
        store(0x1ce75e, gp[eax] + 12, 1, gp[ecx] & 0xffu);
        byte(ecx, read(0x1ce761, gp[esp] + 20, 1));
        store(0x1ce765, gp[eax] + 18, 2, gp[edx] & 0xffffu);
        store(0x1ce769, gp[eax] + 13, 1, gp[ecx] & 0xffu);
        half(ecx, Word(std::int8_t(read(0x1ce76c, gp[esp] + 24, 1))));
        store(0x1ce772, gp[eax], 4, gp[esi]);
        gp[esi] = read(0x1ce774, gp[esp] + 8);
        at(0x1ce778); gp[edx] = flags.right(gp[edx], 14, 4, false);
        store(0x1ce77b, gp[eax] + 28, 4, u(_mm_cvtss_f32(s.xmm[0])));
        s.xmm[0] = _mm_set_ss(f(read(0x1ce780, 0x46a0d0)));
        at(0x1ce788); byte(edx, flags.logic(gp[edx] & 2, 1));
        store(0x1ce78b, gp[eax] + 4, 4, gp[esi]);
        store(0x1ce78e, gp[eax] + 24, 4, u(_mm_cvtss_f32(s.xmm[0])));
        store(0x1ce793, gp[eax] + 14, 2, gp[ecx] & 0xffffu);
        store(0x1ce797, gp[eax] + 16, 1, gp[edx] & 0xffu);
        at(0x1ce79a); byte(eax, 1);
        pop(0x1ce79c, esi);
        finish(0x1ce79d, 20);
    }

    void load_scalar(Word site, unsigned dst, Word address) {
        s.xmm[dst] = _mm_set_ss(f(read(site, address)));
    }
    void put_scalar(Word site, Word address, unsigned src) {
        store(site, address, 4, u(_mm_cvtss_f32(s.xmm[src])));
    }

    // 121E30. Quantize a position within an interval to one byte. The
    // candidate comes from the original extended-precision conversion.
    // Walk back the quantized value until the reconstructed position fits.
    template<class Convert> void quantize_interval(Convert convert) {
        auto &x = s.xmm;
        auto &fp = s.fp;
        push(0x121e30, gp[ecx]);
        load_scalar(0x121e31, 0, gp[esp] + 12);
        x[0] = _mm_sub_ss(x[0], _mm_set_ss(f(read(0x121e37, gp[esp] + 8))));
        flags.scalar_compare(x[0], _mm_set_ss(f(read(0x121e3d, 0x46a0ec))), false);
        put_scalar(0x121e44, gp[esp], 0);
        at(0x121e49);
        if (flags.cf || flags.zf) {
            at(0x121ea2); byte(eax, flags.logic(0, 1));
        } else {
            fp.push(ext(f(read(0x121e4b, gp[esp] + 16))));
            const auto first = ext(f(read(0x121e4f, gp[esp] + 8)));
            fp.st(0) = sub(fp.st(0), first);
            const auto span = ext(f(read(0x121e53, gp[esp])));
            fp.st(0) = divide(fp.st(0), span);
            const auto steps = ext(f(read(0x121e56, 0x46a148)));
            fp.st(0) = mul(fp.st(0), steps);
            push(0x121e5c, 0x121e61);
            convert(s);
            at(0x121e61); flags.logic(gp[eax] & 0xffu, 1);
            at(0x121e63);
            if (!flags.cf && !flags.zf) {
                load_scalar(0x121e65, 2, gp[esp] + 16);
                load_scalar(0x121e6b, 1, 0x46a0c4);
                for (;;) {
                    at(0x121e73); flags.minus(gp[eax] & 0xffu, 0xffu, 1);
                    at(0x121e75);
                    if (flags.zf) {
                        load_scalar(0x121e77, 0, gp[esp] + 12);
                        at(0x121e7d);
                    } else {
                        at(0x121e7f); gp[ecx] = gp[eax] & 0xffu;
                        at(0x121e82); x[0] = _mm_cvtsi32_ss(x[0], si(gp[ecx]));
                        at(0x121e86); x[0] = native_tu15_leaves::ordered_mul_ss(x[0], x[1]);
                        const auto width = _mm_set_ss(f(read(0x121e8a, gp[esp])));
                        x[0] = native_tu15_leaves::ordered_mul_ss(x[0], width);
                        const auto start = _mm_set_ss(f(read(0x121e8f, gp[esp] + 8)));
                        x[0] = native_tu15_leaves::ordered_add_ss(x[0], start);
                    }
                    at(0x121e95); flags.scalar_compare(x[0], x[2], false);
                    at(0x121e98);
                    if (flags.cf || flags.zf) break;
                    at(0x121e9a); byte(eax, flags.increment(gp[eax] & 0xffu, 1, true));
                    at(0x121e9c);
                    if (flags.zf) {
                        pop(0x121e9e, ecx);
                        return finish(0x121e9f, 12);
                    }
                }
            }
        }
        pop(0x121ea4, ecx);
        finish(0x121ea5, 12);
    }

    // 12F620. Slot zero accepts any nonzero size. The other two slots
    // require a signed value above 1024 and all three require a valid ID.
    bool available() {
        flags.minus(read(0x12f640, gp[edx] - 24), ~0u, 4);
        at(0x12f644);
        if (flags.zf) return false;
        gp[esi] = read(0x12f646, gp[edx]);
        at(0x12f648); flags.logic(gp[esi], 4);
        at(0x12f64a);
        if (flags.zf) return false;
        at(0x12f64c); flags.logic(gp[ecx], 4);
        at(0x12f64e);
        if (flags.zf) return true;
        at(0x12f650); flags.minus(gp[esi], 1024, 4);
        at(0x12f656);
        return !flags.zf && flags.sf == flags.of;
    }
    void select_threshold() {
        at(0x12f620); s.xmm[1] = _mm_setzero_ps();
        load_scalar(0x12f623, 2, 0x46a0d0);
        load_scalar(0x12f62b, 3, 0x46a11c);
        at(0x12f633); gp[esp] = flags.minus(gp[esp], 12, 4);
        at(0x12f636); gp[eax] = flags.logic(0, 4);
        at(0x12f638); gp[ecx] = flags.logic(0, 4);
        at(0x12f63a); gp[edx] = flags.plus(gp[edx], 52, 4);
        push(0x12f63d, gp[esi]);
        at(0x12f63e);
        do {
            if (available()) {
                put_scalar(0x12f658, gp[esp] + 4, 1);
                put_scalar(0x12f65e, gp[esp] + 8, 2);
                put_scalar(0x12f664, gp[esp] + 12, 3);
                load_scalar(0x12f66a, 4, gp[esp] + 4 + gp[ecx] * 4);
                at(0x12f670); flags.scalar_compare(s.xmm[4], s.xmm[0], false);
                at(0x12f673);
                if (!flags.cf && !flags.zf) break;
                at(0x12f675); gp[eax] = gp[ecx];
            }
            at(0x12f677); gp[ecx] = flags.increment(gp[ecx], 4, false);
            at(0x12f678); gp[edx] = flags.plus(gp[edx], 4, 4);
            at(0x12f67b); flags.minus(gp[ecx], 3, 4);
            at(0x12f67e);
        } while (flags.sf != flags.of);
        pop(0x12f680, esi);
        at(0x12f681); gp[esp] = flags.plus(gp[esp], 12, 4);
        finish(0x12f684, 0);
    }

    // 184E20. Expand four three-component vectors to four rows. The
    // fourth row goes through the aligned local even in the alias case.
    void expand_transform() {
        push(0x184e20, gp[ebp]);
        at(0x184e21); gp[ebp] = gp[esp];
        at(0x184e23); gp[esp] = flags.logic(gp[esp] & ~15u, 4);
        at(0x184e26); gp[esp] = flags.minus(gp[esp], 16, 4);
        load_scalar(0x184e29, 0, gp[ecx] + 12);
        gp[edx] = read(0x184e2e, gp[ecx] + 4);
        load_scalar(0x184e31, 1, gp[ecx] + 8);
        store(0x184e36, gp[eax], 4, gp[edx]);
        put_scalar(0x184e38, gp[eax] + 4, 1);
        put_scalar(0x184e3d, gp[eax] + 8, 0);
        at(0x184e42); s.xmm[0] = _mm_setzero_ps();
        put_scalar(0x184e45, gp[eax] + 12, 0);
        gp[edx] = read(0x184e4a, gp[ecx] + 16);
        load_scalar(0x184e4d, 1, gp[ecx] + 24);
        load_scalar(0x184e52, 2, gp[ecx] + 20);
        store(0x184e57, gp[eax] + 16, 4, gp[edx]);
        put_scalar(0x184e5a, gp[eax] + 20, 2);
        put_scalar(0x184e5f, gp[eax] + 24, 1);
        put_scalar(0x184e64, gp[eax] + 28, 0);
        load_scalar(0x184e69, 1, gp[ecx] + 36);
        gp[edx] = read(0x184e6e, gp[ecx] + 28);
        load_scalar(0x184e71, 2, gp[ecx] + 32);
        store(0x184e76, gp[eax] + 32, 4, gp[edx]);
        put_scalar(0x184e79, gp[eax] + 36, 2);
        put_scalar(0x184e7e, gp[eax] + 40, 1);
        put_scalar(0x184e83, gp[eax] + 44, 0);
        load_scalar(0x184e88, 1, gp[ecx] + 40);
        put_scalar(0x184e8d, gp[esp], 1);
        load_scalar(0x184e92, 1, gp[ecx] + 44);
        put_scalar(0x184e97, gp[esp] + 4, 1);
        load_scalar(0x184e9d, 1, gp[ecx] + 48);
        put_scalar(0x184ea2, gp[esp] + 8, 1);
        put_scalar(0x184ea8, gp[esp] + 12, 0);
        at(0x184eae); s.xmm[0] = v(s.memory, gp[esp]);
        at(0x184eb2); vw(s.memory, s.observe, 0x184eb2, gp[eax] + 48, s.xmm[0]);
        at(0x184eb6); gp[esp] = gp[ebp];
        pop(0x184eb8, ebp);
        finish(0x184eb9, 0);
    }

    // 184920. The resolved physics model holds 0x90-byte rigid bodies.
    // Each node's 0x44-byte list holds byte indices followed by a count.
    // The unparented entries share the final list at offset 0x4404.
    template<class Resolve> bool include_body(Resolve resolve) {
        byte(ecx, read(0x1849f1, gp[esp] + 40, 1));
        at(0x1849f5); flags.logic(gp[ecx] & 0xffu, 1);
        at(0x1849f7);
        if (!flags.zf) return true;
        at(0x1849f9); gp[ecx] = gp[esp] + 28;
        push(0x1849fd, gp[ecx]);
        gp[ecx] = Word(std::int16_t(read(0x1849fe, gp[eax] + 4, 2)));
        gp[eax] = Word(std::int16_t(read(0x184a02, gp[eax] + 2, 2)));
        push(0x184a06, gp[ecx]);
        gp[ecx] = read(0x184a07, gp[esp] + 44);
        push(0x184a0b, gp[eax]);
        at(0x184a0c); gp[ebx] = gp[esp] + 36;
        at(0x184a10); gp[eax] = gp[edx];
        at(0x184a12);
        resolve(s);
        gp[ecx] = read(0x184a17, gp[esp] + 24);
        at(0x184a1b); gp[eax] = flags.logic(~0u, 4);
        at(0x184a1e); flags.minus(gp[ecx], gp[eax], 4);
        at(0x184a20);
        if (flags.zf) return false;
        flags.minus(read(0x184a22, gp[esp] + 28), gp[eax], 4);
        at(0x184a26);
        return !flags.zf;
    }

    template<class Resolve> void collect_bodies(Resolve resolve) {
        store(0x1849bf, gp[esp] + 16, 4, gp[edi]);
        at(0x1849c3);
        for (;;) {
            gp[eax] = read(0x1849d0, gp[ebp] + 60);
            gp[ebx] = read(0x1849d3, gp[esp] + 16);
            gp[ecx] = Word(std::int16_t(read(0x1849d7, gp[eax] + gp[ebx], 2)));
            at(0x1849db); gp[eax] = flags.plus(gp[eax], gp[ebx], 4);
            at(0x1849dd); flags.minus(gp[ecx], ~0u, 4);
            at(0x1849e0);
            if (flags.zf) {
                at(0x1849e2); gp[edi] = gp[esi] + 0x4404;
                at(0x1849e8);
            } else {
                at(0x1849ea); gp[ecx] = flags.product(gp[ecx], 68);
                at(0x1849ed); gp[edi] = gp[ecx] + gp[esi] + 4;
            }
            if (include_body(resolve)) {
                gp[ecx] = read(0x184a28, gp[edi] + 64);
                byte(edx, read(0x184a2b, gp[esp] + 12, 1));
                store(0x184a2f, gp[edi] + gp[ecx], 1, gp[edx] & 0xffu);
                const Word count = read(0x184a32, gp[edi] + 64);
                w(s.memory, s.observe, 0x184a32, gp[edi] + 64, 4, flags.increment(count, 4, false));
            }
            gp[eax] = read(0x184a35, gp[esp] + 12);
            gp[edx] = read(0x184a39, gp[esp] + 16);
            gp[ecx] = read(0x184a3d, gp[ebp] + 56);
            at(0x184a40); gp[eax] = flags.increment(gp[eax], 4, false);
            at(0x184a41); gp[edx] = flags.plus(gp[edx], 144, 4);
            at(0x184a47); flags.minus(gp[eax], gp[ecx], 4);
            store(0x184a49, gp[esp] + 12, 4, gp[eax]);
            store(0x184a4d, gp[esp] + 16, 4, gp[edx]);
            at(0x184a51);
            if (flags.sf == flags.of) break;
            gp[edx] = read(0x1849c5, gp[esp] + 20);
            at(0x1849c9);
        }
    }

    template<class Resolve> void group_model_nodes(Resolve resolve) {
        at(0x184920); gp[esp] = flags.minus(gp[esp], 20, 4);
        gp[eax] = read(0x184923, gp[esp] + 24);
        gp[ecx] = read(0x184927, 0x4ecbd0);
        gp[edx] = read(0x18492d, gp[ecx] + 68);
        gp[ecx] = read(0x184930, 0x4f0414);
        at(0x184936); gp[eax] = flags.logic(gp[eax] & 0xffffu, 4);
        at(0x18493b); gp[eax] *= 3;
        gp[eax] = read(0x18493e, gp[edx] + gp[eax] * 4 + 8);
        gp[edx] = read(0x184942, gp[eax]);
        at(0x184944); gp[edx] = flags.logic(gp[edx] & 0xffffu, 4);
        at(0x18494a); gp[edx] = flags.shift(gp[edx], 4, 4);
        gp[eax] = read(0x18494d, gp[edx] + gp[ecx] + 8);
        gp[edx] = read(0x184951, gp[eax] + 56);
        push(0x184954, gp[edi]);
        at(0x184955); gp[edi] = flags.logic(0, 4);
        at(0x184957); flags.minus(gp[edx], ~0u, 4);
        store(0x18495a, gp[esp] + 12, 4, gp[edx]);
        store(0x18495e, gp[esi], 4, gp[edi]);
        at(0x184960);
        if (!flags.zf) {
            at(0x184966); gp[eax] = gp[edx];
            at(0x184968); gp[eax] = flags.logic(gp[eax] & 0xffffu, 4);
            at(0x18496d); gp[eax] = flags.shift(gp[eax], 4, 4);
            gp[eax] = read(0x184970, gp[eax] + gp[ecx] + 8);
            gp[eax] = read(0x184974, gp[eax] + 36);
            at(0x184977); flags.minus(gp[eax], ~0u, 4);
            at(0x18497a);
        }
        if (flags.zf) {
            at(0x184a62); gp[eax] = gp[esi];
            pop(0x184a64, edi);
            at(0x184a65); gp[esp] = flags.plus(gp[esp], 20, 4);
            return finish(0x184a68, 8);
        }
        at(0x184980); gp[eax] = flags.logic(gp[eax] & 0xffffu, 4);
        at(0x184985); gp[eax] = flags.shift(gp[eax], 4, 4);
        push(0x184988, gp[ebx]);
        push(0x184989, gp[ebp]);
        gp[ebp] = read(0x18498a, gp[eax] + gp[ecx] + 8);
        gp[ecx] = read(0x18498e, gp[ebp] + 0xc8);
        at(0x184994); gp[eax] = flags.logic(0, 4);
        at(0x184996); flags.minus(gp[ecx], gp[edi], 4);
        store(0x184998, gp[esi], 4, gp[ecx]);
        at(0x18499a);
        if (!flags.zf && flags.sf == flags.of) {
            at(0x18499c); gp[ecx] = gp[esi] + 68;
            at(0x18499f);
            do {
                store(0x1849a0, gp[ecx], 4, gp[edi]);
                gp[ebx] = read(0x1849a2, gp[esi]);
                at(0x1849a4); gp[eax] = flags.increment(gp[eax], 4, false);
                at(0x1849a5); gp[ecx] = flags.plus(gp[ecx], 68, 4);
                at(0x1849a8); flags.minus(gp[eax], gp[ebx], 4);
                at(0x1849aa);
            } while (flags.sf != flags.of);
        }
        store(0x1849ac, gp[esi] + 0x4444, 4, gp[edi]);
        flags.minus(read(0x1849b2, gp[ebp] + 56), gp[edi], 4);
        store(0x1849b5, gp[esp] + 12, 4, gp[edi]);
        at(0x1849b9);
        if (!flags.zf && flags.sf == flags.of) collect_bodies(resolve);
        pop(0x184a57, ebp);
        pop(0x184a58, ebx);
        at(0x184a59); gp[eax] = gp[esi];
        pop(0x184a5b, edi);
        at(0x184a5c); gp[esp] = flags.plus(gp[esp], 20, 4);
        finish(0x184a5f, 8);
    }

    bool above(Word test, Word branch, unsigned left, unsigned right) {
        at(test); flags.scalar_compare(s.xmm[left], s.xmm[right], false);
        at(branch);
        return !flags.cf && !flags.zf;
    }
    // C9C30. Integrate acceleration, constant speed and deceleration
    // in that order, capping each phase at the remaining time. The two
    // outputs are position and velocity. All scalar operations preserve
    // the high lanes of their original destination.
    void integrate_curve() {
        using native_tu15_leaves::ordered_add_ss;
        using native_tu15_leaves::ordered_mul_ss;
        auto &x = s.xmm;
        at(0xc9c40); x[7] = _mm_setzero_ps();
        if (!above(0xc9c43, 0xc9c46, 3, 7)) return;
        load_scalar(0xc9c4c, 2, gp[ecx] + 16);
        at(0xc9c51); flags.scalar_compare(x[2], x[7], false);
        load_scalar(0xc9c54, 6, 0x46a0cc);
        at(0xc9c5c);
        if (!flags.cf && !flags.zf) {
            if (above(0xc9c5e, 0xc9c61, 3, 2)) {
                at(0xc9c63);
            } else {
                at(0xc9c65); x[2] = x[3];
            }
            load_scalar(0xc9c68, 1, gp[ecx] + 12);
            native_tu15_contact::register_block(s, [&](auto visit) {
                visit(0xc9c6d); x[1] = ordered_mul_ss(x[1], x[2]);
                visit(0xc9c71); x[0] = x[1];
                visit(0xc9c74); x[0] = ordered_mul_ss(x[0], x[6]);
                visit(0xc9c78); x[0] = ordered_add_ss(x[0], x[4]);
                visit(0xc9c7c); x[0] = ordered_mul_ss(x[0], x[2]);
                visit(0xc9c80); x[0] = ordered_add_ss(x[0], x[5]);
                visit(0xc9c84); x[1] = ordered_add_ss(x[1], x[4]);
                visit(0xc9c88); x[3] = _mm_sub_ss(x[3], x[2]);
            });
        }
        if (!above(0xc9c8c, 0xc9c8f, 3, 7)) return;
        load_scalar(0xc9c91, 2, gp[ecx] + 20);
        if (above(0xc9c96, 0xc9c99, 2, 7)) {
            if (above(0xc9c9b, 0xc9c9e, 3, 2)) {
                at(0xc9ca0);
            } else {
                at(0xc9ca2); x[2] = x[3];
            }
            at(0xc9ca5); x[4] = x[2];
            at(0xc9ca8); x[4] = ordered_mul_ss(x[4], x[1]);
            at(0xc9cac); x[4] = ordered_add_ss(x[4], x[0]);
            at(0xc9cb0); x[0] = x[4];
            at(0xc9cb3); x[3] = _mm_sub_ss(x[3], x[2]);
        }
        if (!above(0xc9cb7, 0xc9cba, 3, 7)) return;
        load_scalar(0xc9cbc, 2, gp[ecx] + 28);
        if (above(0xc9cc1, 0xc9cc4, 2, 7)) {
            if (above(0xc9cc6, 0xc9cc9, 3, 2)) {
                at(0xc9ccb); x[4] = x[2];
                at(0xc9cce);
            } else {
                at(0xc9cd0); x[4] = x[3];
            }
            load_scalar(0xc9cd3, 2, gp[ecx] + 24);
            native_tu15_contact::register_block(s, [&](auto visit) {
                visit(0xc9cd8); x[2] = ordered_mul_ss(x[2], x[4]);
                visit(0xc9cdc); x[5] = x[2];
                visit(0xc9cdf); x[5] = ordered_mul_ss(x[5], x[6]);
                visit(0xc9ce3); x[5] = ordered_add_ss(x[5], x[1]);
                visit(0xc9ce7); x[5] = ordered_mul_ss(x[5], x[4]);
                visit(0xc9ceb); x[5] = ordered_add_ss(x[5], x[0]);
                visit(0xc9cef); x[2] = ordered_add_ss(x[2], x[1]);
                visit(0xc9cf3); x[0] = x[5];
                visit(0xc9cf6); x[1] = x[2];
                visit(0xc9cf9); x[3] = _mm_sub_ss(x[3], x[4]);
            });
        }
        if (above(0xc9cfd, 0xc9d00, 3, 7)) {
            at(0xc9d02); byte(eax, 1);
        }
    }

    void sample_curve() {
        byte(eax, read(0xc9c30, gp[ecx], 1));
        at(0xc9c32); flags.logic(gp[eax] & 0xffu, 1);
        at(0xc9c34); s.xmm[0] = s.xmm[5];
        at(0xc9c37); s.xmm[1] = s.xmm[4];
        at(0xc9c3a);
        if (flags.zf) integrate_curve();
        gp[ecx] = read(0xc9d04, gp[esp] + 4);
        put_scalar(0xc9d08, gp[ecx], 0);
        put_scalar(0xc9d0c, gp[edx], 1);
        finish(0xc9d10, 4);
    }
};
} // namespace halo2::native_live_object
