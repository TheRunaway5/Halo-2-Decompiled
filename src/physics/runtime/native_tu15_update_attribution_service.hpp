#pragma once
#include "physics/runtime/native_tu15_frame_stores.hpp"
#include "physics/runtime/native_tu15_update_service.hpp"

namespace halo2::native_update_common::actions {

// TU1.5 keeps the last four contributions on the object. Resolve the
// attributed player first, then walk the same records for assists. A
// driver can be a fifth participant and is de-duplicated at publication.
template<Word Entry, class State, class Route>
struct AttributionService : Service<Entry, State, Route> {
    static_assert(Entry == 0x1f2280);
    using Base = Service<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags; using Base::call;
    decltype((s.xmm)) x = s.xmm;
    struct Contribution { Word tick; float amount; Word reserved, player; };
    static_assert(sizeof(Contribution) == 16 && offsetof(Contribution, player) == 12);
    static constexpr Word players = 0x4f54f4, game = 0x4f63b8, player_stride = 0x21c, team = 192;
    static constexpr Word victim = 16, credited = 20, victim_team = 24, cause = 28;
    static constexpr Word threshold = 32, unit = 36, cutoff = 40, credited_team = 44;
    static constexpr Word previous = 48, records = 52, first_list = 56, second_list = 76;
    static constexpr Word event = 100, first_count = 104, supplied = 108, second_count = 112, reason = 116;

    Word at(Word offset) const { return g[esp] + offset; }
    Word read(Word pc, Word offset) { return f.read(pc, at(offset)); }
    void write(Word pc, Word offset, Word value, Word size = 4) { f.store(pc, at(offset), value, size); }
    Word team_at(Word pc, Word address) { return Word(std::int8_t(f.read(pc, address + team, 1))); }
    Word player_offset(Word datum) { return flags.product(flags.logic(datum & 0xffff, 4), player_stride); }
    void interval(Word pc, Word rate, Word factor) {
        x[0] = _mm_cvtsi32_ss(x[0], std::int32_t(rate));
        x[0] = mul_ss(x[0], f.scalar(pc, factor));
        f.write_scalar(pc + 8, at(first_count), x[0]);
        s.fp.push(fp::ext(fp::f(read(pc + 14, first_count))));
        f.position(pc + 18);
        write(pc + 18, cutoff, physics_contact_runtime_detail::integer_spill(s.fp.st(0), s.fp.status));
        s.fp.pop();
        g[ecx] = flags.minus(g[ecx], read(pc + 22, cutoff), 4);
    }
    void timing() {
        g[eax] = f.read(0x1f22f4, 0x51df54);
        {
            const Fields time(s.memory, g[eax], 12);
            g[ebx] = signed_word(f.template field<2>(0x1f22f9, time, 2));
            g[ecx] = f.field(0x1f22fd, time, 8);
        }
        interval(0x1f2304, g[ebx], 0x46a120);
        write(0x1f231e, previous, g[ecx]);
        {
            const Fields time(s.memory, g[eax], 12);
            g[ecx] = f.field(0x1f2322, time, 8);
            g[eax] = signed_word(f.template field<2>(0x1f2325, time, 2));
        }
        interval(0x1f232d, g[eax], 0x46a10c);
        g[ebp] = flags.logic(g[ebp] & 0xffff, 4);
        g[eax] = g[ebp];
        write(0x1f234f, cutoff, g[ecx]);
        g[ecx] = g[eax]*3;
        g[eax] = f.read(0x1f2356, 0x4ecbd0);
        g[eax] = f.read(0x1f235b, g[eax] + 68);
        g[ecx] = f.body(0x1f235e, g[eax], g[ecx]);
        flags.minus(read(0x1f2362, supplied), g[edi], 4);
        const native_frame_stores::Field initial[]{{0x1f2366,unit,4,g[ecx]},
            {0x1f236a,threshold,4,g[edi]}, {0x1f236e,first_count,1,1}};
        native_frame_stores::publish(f, g[esp], initial);
        if (!flags.zf) {
            g[esi] = read(0x1f2375, second_count);
            g[ecx] = g[edx];
            call(0x1f237b, 0x1e7810);
            flags.logic(g[eax], 1);
            g[esi] = f.read(0x1f2382, players);
            if (!flags.zf) write(0x1f238a, first_count, 0, 1);
        }
    }
    void initialize() {
        f.push(0x1f2296, g[edi]); f.push(0x1f2297, 3);
        g[eax] = g[ebp]; call(0x1f229b, 0xbcdf0);
        g[edi] = flags.logic(none, 4);
        flags.logic(g[eax], 4);
        g[ecx] = g[edi];
        write(0x1f22a7, 8, g[ecx]);
        if (!flags.zf) {
            g[ecx] = f.read(0x1f22ad, g[eax] + 0x13c);
            write(0x1f22b3, 8, g[ecx]);
        }
        flags.minus(g[ecx], g[edi], 4);
        s.set(eax, f.read(0x1f22b9, at(108), 1), 1);
        f.push(0x1f22bd, g[ebx]); g[edx] = g[edi]; f.push(0x1f22c0, g[esi]);
        g[esi] = f.read(0x1f22c1, players);
        const native_frame_stores::Field initial[]{{0x1f22c7,victim_team,4,g[edx]},
            {0x1f22cb,credited_team,4,g[edi]}, {0x1f22cf,credited,4,g[edi]}, {0x1f22d3,cause,1,g[eax]}};
        native_frame_stores::publish(f, g[esp], initial);
        if (!flags.zf) {
            g[edx] = f.read(0x1f22d9, g[esi] + 68);
            g[ecx] = player_offset(g[ecx]);
            g[edx] = team_at(0x1f22e8, g[ecx] + g[edx]);
            write(0x1f22f0, victim_team, g[edx]);
        }
        timing();
    }
    bool eligible() {
        g[eax] = f.read(0x1f23b0, g[ebp] + 12);
        if (!flags.minus(g[eax], none, 4)) return false;
        if (!flags.minus(g[eax], read(0x1f23b8, supplied), 4)) {
            write(0x1f23be, threshold, g[ebx]);
            return true;
        }
        s.set(ecx, f.read(0x1f23c4, at(first_count), 1), 1);
        if (!flags.logic(g[ecx], 1)) return false;
        call(0x1f23cc, 0x16e940);
        if (!flags.logic(g[eax], 4)) return false;
        s.set(esi, team_at(0x1f23d5, g[eax]), 2);
        g[ecx] = read(0x1f23dd, victim_team);
        call(0x1f23e1, 0x1e7810);
        flags.logic(g[eax], 1);
        g[esi] = f.read(0x1f23e8, players);
        return !flags.zf;
    }
    void best_contribution() {
        g[ebp] = read(0x1f238f, unit);
        x[0] = f.scalar(0x1f2393, 0x44aac8);
        g[edi] = flags.logic(none, 4);
        g[ebx] = flags.logic(0, 4);
        g[ebp] = flags.plus(g[ebp], 0x2f0, 4);
        f.write_scalar(0x1f23a6, at(second_count), x[0]);
        write(0x1f23ac, records, g[ebp]);
        do {
            if (eligible()) {
                g[edx] = read(0x1f23f0, cutoff);
                flags.minus(f.read(0x1f23f4, g[ebp]), g[edx], 4);
                if (!flags.cf && !flags.zf) {
                    x[0] = f.scalar(0x1f23f9, g[ebp] + 4);
                    flags.scalar_compare(x[0], f.scalar(0x1f23fe, at(second_count)), false);
                    if (!flags.cf && !flags.zf) {
                        g[edi] = g[ebx];
                        f.write_scalar(0x1f2407, at(second_count), x[0]);
                    }
                }
            }
            g[ebx] = flags.increment(g[ebx], 4, false);
            g[ebp] = flags.plus(g[ebp], sizeof(Contribution), 4);
            flags.minus(g[ebx], 4, 2);
        } while (flags.sf != flags.of);
        x[0] = _mm_setzero_ps();
        flags.minus(g[edi], none, 2);
        // CMOV reads its memory operand on either outcome.
        const Word fallback = read(0x1f241e, threshold);
        if (flags.zf) g[edi] = fallback;
        g[eax] = flags.logic(0, 4);
        flags.minus(g[edi], none, 2);
        const native_frame_stores::Field reset[]{{0x1f2429,cutoff,1,0}, {0x1f242e,threshold,4,0},
            {0x1f2434,first_count,4,0}, {0x1f2438,second_count,4,0}};
        native_frame_stores::publish(f, g[esp], reset);
    }
    bool resolve_best() {
        if (flags.zf) return false;
        g[edx] = read(0x1f2442, unit);
        g[ecx] = signed_word(g[edi]);
        g[eax] = g[ecx] + 47;
        s.set(ecx, f.read(0x1f244c, g[ecx] + g[edx] + 0x330, 1), 1);
        g[eax] = flags.shift(g[eax], 4, 4);
        g[eax] = flags.plus(g[eax], g[edx], 4);
        g[edx] = f.read(0x1f2458, g[eax] + 12);
        flags.minus(g[edx], none, 4);
        write(0x1f245e, cause, g[ecx], 1);
        if (flags.zf) return false;
        {
            const Fields table(s.memory, g[esi], 72);
            g[ecx] = f.field(0x1f2464, table, 56);
            g[ebp] = flags.logic(g[edx] & 0xffff, 4);
            flags.minus(g[ebp], g[ecx], 4);
            if (flags.sf == flags.of) return false;
            g[ecx] = f.field(0x1f2473, table, 36);
            g[ebx] = f.field(0x1f2476, table, 68);
        }
        g[ecx] = flags.product(g[ecx], g[ebp]);
        g[ecx] = flags.plus(g[ecx], g[ebx], 4);
        s.set(ecx, f.read(0x1f247e, g[ecx], 2), 2);
        if (!flags.logic(g[ecx], 2)) return false;
        g[edi] = g[edx]; g[ecx] = signed_word(g[ecx]);
        g[edi] = flags.right(g[edi], 16, 4, true);
        if (flags.minus(g[ecx], g[edi], 4)) return false;
        flags.minus(g[edx], none, 4);
        x[0] = f.scalar(0x1f2495, g[eax] + 4);
        x[0] = mul_ss(x[0], f.scalar(0x1f249a, 0x46a240));
        write(0x1f24a2, credited, g[edx]);
        f.write_scalar(0x1f24a6, at(threshold), x[0]);
        if (flags.zf) return false;
        if (!flags.minus(g[edx], read(0x1f24ae, supplied), 4)) {
            s.set(edx, f.read(0x1f24b4, at(reason), 1), 1);
            write(0x1f24b8, cause, g[edx], 1);
        }
        return true;
    }
    bool supplied_player() {
        g[edi] = read(0x1f24c2, supplied);
        if (!flags.minus(g[edi], none, 4)) return false;
        {
            const Fields table(s.memory, g[esi], 72);
            g[eax] = f.field(0x1f24cb, table, 56);
            g[ecx] = flags.logic(g[edi] & 0xffff, 4);
            flags.minus(g[ecx], g[eax], 4);
            if (flags.sf == flags.of) return false;
            g[eax] = f.field(0x1f24da, table, 36);
            g[ebx] = f.field(0x1f24dd, table, 68);
        }
        g[eax] = flags.product(g[eax], g[ecx]);
        g[eax] = flags.plus(g[eax], g[ebx], 4);
        s.set(eax, f.read(0x1f24e5, g[eax], 2), 2);
        if (!flags.logic(g[eax], 2)) return false;
        g[ecx] = g[edi];
        g[eax] = signed_word(g[eax]);
        g[ecx] = flags.right(g[ecx], 16, 4, true);
        if (flags.minus(g[eax], g[ecx], 4)) return false;
        s.set(ecx, f.read(0x1f24f9, at(reason), 1), 1);
        g[edx] = g[edi];
        write(0x1f24ff, credited, g[edx]);
        write(0x1f2503, cause, g[ecx], 1);
        return true;
    }

    void credit() {
        g[edi] = read(0x1f250c, credited);
        g[edx] = f.read(0x1f2510, g[esi] + 68);
        g[ecx] = read(0x1f2513, victim_team);
        g[ebx] = player_offset(g[edi]);
        s.set(eax, f.read(0x1f2525, g[ebx] + g[edx] + team, 1), 1);
        g[ebx] = flags.plus(g[ebx], g[edx], 4);
        g[edx] = Word(std::int8_t(g[eax]));
        s.set(esi, g[edx], 2);
        write(0x1f2535, credited_team, g[edx]);
        call(0x1f2539, 0x1e7810);
        bool publish = flags.logic(g[eax], 1);
        if (publish) {
            g[eax] = read(0x1f2542, victim);
            publish = flags.minus(g[eax], none, 4);
        }
        if (publish) {
            g[esi] = read(0x1f254b, cause);
            f.push(0x1f254f, g[esi]); f.push(0x1f2550, g[eax]); g[ebx] = g[edi];
            call(0x1f2553, 0x19bb60);
            {
                const Fields args(s.memory, at(previous), event - previous + 4);
                g[eax] = f.field(0x1f2558, args, 0);
                g[ecx] = f.field(0x1f255c, args, event - previous);
            }
            f.push(0x1f2560, g[esi]); f.push(0x1f2561, g[eax]); f.push(0x1f2562, g[ecx]);
            g[edx] = g[edi];
            call(0x1f2565, 0x1f2890);
        } else {
            const Word count = g[ebx] + 0x1c4;
            f.store(0x1f256c, count, flags.increment(f.read(0x1f256c, count, 2), 2, false), 2);
            write(0x1f2573, cutoff, 1, 1);
        }
        g[esi] = f.read(0x1f2578, players);
    }
    void contribution() {
        g[edx] = f.read(0x1f25b0, g[ebx]);
        if (!flags.minus(g[edx], none, 4)) return;
        {
            const Fields table(s.memory, g[esi], 72);
            g[eax] = f.field(0x1f25b7, table, 56);
            g[ecx] = flags.logic(g[edx] & 0xffff, 4);
            flags.minus(g[ecx], g[eax], 4);
            if (flags.sf == flags.of) return;
            g[eax] = f.field(0x1f25c6, table, 36);
            g[eax] = flags.product(g[eax], g[ecx]);
            g[eax] = flags.plus(g[eax], f.field(0x1f25cc, table, 68), 4);
        }
        s.set(ecx, f.read(0x1f25cf, g[eax], 2), 2);
        if (!flags.logic(g[ecx], 2)) return;
        g[ebp] = g[edx]; g[ecx] = signed_word(g[ecx]);
        g[ebp] = flags.right(g[ebp], 16, 4, true);
        if (flags.minus(g[ecx], g[ebp], 4)) return;
        if (!flags.minus(g[edx], read(0x1f25e3, credited), 4)) return;
        if (flags.minus(g[edx], read(0x1f25e9, supplied), 4)) {
            x[0] = f.scalar(0x1f25ef, g[ebx] - 8);
            flags.scalar_compare(x[0], f.scalar(0x1f25f4, at(threshold)), false);
            if (flags.cf || flags.zf) return;
        }
        s.set(esi, team_at(0x1f25fb, g[eax]), 2);
        g[ecx] = read(0x1f2603, victim_team);
        call(0x1f2607, 0x1e7810);
        flags.logic(g[eax], 1);
        g[esi] = f.read(0x1f260e, players);
        if (!flags.zf) {
            g[edx] = f.read(0x1f2616, g[ebx]);
            write(0x1f2618, first_list + g[edi]*4, g[edx]);
            g[edi] = flags.increment(g[edi], 4, false);
        } else {
            g[eax] = read(0x1f261f, second_count);
            g[ecx] = f.read(0x1f2623, g[ebx]);
            write(0x1f2625, second_list + g[eax]*4, g[ecx]);
            g[eax] = flags.increment(g[eax], 4, false);
            write(0x1f262a, second_count, g[eax]);
        }
    }
    void assists() {
        x[0] = f.scalar(0x1f257e, at(threshold));
        flags.scalar_compare(x[0], f.scalar(0x1f2584, 0x46a0e8), false);
        if (flags.cf || flags.zf || !flags.minus(read(0x1f2591, victim), none, 4)) return;
        {
            const Fields args(s.memory, at(records), first_count - records + 4);
            g[ebx] = f.field(0x1f259c, args, 0);
            g[edi] = f.field(0x1f25a0, args, first_count - records);
        }
        g[ebx] = flags.plus(g[ebx], 12, 4);
        write(0x1f25a7, reason, 4);
        do {
            contribution();
            g[eax] = read(0x1f262e, reason);
            g[ebx] = flags.plus(g[ebx], sizeof(Contribution), 4);
            g[eax] = flags.increment(g[eax], 4, true);
            write(0x1f2636, reason, g[eax]);
        } while (!flags.zf);
        write(0x1f2640, first_count, g[edi]);
    }
    void driver() {
        g[edx] = f.read(0x1f265c, g[esi] + 68);
        g[ecx] = read(0x1f265f, victim_team);
        g[ebx] = player_offset(g[edi]);
        s.set(esi, team_at(0x1f2671, g[ebx] + g[edx]), 2);
        g[ebx] = flags.plus(g[ebx], g[edx], 4);
        call(0x1f267c, 0x1e7810);
        if (!flags.logic(g[eax], 1)) return;
        g[ebp] = f.read(0x1f2689, g[ebx] + 44);
        if (!flags.minus(g[ebp], none, 4)) return;
        g[ecx] = g[ebp];
        call(0x1f2697, 0xbcfb0);
        g[edx] = f.read(0x1f269c, 0x4ecbd0);
        g[edx] = f.read(0x1f26a2, g[edx] + 68);
        g[eax] = this->object_offset(g[eax]);
        s.set(ecx, f.read(0x1f26ad, g[edx] + g[eax]*4 + 3, 1), 1);
        g[esi] = g[edx] + g[eax]*4;
        g[eax] = flags.shift(1, g[ecx] & 255, 4);
        if (!flags.logic(g[eax] & 3, 1)) return;
        g[esi] = f.read(0x1f26bf, g[esi] + 8);
        g[eax] = f.read(0x1f26c2, g[esi] + 0x248);
        if (!flags.minus(g[eax], none, 4) || !flags.minus(g[eax], g[ebp], 4)) return;
        g[eax] = flags.logic(g[eax] & 0xffff, 4);
        g[ecx] = g[eax]*3;
        g[ebx] = f.body(0x1f26d9, g[edx], g[ecx]);
        g[eax] = f.read(0x1f26dd, g[ebx] + 0x13c);
        if (!flags.minus(g[eax], none, 4)) return;
        g[edx] = f.read(0x1f26e8, players);
        g[esi] = f.read(0x1f26ee, g[edx] + 68);
        g[ecx] = read(0x1f26f1, victim_team);
        g[eax] = player_offset(g[eax]);
        g[eax] = flags.plus(g[eax], g[esi], 4);
        s.set(esi, team_at(0x1f2702, g[eax]), 2);
        call(0x1f270a, 0x1e7810);
        if (!flags.logic(g[eax], 1)) return;
        g[eax] = read(0x1f2713, first_count);
        flags.minus(g[eax], 5, 4);
        if (!flags.cf) return;
        g[ecx] = f.read(0x1f271c, g[ebx] + 0x13c);
        write(0x1f2722, first_list + g[eax]*4, g[ecx]);
        g[eax] = flags.increment(g[eax], 4, false);
        write(0x1f2727, first_count, g[eax]);
    }
    void pair() {
        g[edi] = read(0x1f2644, credited);
        if (flags.minus(g[edi], none, 4)) {
            if (!flags.minus(read(0x1f2651, victim), none, 4)) return;
            driver();
        }
        g[eax] = read(0x1f272b, victim);
        if (!flags.minus(g[eax], none, 4)) return;
        {
            const Fields args(s.memory, at(cause), cutoff - cause + 4);
            g[edx] = f.field(0x1f2734, args, 0);
            g[ecx] = f.field(0x1f2738, args, cutoff - cause);
        }
        f.push(0x1f273c, g[edx]); f.push(0x1f273d, g[ecx]);
        f.push(0x1f273e, g[eax]); f.push(0x1f273f, g[edi]);
        call(0x1f2740, 0x15f8b0);
        if (!flags.minus(g[edi], none, 4)) return;
        g[ebp] = read(0x1f274a, victim);
        g[esi] = flags.logic(g[edi] & 0xffff, 4);
        g[ebp] = flags.logic(g[ebp] & 0xffff, 4);
        f.push(0x1f275c, g[ebp]);
        g[ebx] = 1;
        g[eax] = flags.logic(0, 4); g[ecx] = g[esi];
        call(0x1f2766, 0x19b7d0);
        f.push(0x1f276b, g[esi]);
        g[eax] = g[ebx]; g[ecx] = g[ebp];
        call(0x1f2770, 0x19b7d0);
    }

    bool duplicate(Word list, Word i, Word candidate_pc, Word compare_pc) {
        g[eax] = flags.logic(0, 4);
        flags.logic(i, 4);
        if (flags.zf || flags.sf != flags.of) return false;
        // Rebind the bounded prefix on every iteration after a callback.
        const Fields ids(s.memory, at(list), 20);
        g[ecx] = f.field(candidate_pc, ids, i*4);
        do {
            if (!flags.minus(g[ecx], f.field(compare_pc, ids, g[eax]*4), 4)) return true;
            g[eax] = flags.increment(g[eax], 4, false);
            flags.minus(g[eax], i, 4);
        } while (flags.sf != flags.of);
        return false;
    }
    void publish_lists() {
        g[ebp] = read(0x1f2775, first_count);
        g[edi] = f.read(0x1f2779, game);
        g[esi] = flags.logic(0, 4);
        flags.logic(g[ebp], 4);
        if (!flags.zf && flags.sf == flags.of) {
            g[ebx] = read(0x1f2785, event);
            do {
                if (!duplicate(first_list, g[esi], 0x1f2796, 0x1f27a0)) {
                    g[eax] = read(0x1f27ab, first_list + g[esi]*4);
                    f.push(0x1f27af, 1); f.push(0x1f27b1, 1);
                    f.push(0x1f27b3, 6); f.push(0x1f27b5, g[ebx]);
                    g[ecx] = 8;
                    call(0x1f27bb, 0x1f1fc0);
                    f.store(0x1f27c0, g[edi], flags.logic(f.read(0x1f27c0, g[edi]) | 32, 4));
                }
                g[esi] = flags.increment(g[esi], 4, false);
                flags.minus(g[esi], g[ebp], 4);
            } while (flags.sf != flags.of);
        }
        {
            const Fields args(s.memory, at(victim), second_count - victim + 4);
            g[eax] = f.field(0x1f27c8, args, second_count - victim);
            g[ebx] = f.field(0x1f27cc, args, 0);
        }
        g[ebp] = flags.logic(0, 4);
        flags.logic(g[eax], 4);
        if (flags.zf || flags.sf != flags.of) return;
        do {
            if (!duplicate(second_list, g[ebp], 0x1f27dc, 0x1f27e0)) {
                g[edx] = read(0x1f27eb, event);
                g[esi] = read(0x1f27ef, second_list + g[ebp]*4);
                f.push(0x1f27f3, g[edx]);
                call(0x1f27f4, 0x1f2b60);
                g[edi] = f.read(0x1f27f9, game);
            }
            g[eax] = read(0x1f27ff, second_count);
            g[ebp] = flags.increment(g[ebp], 4, false);
            flags.minus(g[ebp], g[eax], 4);
        } while (flags.sf != flags.of);
    }
    void team_flags() {
        g[edx] = f.read(0x1f282e, 0x4f3218);
        s.set(eax, f.read(0x1f2834, g[edx] + 0x184, 1), 1);
        s.set(eax, flags.logic(g[eax] & 1, 1), 1);
        write(0x1f283c, reason, g[eax], 1);
        if (flags.zf) return;
        g[ecx] = read(0x1f2842, victim_team);
        if (!flags.minus(g[ecx], none, 4)) return;
        g[eax] = read(0x1f284b, credited_team);
        if (!flags.minus(g[eax], none, 4)) return;
        if (!flags.minus(g[ecx], g[eax], 4)) write(0x1f2858, supplied, 1, 1);
    }
    void final_event() {
        if (!flags.minus(g[ebx], none, 4)) return;
        flags.minus(read(0x1f280d, supplied), g[ebx], 4);
        g[ecx] = f.read(0x1f2811, g[edi] + 0xc14);
        s.set(eax, flags.zf, 1);
        write(0x1f281a, first_count, g[eax], 1);
        g[eax] = f.read(0x1f281e, 0x56dfa0 + g[ecx]*4);
        flags.logic(g[eax], 4);
        write(0x1f2827, supplied, 0, 1);
        if (!flags.zf) team_flags();
        {
            const Fields args(s.memory, at(victim), supplied - victim + 4);
            g[ecx] = f.field(0x1f285d, args, supplied - victim);
            g[edx] = f.field(0x1f2861, args, first_count - victim);
            g[eax] = f.field(0x1f2865, args, credited - victim);
            g[edi] = f.field(0x1f2869, args, 0);
        }
        f.push(0x1f286d, g[ecx]);
        g[ecx] = read(0x1f286e, 104);
        f.push(0x1f2872, g[edx]); f.push(0x1f2873, g[eax]); f.push(0x1f2874, g[ecx]);
        s.set(ecx, f.read(0x1f2875, at(44), 1), 1);
        call(0x1f2879, 0x1f2a50);
    }
    Word run() {
        g[eax] = read(0x1f2280, 4);
        s.set(ecx, f.read(0x1f2284, g[eax], 1), 1);
        g[esp] = flags.minus(g[esp], 80, 4);
        flags.logic(g[ecx], 1);
        f.push(0x1f228b, g[ebp]);
        g[ebp] = read(0x1f228c, 92);
        if (!flags.zf) {
            initialize();
            best_contribution();
            bool valid = resolve_best();
            if (!valid) {
                g[edx] = read(0x1f24be, credited);
                supplied_player();
                valid = flags.minus(g[edx], none, 4);
            }
            if (valid) credit();
            assists();
            pair();
            publish_lists();
            final_event();
            const Fields saved(s.memory, g[esp], 12);
            g[esi] = f.pop(0x1f287e, saved);
            g[ebx] = f.pop(0x1f287f, saved);
            g[edi] = f.pop(0x1f2880, saved);
        }
        const Fields saved(s.memory, g[esp], 88);
        g[ebp] = f.pop(0x1f2881, saved);
        return f.finish(0x1f2885, 80, 20, saved);
    }
};
} // namespace halo2::native_update_common::actions
