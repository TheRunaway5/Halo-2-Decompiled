#pragma once
#include "physics/runtime/native_tu15_update_service.hpp"
#include "physics/runtime/native_tu15_frame_integer_queries.hpp"

namespace halo2::native_update_common::actions {
// Keep action masks and the two selected slots in TU1.5 order. The timer,
// pose and player callbacks may replace the tables, even within a single action.
template<Word Entry, class State, class Route>
struct CommandState : Service<Entry, State, Route> {
    using Base = Service<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags; using Base::call;
    using Base::pop; using Base::leave; using Base::tag; using Base::tag_offset; using Base::object_offset;
    static constexpr Word tags = moves::animation::globals::tag_instances;
    static Word widen(Word value) {
        return Word(std::int32_t(std::bit_cast<std::int8_t>(std::uint8_t(value))));
    }
    static constexpr Word active_slot = 0x212, items = 0x218, selected = 0x23c, action = 0x346;
    static constexpr Word object_headers = moves::object::globals::object_headers;
    static constexpr Word player_headers = 0x4f54f4, player_stride = 0x21c;
    bool test(Word value) { return flags.logic(value, 1) != 0; }
    bool greater() const { return !flags.zf && flags.sf == flags.of; }
    void clear_action(Word site, Word mode) {
        g[edi] = mode ? mode : flags.logic(0, 4);
        g[ecx] = g[esi];
        call(site, 0xe8f10);
    }

    void start_selected() {
        // 8 selects the primary slot. The other mode selects the secondary.
        f.object_table(0xeb1de);
        g[eax] = f.read(0xeb1e7, g[edx] + g[eax] + 8);
        g[ecx] = !test(g[ebx]);
        s.set(ecx, widen(f.read(0xeb1f2, g[eax] + active_slot + g[ecx], 1)), 2);
        if (!flags.minus(g[ecx], none, 2)) return;
        g[edx] = signed_word(g[ecx]);
        g[ebp] = f.read(0xeb204, g[eax] + items + 4 * g[edx]);
        if (!flags.minus(g[ebp], none, 4)) return;
        g[edi] = flags.plus((g[ebx] & 0xff) ? 0xfafffaec : 0, 0xd000539, 4);
        g[eax] = g[esi];
        call(0xeb224, 0x116720);
        f.push(0xeb229, 1);
        f.push(0xeb22b, g[ebp]);
        call(0xeb22c, 0x105200);
        if (test(g[eax])) {
            f.push(0xeb235, 0);
            g[eax] = g[esi];
            call(0xeb239, 0xcabc0);
            g[eax] = flags.plus((g[ebx] & 0xff) ? none : 0, 19, 4);
            g[ecx] = g[esi];
            call(0xeb24b, 0xf0d50);
            g[ecx] = test(g[ebx]);
            f.push(0xeb257, 0);
            f.push(0xeb259, 0x3e88b439);
            f.push(0xeb25e, g[edi]);
            f.push(0xeb25f, g[esi]);
            g[ecx] = flags.logic((g[ecx] - 1) & 3, 4);
            call(0xeb264, 0x116570);
        }
        f.push(0xeb269, g[esi]);
        s.set(eax, g[ebx], 1);
        call(0xeb26c, 0xea9b0);
    }

    Word start() {
        f.object_table(0xeb190);
        g[ecx] = f.read(0xeb199, g[esp] + 8);
        f.push(0xeb19d, g[ebx]);
        f.push(0xeb19e, g[ebp]);
        f.push(0xeb19f, g[esi]);
        g[esi] = f.read(0xeb1a0, g[esp] + 16);
        g[eax] = flags.shift(object_offset(g[esi]), 2, 4);
        g[edx] = f.read(0xeb1b1, g[edx] + g[eax] + 8);
        g[ebp] = signed_word(f.read(0xeb1b5, g[edx] + action, 2));
        s.set(ebx, g[ecx] == 8, 1);
        g[ebp] = flags.plus(g[ebp], g[edx], 4);
        f.push(0xeb1c4, g[edi]);
        g[edi] = g[ecx];
        g[ecx] = flags.logic(g[ecx] & 31, 4);
        g[edx] = flags.shift(1, g[ecx], 4);
        g[edi] = flags.right(g[edi], 5, 4, true);
        if (flags.logic(f.read(0xeb1d4, g[ebp] + 4 + g[edi] * 4) & g[edx], 4)) {
            f.reached(1);
            start_selected();
            f.push(0xeb271, 0);
            f.push(0xeb273, 0);
            f.push(0xeb275, 0x7000101);
            f.push(0xeb27a, g[esi]);
            s.set(eax, g[ebx], 1);
            call(0xeb27d, 0xeac70);
        } else f.reached(0);
        return leave(0xeb282, 8, edi, esi, ebp, ebx);
    }

    bool resolve_item() {
        s.set(ebx, !flags.minus(f.read(0xeb378, g[eax]), 9, 4), 1);
        g[ecx] = !test(g[ebx]);
        g[eax] = flags.logic(g[esi] & 0xffff, 4);
        g[edi] = flags.shift(g[eax] * 3, 2, 4);
        g[eax] = f.read(0xeb392, g[edx] + g[edi] + 8);
        f.store(0xeb396, g[esp] + 19, g[ebx], 1);
        g[edx] = widen(f.read(0xeb39a, g[eax] + active_slot + g[ecx], 1));
        g[eax] = f.read(0xeb3a2, g[ebp] + 0x44);
        g[eax] = f.read(0xeb3a5, g[eax] + g[edi] + 8);
        s.set(ecx, widen(f.read(0xeb3a9, g[eax] + active_slot + g[ecx], 1)), 2);
        flags.minus(g[ecx], none, 2);
        f.store(0xeb3b6, g[esp] + 24, g[edx]);
        f.store(0xeb3ba, g[esp] + 32, none);
        if (!flags.zf) {
            g[ecx] = signed_word(g[ecx]);
            g[edx] = f.read(0xeb3c7, g[eax] + items + g[ecx] * 4);
            f.store(0xeb3ce, g[esp] + 32, g[edx]);
        }
        g[ecx] = f.read(0xeb3d2, g[esp] + 32);
        s.set(eax, 0, 1);
        return flags.minus(g[ecx], none, 4);
    }

    void query_slots() {
        auto slots = [&](State &v, Word target, Word pc) {
            if (f.trace || !native_frame_integer_queries::complete(v, pc, target))
                this->route(v, target, pc);
        };
        Calls<Entry, State, decltype(slots)>{f, slots}.call(0xeb3f5, 0xcfb40);
    }

    void set_transition() {
        if (!test(g[ebx])) {
            f.store(0xeb3e5, g[esp] + 20, 3);
            f.store(0xeb3ed, g[esp] + 36, g[ebx], 1);
            return;
        }
        g[eax] = g[esi];
        query_slots();
        if (test(g[eax])) {
            g[eax] = f.read(0xeb3fe, g[esp] + 36);
            s.set(ecx, !test(f.read(0xeb402, g[eax] + 4, 1)), 1);
            f.store(0xeb40a, g[esp] + 20, 2);
            f.store(0xeb412, g[esp] + 36, g[ecx], 1);
        } else {
            g[edx] = f.read(0xeb418, g[esp] + 36);
            s.set(eax, !test(f.read(0xeb41c, g[edx] + 4, 1)), 1);
            f.store(0xeb424, g[esp] + 20, 0);
            f.store(0xeb42c, g[esp] + 36, g[eax], 1);
        }
    }

    void match_item_definition() {
        g[ecx] = f.read(0xeb430, g[ebp] + 0x44);
        g[edi] = f.read(0xeb433, g[ecx] + g[edi] + 8);
        g[edx] = test(g[ebx]);
        s.set(eax, widen(f.read(0xeb43e, g[edi] + active_slot + g[edx], 1)), 2);
        if (!flags.minus(g[eax], 0xffff, 2)) return;
        g[eax] = signed_word(g[eax]);
        g[eax] = f.read(0xeb450, g[edi] + items + g[eax] * 4);
        if (!flags.minus(g[eax], none, 4)) return;
        g[edx] = f.read(0xeb45c, g[esp] + 32);
        g[ebp] = g[ecx];
        g[ecx] = object_offset(g[eax]);
        g[edi] = f.body(0xeb46d, g[ebp], g[ecx]);
        g[ecx] = object_offset(g[edx]);
        g[ecx] = f.body(0xeb47c, g[ebp], g[ecx]);
        g[ecx] = f.read(0xeb480, g[ecx]);
        if (!flags.minus(g[ecx], f.read(0xeb482, g[edi]), 4)) {
            g[ecx] = g[edx];
            call(0xeb488, 0x106810);
        }
    }

    void notify_player() {
        f.push(0xeb503, 3);
        g[eax] = g[esi];
        call(0xeb507, 0xbcdf0);
        if (!flags.logic(g[eax], 4) || !flags.minus(f.read(0xeb510, g[eax] + 0x13c), none, 4)) return;
        f.push(0xeb519, 3);
        g[eax] = g[esi];
        call(0xeb51d, 0xbcdf0);
        g[ecx] = none;
        if (flags.logic(g[eax], 4)) g[ecx] = f.read(0xeb529, g[eax] + 0x13c);
        g[edx] = f.read(0xeb52f, player_headers);
        g[eax] = f.read(0xeb535, g[edx] + 0x44);
        g[ecx] = flags.product(flags.logic(g[ecx] & 0xffff, 4), player_stride);
        g[ecx] = signed_word(f.read(0xeb544, g[eax] + g[ecx] + 0x28, 2));
        if (!flags.minus(g[ecx], none, 4)) return;
        g[eax] = flags.logic(f.read(0xeb54e, g[esp] + 32) & 0xffff, 4);
        g[edx] = g[eax] * 3;
        g[eax] = f.read(0xeb55a, object_headers);
        g[eax] = f.read(0xeb55f, g[eax] + 0x44);
        g[edx] = f.body(0xeb562, g[eax], g[edx]);
        g[eax] = f.read(0xeb566, g[edx]);
        f.push(0xeb568, g[ecx]);
        call(0xeb569, 0x197f2c);
    }

    Word transition() {
        g[esp] = flags.minus(g[esp], 12, 4);
        g[eax] = f.read(0xeb363, g[esp] + 20);
        f.push(0xeb367, g[ebx]);
        f.push(0xeb368, g[ebp]);
        g[ebp] = f.read(0xeb369, object_headers);
        g[edx] = f.read(0xeb36f, g[ebp] + 0x44);
        f.push(0xeb372, g[esi]);
        g[esi] = f.read(0xeb373, g[esp] + 28);
        f.push(0xeb377, g[edi]);
        if (resolve_item()) {
            set_transition();
            match_item_definition();
            clear_action(0xeb494, 8);
            clear_action(0xeb4a0, 18);
            clear_action(0xeb4a9, 0);
            clear_action(0xeb4b5, 10);
            clear_action(0xeb4c1, 27);
            clear_action(0xeb4cd, 22);
            f.push(0xeb4d2, g[esi]);
            s.set(eax, g[ebx], 1);
            call(0xeb4d5, 0xea9b0);
            {
                const Fields args(s.memory, g[esp] + 20, 20);
                g[edx] = f.field(0xeb4da, args, 16);
                g[eax] = f.field(0xeb4de, args, 0);
                g[ecx] = f.field(0xeb4e2, args, 4);
            }
            f.push(0xeb4e6, g[edx]);
            f.push(0xeb4e7, g[eax]);
            f.push(0xeb4e8, g[ecx]);
            g[ebx] = g[esi];
            call(0xeb4eb, 0xd0e10);
            s.set(eax, f.read(0xeb4f0, g[esp] + 19, 1), 1);
            f.push(0xeb4f4, 0);
            f.push(0xeb4f6, 0);
            f.push(0xeb4f8, 0x7000101);
            f.push(0xeb4fd, g[esi]);
            call(0xeb4fe, 0xeac70);
            notify_player();
            s.set(eax, 1, 1);
        }
        f.reached(g[eax] & 1);
        const Fields stack(s.memory, g[esp], 32);
        g[edi] = f.pop(0xeb570, stack);
        g[esi] = f.pop(0xeb571, stack);
        g[ebp] = f.pop(0xeb572, stack);
        g[ebx] = f.pop(0xeb573, stack);
        return f.finish(0xeb577, 12, 8, stack);
    }

    // EA500 keeps the request and chosen definition alive across multiple
    // changes of unit and parent ownership. Each leg uses the live handles.
    static constexpr Word request = 0x98, permitted = 0x12, completed = 0x13,
        definition = 0x14, sample = 0x18, saved_action = 0x1c;

    void choose_definition() {
        s.set(eax, f.read(0xea55a, g[ebp] + selected, 1), 1);
        flags.minus(g[eax], 0xff, 1);
        f.store(0xea562, g[esp] + completed, 0, 1);
        if (flags.zf) return;
        g[edx] = f.read(0xea569, 0x4ecc1c);
        const Fields list(s.memory, g[edx] + 0x100, 8);
        if (flags.minus(f.field(0xea56f, list, 0), 0, 4)) {
            g[eax] = flags.product(widen(g[eax]), 44);
            g[eax] = flags.plus(g[eax], f.field(0xea57e, list, 4), 4);
            f.store(0xea584, g[esp] + definition, g[eax]);
        } else f.store(0xea58a, g[esp] + definition, 0);
    }

    void resolve_action() {
        g[edi] = g[eax] * 3;
        g[eax] = f.read(0xea51b, object_headers);
        g[ecx] = f.read(0xea520, g[eax] + 0x44);
        g[edi] = flags.shift(g[edi], 2, 4);
        g[ebp] = f.read(0xea526, g[ecx] + g[edi] + 8);
        {
            const Fields unit(s.memory, g[ebp] + active_slot, action + 2 - active_slot);
            g[ebx] = signed_word(f.template field<2>(0xea52a, unit, action - active_slot));
            s.set(eax, widen(f.template field<1>(0xea531, unit, 0)), 2);
        }
        g[ebx] = flags.plus(g[ebx], g[ebp], 4);
        g[ecx] = none;
        flags.minus(g[eax], 0xffff, 2);
        f.store(0xea542, g[esp] + saved_action, g[ebx]);
        f.store(0xea546, g[esp] + definition, 0);
        if (!flags.zf) {
            g[edx] = signed_word(g[eax]);
            g[ecx] = f.read(0xea553, g[ebp] + items + g[edx] * 4);
        }
        choose_definition();
    }

    bool unit_permits_action() {
        s.set(eax, f.read(0xea592, g[ebp] + 0xaa, 1), 1);
        if (test(g[eax])) return false;
        call(0xea5a0, 0x106510);
        if (test(g[eax])) return false;
        f.push(0xea5ad, g[esi]);
        call(0xea5ae, 0x113190);
        if (!test(g[eax])) {
            g[eax] = f.read(0xea5b7, object_headers);
            g[ecx] = f.read(0xea5bc, g[eax] + 0x44);
            g[edx] = f.read(0xea5bf, g[ecx] + g[edi] + 8);
            g[eax] = f.read(0xea5c3, g[edx] + 0x134) >> 25;
            if (!test(g[eax] & 1)) return true;
        }
        g[ecx] = f.read(0xea5d0, g[esp] + request);
        s.set(eax, f.read(0xea5d7, g[ecx] + 5, 1), 1);
        return test(g[eax]);
    }

    bool check_seat() {
        g[eax] = f.read(0xea5e2, g[ebp] + 0x14);
        flags.minus(g[eax], none, 4);
        f.store(0xea5e8, g[esp] + permitted, 1, 1);
        if (flags.zf) return true;
        s.set(ecx, f.read(0xea5f3, g[ebp] + 0x1fc, 2), 2);
        if (!flags.minus(g[ecx], none, 2)) return true;
        g[eax] = flags.logic(g[eax] & 0xffff, 4);
        g[edx] = g[eax] * 3;
        g[eax] = f.read(0xea608, object_headers);
        g[eax] = f.read(0xea60d, g[eax] + 0x44);
        g[edx] = f.body(0xea610, g[eax], g[edx]);
        g[eax] = f.read(0xea614, g[edx]);
        g[edx] = f.read(0xea616, tags);
        g[eax] = tag_offset(g[eax]);
        g[edx] = tag(0xea624, g[edx], g[eax]);
        g[eax] = signed_word(g[ecx]);
        g[ecx] = f.read(0xea62b, g[edx] + 0x1cc);
        g[eax] = flags.plus(flags.product(g[eax], 0xb0), g[ecx], 4);
        g[ecx] = f.read(0xea639, g[eax]);
        g[edx] = g[ecx] >> 5;
        if (!test(g[edx] & 1)) f.store(0xea645, g[esp] + permitted, 0, 1);
        g[ecx] >>= 11;
        if (!test(g[ecx] & 1)) return true;
        g[eax] = f.read(0xea652, g[eax] + 16);
        if (!flags.logic(g[eax], 4)) return false;
        f.push(0xea65d, 1);
        f.push(0xea65f, g[eax]);
        g[eax] = f.read(0xea660, g[ebp] + 0x14);
        f.push(0xea663, g[eax]);
        s.set(ecx, flags.logic(0, 1), 1);
        g[ebx] = g[esp] + 44;
        call(0xea66a, 0xbad60);
        if (flags.minus(g[eax], 1, 2)) return false;
        g[ebx] = f.read(0xea679, g[esp] + saved_action);
        return true;
    }

    bool has_item() {
        g[eax] = f.read(0xea67d, g[esp] + definition);
        if (!flags.logic(g[eax], 4)) return false;
        g[eax] = f.read(0xea689, object_headers);
        g[ecx] = f.read(0xea68e, g[eax] + 0x44);
        g[edx] = f.read(0xea691, g[ecx] + g[edi] + 8);
        s.set(ecx, widen(f.read(0xea695, g[edx] + selected, 1)), 2);
        g[eax] = g[esi];
        call(0xea69f, 0xd04d0);
        flags.logic(g[eax], 2);
        return greater();
    }

    bool start_action() {
        g[eax] = f.read(0xea6ad, g[esp] + request);
        s.set(ecx, f.read(0xea6b4, g[eax] + 5, 1), 1);
        if (!test(g[ecx])) {
            g[ecx] = f.read(0xea6bb, g[ebx] + 4) >> 22;
            if (test(g[ecx] & 1)) return false;
        }
        f.push(0xea6ca, 0);
        g[ecx] = g[esi];
        f.store(0xea6ce, g[esp] + 28, 0);
        call(0xea6d6, 0xf0e00);
        g[edi] = 22;
        g[ecx] = g[esi];
        f.store(0xea6e2, g[esp] + permitted, g[eax], 1);
        call(0xea6e6, 0xe8f10);
        clear_action(0xea6f2, 8);
        clear_action(0xea6fe, 18);
        clear_action(0xea707, 0);
        clear_action(0xea713, 10);
        clear_action(0xea71f, 27);
        f.push(0xea724, g[esi]);
        g[ecx] = 19;
        call(0xea72a, 0xe8e10);
        g[edi] = f.read(0xea72f, g[esp] + request);
        s.set(eax, f.read(0xea736, g[edi] + 5, 1), 1);
        test(g[eax]);
        return true;
    }

    void immediate() {
        f.push(0xea73d, g[esi]);
        f.store(0xea73e, g[ebx] + 12, 1, 1);
        f.store(0xea742, g[ebx] + 14, 0, 1);
        f.store(0xea746, g[ebx] + 13, 0, 1);
        call(0xea74a, 0xe9c80);
        g[edx] = g[edi] + 20;
        f.push(0xea752, g[edx]);
        g[edi] = flags.plus(g[edi], 8, 4);
        f.push(0xea756, g[edi]);
        f.push(0xea757, 0);
        f.push(0xea759, g[esi]);
        call(0xea75a, 0xe9e50);
    }

    bool select_animation() {
        s.set(eax, f.read(0xea770, g[esp] + permitted, 1), 1);
        if (test(g[eax])) {
            g[eax] = g[esp] + sample;
            f.push(0xea77c, g[eax]);
            f.push(0xea77d, 0x3e08b439);
            f.push(0xea782, 0x1000006c);
            f.push(0xea787, g[esi]);
            g[ecx] = flags.logic(0, 4);
            call(0xea78a, 0x116570);
            if (test(g[eax])) return true;
        }
        g[ecx] = g[esp] + sample;
        f.push(0xea797, g[ecx]);
        f.push(0xea798, 0x3e08b439);
        f.push(0xea79d, 0xd000021);
        f.push(0xea7a2, g[esi]);
        g[ecx] = flags.logic(0, 4);
        call(0xea7a5, 0x116570);
        return test(g[eax]);
    }

    void time_action() {
        g[eax] = f.read(0xea7b2, g[esp] + sample);
        f.store(0xea7b6, g[ebx] + 12, 1, 1);
        f.store(0xea7ba, g[ebx] + 14, 0, 1);
        f.store(0xea7be, g[ebx] + 15, 0, 1);
        s.set(edx, f.read(0xea7c2, g[edi] + 4, 1), 1);
        f.store(0xea7c5, g[ebx] + 13, g[edx], 1);
        call(0xea7c8, 0x1cf190);
        flags.scalar_compare(s.xmm[0], f.scalar(0xea7cd, 0x46a0e8), false);
        f.write_scalar(0xea7d4, g[esp] + sample, s.xmm[0]);
        if (!flags.cf) {
            g[eax] = f.read(0xea7dc, g[esp] + sample);
            f.push(0xea7e0, g[eax]);
            call(0xea7e1, 0x1494f0);
            f.store(0xea7e6, g[ebx] + 15, g[eax], 1);
        }
        if (!flags.minus(f.read(0xea7e9, g[ebp] + 0x14), none, 4)) {
            g[eax] = g[esi];
            call(0xea7f1, 0xf0550);
            s.set(edx, f.read(0xea7f6, g[esp] + permitted, 1), 1);
            g[eax] = test(g[edx]);
            g[ecx] = g[esi];
            g[eax] = flags.plus(g[eax], 26, 4);
            call(0xea806, 0xf0d50);
            f.push(0xea80b, 0);
            g[eax] = g[esi];
            call(0xea80f, 0xcabc0);
        }
    }

    void complete_action() {
        g[ecx] = f.read(0xea814, g[esp] + definition);
        g[eax] = f.read(0xea818, g[ecx] + 8);
        if (flags.minus(g[eax], none, 4)) {
            s.xmm[0] = _mm_setzero_ps();
            f.push(0xea823, 0);
            f.push(0xea825, 0);
            f.push(0xea827, 0);
            f.push(0xea829, g[eax]);
            g[edx] = g[esi];
            g[ebx] = flags.logic(0, 4);
            call(0xea82e, 0x179610);
            g[ebx] = f.read(0xea833, g[esp] + saved_action);
        }
        g[edx] = f.read(0xea837, g[esp] + definition);
        g[ecx] = f.read(0xea83b, g[edx] + 32);
        if (flags.minus(g[ecx], none, 4)) call(0xea843, 0xbdec0);
        f.push(0xea848, g[esi]);
        call(0xea849, 0xb2e40);
        g[eax] = flags.logic(f.read(0xea84e, g[ebx] + 4) | 0x400000, 4);
        f.store(0xea856, g[esp] + completed, 1, 1);
        f.store(0xea85b, g[ebx] + 4, g[eax]);
    }

    bool no_item() {
        s.set(eax, f.read(0xea86f, g[esp] + permitted, 1), 1);
        if (!test(g[eax])) return false;
        g[eax] = g[esi];
        call(0xea879, 0x1509b0);
        if (!flags.minus(g[eax], none, 4)) return false;
        g[eax] = g[esi];
        call(0xea885, 0x1509b0);
        g[ecx] = f.read(0xea88a, player_headers);
        g[edx] = f.read(0xea890, g[ecx] + 0x44);
        g[eax] = flags.product(flags.logic(g[eax] & 0xffff, 4), player_stride);
        g[edx] = signed_word(f.read(0xea89e, g[edx] + g[eax] + 0x28, 2));
        if (!flags.minus(g[edx], none, 4)) return false;
        f.push(0xea8a8, none);
        f.push(0xea8aa, 1);
        g[eax] = flags.logic(0, 4);
        call(0xea8ae, 0x208a73);
        return true;
    }

    Word finish(Word result, Word first_pop, Word last_pop) {
        const Fields stack(s.memory, g[esp], 0x94);
        s.set(eax, f.template field<1>(result, stack, completed), 1);
        f.reached(result == 0xea8b3 ? 3 : result == 0xea75f ? 2 : (g[eax] & 1));
        g[edi] = f.pop(first_pop, stack);
        g[esi] = f.pop(first_pop + 1, stack);
        g[ebp] = f.pop(first_pop + 2, stack);
        g[ebx] = f.pop(first_pop + 3, stack);
        return f.finish(last_pop, 128, 8, stack);
    }

    Word update() {
        g[esp] = flags.minus(g[esp], 128, 4);
        f.push(0xea506, g[ebx]);
        f.push(0xea507, g[ebp]);
        f.push(0xea508, g[esi]);
        g[esi] = f.read(0xea509, g[esp] + 0x90);
        g[eax] = flags.logic(g[esi] & 0xffff, 4);
        f.push(0xea517, g[edi]);
        resolve_action();
        if (unit_permits_action() && check_seat()) {
            if (!has_item()) {
                if (no_item()) return finish(0xea8b3, 0xea8b7, 0xea8c1);
            } else if (start_action()) {
                if (!flags.zf) {
                    immediate();
                    return finish(0xea75f, 0xea763, 0xea76d);
                }
                if (select_animation()) {
                    time_action();
                    complete_action();
                }
            }
        }
        return finish(0xea85e, 0xea862, 0xea86c);
    }

    Word run() {
        if constexpr (Entry == 0xeb190) return start();
        if constexpr (Entry == 0xeb360) return transition();
        if constexpr (Entry == 0xea500) return update();
    }
};
} // namespace halo2::native_update_common::actions
