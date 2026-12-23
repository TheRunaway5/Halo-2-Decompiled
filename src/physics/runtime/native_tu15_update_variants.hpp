#pragma once
#include "physics/runtime/native_tu15_frame_search.hpp"

// TU1.5 graph transitions and resource variants. The two searches use
// the same five ordered key combinations. Their stack layouts, register
// destinations and publication sites differ.
#include "physics/runtime/native_tu15_move_queries.hpp"

namespace halo2::native_update_variants {
using Word = std::uint32_t;
using enum native_object_tick_detail::boundary::Register;
using native_move_queries::Fields;
namespace tick = native_object_tick_detail;
constexpr Word none = 0xffffffff, wildcard = 0x030000d9;

struct Transition {
    Word name, key;
    std::uint16_t flags;
    std::uint8_t source, state;
    Word count, records;
};
struct Target {
    Word name, key, secondary;
    std::uint8_t direction, reserved, source, state;
    Word animation;
};
struct Graph {
    std::byte prefix[0x34];
    std::byte modes[0x18];
    Word count, inherited;
    std::byte data[0x5c];
    Word resources;
};
struct Variant {
    std::byte prefix[0x24];
    Word count, indices;
    std::byte rest[8];
};
static_assert(sizeof(Transition) == 20 && sizeof(Target) == 20 && sizeof(Variant) == 52);
static_assert(offsetof(Graph, count) == 0x4c && offsetof(Graph, resources) == 0xb0);

enum Outcome : unsigned {
    match, no_match, no_mode, missing, retry, selected, inherited, invalid_graph,
    empty_graph, absent_mode, absent_class, absent_type, no_resources, touched, ignored
};

template<Word Entry, class State> bool admitted(const State &s, Word *&cursor) {
    static_assert(Entry == 0x1e3f30 || Entry == 0x1e4b70 || Entry == 0x1e3320);
    constexpr Word first = Entry == 0x1e3f30 ? 0x1e401c : Entry;
    constexpr Word last = Entry == 0x1e3f30 ? 0x1e4a28 : Entry == 0x1e4b70 ? 0x1e5158 : 0x1e33c4;
    cursor = nullptr;
    if (s.active_mmx || s.image != SourcePhysicsContactImage::TitleUpdate15 ||
        std::endian::native != std::endian::little) return false;
    if (!s.services.instruction) return !s.observe;
    if (!s.instruction_cursor) return native_census_detail::uncursored(s, first, last);
    const auto *policy = s.live_instruction_cursor();
    return policy && State::has_literal_service_sites(*policy) && tick::admitted(s, first, last, cursor, false);
}

// Each row identifies the first table lookup and resource touch in one
// copy of the five-way search. A failed lookup skips the lower levels.
enum class Pass : unsigned { overlay, overlay_parent, fallback, fallback_parent, action, action_parent };
struct Sites { Word mode, touch; };
constexpr Sites sites[][5]{
    {{0x1e4037,0x1e408e}, {0x1e40a8,0x1e40ff}, {0x1e4118,0x1e416f}, {0x1e4188,0x1e41df}, {0x1e41fc,0x1e425c}},
    {{0x1e42bd,0x1e431b}, {0x1e4330,0x1e438b}, {0x1e43a0,0x1e43fb}, {0x1e4410,0x1e446b}, {0x1e4480,0x1e44db}},
    {{0x1e4523,0x1e457b}, {0x1e4590,0x1e45eb}, {0x1e4600,0x1e465b}, {0x1e4670,0x1e46cb}, {0x1e46ec,0x1e474c}},
    {{0x1e47ad,0x1e480b}, {0x1e4820,0x1e487b}, {0x1e4890,0x1e48eb}, {0x1e4900,0x1e495b}, {0x1e4970,0x1e49cb}},
    {{0x1e4c4c,0x1e4cab}, {0x1e4cc0,0x1e4d1b}, {0x1e4d30,0x1e4d8b}, {0x1e4da0,0x1e4dfb}, {0x1e4e10,0x1e4e6b}},
    {{0x1e4eca,0x1e4f2b}, {0x1e4f40,0x1e4f9b}, {0x1e4fb0,0x1e500b}, {0x1e5020,0x1e507b}, {0x1e5090,0x1e50eb}}
};
struct Query {
    Pass pass;
    unsigned choice;
    Word mode() const { return sites[unsigned(pass)][choice].mode; }
    Word touch() const { return sites[unsigned(pass)][choice].touch; }
    bool parent() const { return unsigned(pass) & 1; }
    bool saved_mode() const { return pass == Pass::overlay || pass == Pass::fallback; }
    bool explicit_zero() const { return saved_mode() && choice == 4; }
    bool fallback() const { return pass == Pass::fallback || pass == Pass::fallback_parent; }
    bool action() const { return pass == Pass::action || pass == Pass::action_parent; }
    Word mode_slot() const { return action() ? 0x54 : fallback() ? 0x10 : 0x48; }
    Word class_slot() const { return action() ? 0x60 : mode_slot() + 4; }
    Word type_slot() const { return action() ? 0x10 : mode_slot() + 8; }
    auto graph() const { return pass == Pass::action_parent ? ebp : ebx; }
    auto table() const { return pass == Pass::action_parent ? ebx : ebp; }
};

// A custom read on either side can rebind the other side. Borrow only
// when both spans fit, and release before the first child or publication.
struct MatchRows {
    Fields record, args;
    MatchRows(const SourcePhysicsContactMemory &m, Word row, Word sp)
        : record(m, row, 20), args(m, sp + 0x1c, 32) {
        if (record.bytes.size() != 20 || args.bytes.size() != 32)
            record.bytes = args.bytes = {};
    }
};

template<Word Entry, class State, class Route>
struct Frame : native_move_queries::Frame<State> {
    using Base = native_move_queries::Frame<State>;
    using Base::s;
    using Base::gp;
    using Base::flags;
    using Base::cursor;
    using Base::read;
    using Base::field;
    using Base::store;
    using Base::push;
    using Base::pop;
    using Base::reached;
    Route route;
    Frame(State &state, Word *pc, tick::Trace<State> *trace, Route call)
        : Base(state, pc, trace), route(call) {}
    void call(Word pc, Word target) {
        push(pc, pc + 5);
        this->enter(target, [&](State &v) { route(v, target); });
        if (!admitted<Entry>(s, cursor)) throw native_move_queries::Resume{pc + 5};
    }
    bool greater() const { return !flags.zf && flags.sf == flags.of; }
    Word local(Word pc, Word offset) { return read(pc, gp[esp] + offset); }
    void save(Word pc, Word offset, Word value, unsigned size = 4) { store(pc, gp[esp] + offset, value, size); }
    Word take(Word pc) {
        const auto value = local(pc, 0);
        gp[esp] += 4;
        return value;
    }
    void leave(Word pc, Word size, Word cleanup) {
        gp[esp] = flags.plus(gp[esp], size, 4);
        take(pc);
        gp[esp] += cleanup;
    }
    Word byte(Word pc, const Fields &row, Word offset) { return this->template field<1>(pc, row, offset); }

    // 1E3320. The nested search is in authored order, including duplicate
    // matches. Its result cell aliases the saved ECX stack word.
    bool source_matches() {
        const MatchRows rows(s.memory, gp[edi] - 10, gp[esp]);
        gp[eax] = field(0x1e3341, rows.record, offsetof(Transition, key));
        flags.minus(gp[eax], field(0x1e3344, rows.args, 0), 4);
        if (!flags.zf) return false;
        s.set(ecx, byte(0x1e334a, rows.record, offsetof(Transition, source)), 1);
        flags.minus(gp[ecx], byte(0x1e334c, rows.args, 4), 1);
        if (!flags.zf) return false;
        s.set(edx, byte(0x1e3352, rows.record, offsetof(Transition, state)), 1);
        flags.minus(gp[edx], byte(0x1e3355, rows.args, 8), 1);
        if (!flags.zf) return false;
        gp[esi] = field(0x1e335b, rows.record, offsetof(Transition, count));
        gp[edx] = flags.logic(0, 4);
        flags.logic(gp[esi], 4);
        if (!greater()) return false;
        gp[ecx] = field(0x1e3364, rows.record, offsetof(Transition, records));
        return true;
    }
    bool target_matches() {
        const MatchRows rows(s.memory, gp[ecx], gp[esp]);
        gp[eax] = field(0x1e3367, rows.record, offsetof(Target, key));
        flags.minus(gp[eax], field(0x1e336a, rows.args, 12), 4);
        if (!flags.zf) return false;
        gp[eax] = field(0x1e3370, rows.args, 16);
        flags.minus(field(0x1e3374, rows.record, offsetof(Target, secondary)), gp[eax], 4);
        if (!flags.zf) return false;
        constexpr Word fields[]{offsetof(Target, source), offsetof(Target, state), offsetof(Target, direction)};
        for (Word i = 0; i < 3; ++i) {
            s.set(eax, byte(0x1e3379 + i * 9, rows.args, 20 + i * 4), 1);
            flags.minus(byte(0x1e337d + i * 9, rows.record, fields[i]), gp[eax], 1);
            if (!flags.zf) return false;
        }
        gp[ecx] = field(0x1e33b6, rows.record, offsetof(Target, animation));
        return true;
    }
    bool transitions() {
        if (!greater()) return false;
        gp[edi] = read(0x1e333b, gp[ecx] + 0x20);
        gp[edi] = flags.plus(gp[edi], offsetof(Transition, source), 4);
        do {
            if (source_matches()) {
                do {
                    if (target_matches()) return true;
                    gp[edx] = flags.increment(gp[edx], 4, false);
                    gp[ecx] = flags.plus(gp[ecx], sizeof(Target), 4);
                    flags.minus(gp[edx], gp[esi], 4);
                } while (flags.sf != flags.of);
            }
            gp[ebx] = flags.increment(gp[ebx], 4, false);
            gp[edi] = flags.plus(gp[edi], sizeof(Transition), 4);
            flags.minus(gp[ebx], gp[ebp], 4);
        } while (flags.sf != flags.of);
        return false;
    }
    void transition() {
        push(0x1e3320, gp[ecx]);
        push(0x1e3321, gp[ebx]);
        push(0x1e3322, gp[ebp]);
        gp[ebp] = read(0x1e3323, gp[ecx] + 0x1c);
        gp[edx] = flags.logic(none, 4);
        push(0x1e3329, gp[esi]);
        gp[ebx] = flags.logic(0, 4);
        flags.logic(gp[ebp], 4);
        push(0x1e332e, gp[edi]);
        save(0x1e332f, 16, gp[edx], 2);
        save(0x1e3334, 18, gp[edx], 2);
        const bool found = transitions();
        reached(found ? match : no_match);
        if (!found) gp[edx] = local(0x1e33a4, 16);
        const Word pc = found ? 0x1e33b9 : 0x1e33a8;
        {
            const Fields saved(s.memory, gp[esp], 28);
            gp[eax] = field(pc, saved, 24);
            gp[edi] = pop(pc + 4, saved);
            gp[esi] = pop(pc + 5, saved);
            gp[ebp] = pop(pc + 6, saved);
        }
        store(pc + 7, gp[eax], gp[found ? ecx : edx]);
        const Fields tail(s.memory, gp[esp], 12);
        gp[ebx] = pop(pc + 9, tail);
        gp[ecx] = pop(pc + 10, tail);
        pop(pc + 11, tail);
        gp[esp] += 36;
    }

    // TU1.5 tries (mode, class, type), (mode, class, *), (mode, *, type),
    // (mode, *, *), (*, *, *). Every successful combination can touch a
    // resource. Do not stop at the first match, or retain a table across
    // a call. The record search publishes its result through its argument.
    void mode_lookup(Query q) {
        const Word pc = q.mode();
        if (q.saved_mode()) {
            if (!q.choice && q.pass == Pass::overlay) {
                gp[ebp] = local(pc - 15, q.mode_slot());
                const Word table = gp[ebx] + offsetof(Graph, modes);
                if (native_frame_search::lookup(*this, gp, {table, gp[ebp], 20, pc + 5},
                        {gp[esp] + 0x54, 1, {table}})) return;
                push(pc - 11, 20);
                gp[eax] = table;
                push(pc - 6, gp[ebp]);
                push(pc - 5, gp[eax]);
                save(pc - 4, 0x60, gp[eax]);
            } else if (q.choice == 4) {
                gp[eax] = local(pc - 12, 0x54);
                if (native_frame_search::lookup(*this, gp, {gp[eax], wildcard, 20, pc + 5})) return;
                push(pc - 8, 20);
                push(pc - 6, wildcard);
                push(pc - 1, gp[eax]);
            } else {
                const auto table = !q.choice ? ecx :
                    q.pass == Pass::overlay && q.choice == 1 ? eax : edx;
                gp[table] = local(pc - 8, 0x54);
                if (native_frame_search::lookup(*this, gp, {gp[table], gp[ebp], 20, pc + 5})) return;
                push(pc - 4, 20);
                push(pc - 2, gp[ebp]);
                push(pc - 1, gp[table]);
            }
        } else {
            if (q.choice == 4) {
                if (native_frame_search::lookup(*this, gp, {gp[q.table()], wildcard, 20, pc + 5})) return;
                push(pc - 8, 20);
                push(pc - 6, wildcard);
            } else if (!q.choice) {
                const auto key = q.action() ? edx : eax;
                if (q.parent()) gp[key] = local(pc - 11, q.mode_slot());
                const Word name = gp[q.parent() ? key : esi];
                auto entry = gp;
                entry[q.table()] = gp[q.graph()] + offsetof(Graph, modes);
                if (native_frame_search::lookup(*this, entry, {entry[q.table()], name, 20, pc + 5})) return;
                push(pc - 7, 20);
                push(pc - 5, name);
                gp[q.table()] = gp[q.graph()] + offsetof(Graph, modes);
            } else {
                const auto key = q.parent() && q.choice == 1 ? eax : edx;
                gp[key] = local(pc - 8, q.mode_slot());
                if (native_frame_search::lookup(*this, gp, {gp[q.table()], gp[key], 20, pc + 5})) return;
                push(pc - 4, 20);
                push(pc - 2, gp[key]);
            }
            push(pc - 1, gp[q.table()]);
        }
        call(pc, 0x1e5810);
    }
    void child_lookup(Word pc, Word stride, Word offset, unsigned key, bool use_default) {
        if (!use_default) gp[key] = local(pc - 11, offset);
        const Word name = use_default ? wildcard : gp[key];
        if (native_frame_search::lookup(*this, gp, {gp[eax] + 4, name, stride, pc + 5})) return;
        push(pc - (use_default ? 11 : 7), stride);
        push(pc - (use_default ? 9 : 5), name);
        gp[eax] = flags.plus(gp[eax], 4, 4);
        push(pc - 1, gp[eax]);
        call(pc, 0x1e5810);
    }
    void test(Query q, Word value) {
        if (q.explicit_zero()) flags.minus(value, gp[ebp], 4);
        else flags.logic(value, 4);
    }
    bool variant(Query q) {
        mode_lookup(q);
        if (q.explicit_zero()) gp[ebp] = flags.logic(0, 4);
        test(q, gp[eax]);
        if (flags.zf) { reached(absent_mode); return false; }
        const Word category = q.mode() + (q.explicit_zero() ? 22 : 20);
        const bool second_key = !q.choice && (q.pass == Pass::fallback || q.pass == Pass::action);
        child_lookup(category, 20, q.class_slot(), second_key ? edx : ecx, q.choice >= 2);
        test(q, gp[eax]);
        if (flags.zf) { reached(absent_class); return false; }
        const bool type_in_edx = !q.choice && (q.parent() || q.pass == Pass::overlay);
        child_lookup(category + 20, sizeof(Variant), q.type_slot(), type_in_edx ? edx : ecx,
                     q.choice != 0 && q.choice != 2);
        gp[esi] = gp[eax];
        test(q, gp[esi]);
        if (flags.zf) { reached(absent_type); return false; }
        gp[eax] = read(category + 31, gp[esi] + offsetof(Variant, count));
        gp[edi] = flags.logic(0, 4);
        test(q, gp[eax]);
        if (!greater()) { reached(no_resources); return false; }
        return true;
    }
    void resource(Query q) {
        const Word pc = q.touch();
        const Word indices = gp[esi] + offsetof(Variant, indices);
        const Word table = gp[q.graph()] + offsetof(Graph, resources);
        if (q.explicit_zero()) {
            gp[ecx] = read(pc - 28, indices);
            gp[eax] = read(pc - 25, gp[ecx] + gp[edi] * 4);
            gp[edx] = gp[eax] * 5;
            gp[eax] = read(pc - 19, table);
            const Word row = gp[eax] + gp[edx] * 4;
            s.set(ecx, read(pc - 13, row + 16, 1), 1);
            this->test8(gp[ecx]);
            gp[eax] = row;
        } else {
            const bool indexed = q.choice >= 3 || (!q.choice && (q.parent() || q.pass == Pass::overlay));
            const auto first = indexed ? eax : edx, base = indexed ? edx : ecx, offset = indexed ? ecx : eax;
            gp[first] = read(pc - 27, indices);
            gp[eax] = read(pc - 24, gp[first] + gp[edi] * 4);
            gp[base] = read(pc - 21, table);
            gp[offset] = gp[eax] * 5;
            gp[eax] = gp[base] + gp[offset] * 4;
            s.set(ecx, read(pc - 9, gp[eax] + 16, 1), 1);
            this->test8(gp[ecx]);
        }
        if (!flags.zf) {
            reached(touched);
            s.set(ecx, 1, 1);
            call(pc, 0x126200);
        } else reached(ignored);
        gp[eax] = read(pc + 5, gp[esi] + offsetof(Variant, count));
        gp[edi] = flags.increment(gp[edi], 4, false);
        flags.minus(gp[edi], gp[eax], 4);
    }
    void scan(Pass pass) {
        for (unsigned choice = 0; choice < 5; ++choice) {
            const Query q{pass, choice};
            if (!variant(q)) continue;
            do resource(q); while (flags.sf != flags.of);
        }
    }

    struct Parents {
        Pass pass;
        Word begin, next, end;
        Word graph, index, offset;
    };
    void parent_graph(const Parents &p) {
        const bool action = p.pass == Pass::action_parent;
        const auto row = action ? ebp : ebx, parent = action ? eax : ecx, data = action ? ecx : edx;
        const Word pc = p.next;
        gp[ecx] = local(pc, p.index);
        gp[row] = flags.logic(0, 4);
        flags.minus(gp[ecx], gp[eax], 4);
        if (flags.sf == flags.of) return;
        gp[parent] = local(pc + 10, p.graph);
        gp[eax] = read(pc + 14, gp[parent] + offsetof(Graph, inherited));
        gp[eax] = flags.plus(gp[eax], local(pc + 17, p.offset), 4);
        gp[eax] = read(pc + 21, gp[eax] + 4);
        flags.minus(gp[eax], none, 4);
        if (flags.zf) { reached(invalid_graph); return; }
        gp[data] = read(pc + 29, 0x4f0414);
        gp[eax] = flags.shift(flags.logic(gp[eax] & 0xffff, 4), 4, 4);
        gp[row] = read(pc + 43, gp[eax] + gp[data] + 8);
    }
    void advance_parent(const Parents &p) {
        const Word pc = p.end;
        {
            const Fields stack(s.memory, gp[esp] + p.graph, 32);
            gp[ecx] = field(pc, stack, p.index - p.graph);
            gp[esi] = field(pc + 4, stack, p.offset - p.graph);
            gp[eax] = field(pc + 8, stack, 0);
        }
        gp[eax] = read(pc + 12, gp[eax] + offsetof(Graph, count));
        gp[ecx] = flags.increment(gp[ecx], 4, false);
        gp[esi] = flags.plus(gp[esi], 32, 4);
        flags.minus(gp[ecx], gp[eax], 4);
        save(pc + 21, p.index, gp[ecx]);
        save(pc + 25, p.offset, gp[esi]);
    }
    bool parents(const Parents &p) {
        const bool action = p.pass == Pass::action_parent;
        gp[eax] = read(p.begin, gp[ebx] + offsetof(Graph, count));
        if (action) gp[ecx] = flags.logic(0, 4);
        const Word zero = gp[action ? ecx : ebp], pc = p.begin + (action ? 7 : 5);
        flags.minus(gp[eax], zero, 4);
        save(pc, p.index, zero);
        if (!greater()) { reached(empty_graph); return false; }
        reached(inherited);
        save(pc + 10, p.offset, zero);
        do {
            parent_graph(p);
            scan(p.pass);
            advance_parent(p);
        } while (flags.sf != flags.of);
        return true;
    }

    // Both callers have distinct exits for a zero parent count and the
    // end of a non-empty list. Keep the order of the two result reads,
    // the register used to publish, and the store site for each exit.
    void publish(bool from_list) {
        constexpr bool overlay = Entry == 0x1e3f30;
        constexpr Word output = overlay ? 0x44 : 0x3c, result = overlay ? 0x1c : 0x64;
        const Word pc = overlay ? (from_list ? 0x1e4a03 : 0x1e4a17) : (from_list ? 0x1e5123 : 0x1e5137);
        {
            const Fields stack(s.memory, gp[esp], (overlay ? output : result) + 4);
            if (from_list) {
                gp[ecx] = field(pc, stack, result);
                gp[eax] = field(pc + 4, stack, output);
            } else {
                gp[eax] = field(pc, stack, output);
                gp[edx] = field(pc + 4, stack, result);
            }
            gp[esi] = pop(pc + 8, stack);
            gp[ebx] = pop(pc + 9, stack);
            gp[edi] = pop(pc + 10, stack);
        }
        store(pc + 11, gp[eax], gp[from_list ? ecx : edx]);
        gp[ebp] = take(pc + 13);
        leave(pc + 17, overlay ? 0x2c : 0x24, overlay ? 32 : 48);
    }
    void overlay() {
        gp[ebx] = local(0x1e401c, 0x40);
        push(0x1e4020, gp[ecx]);
        gp[edx] = gp[ebx];
        call(0x1e4023, 0x1e5c80);
        scan(Pass::overlay);
        if (parents({Pass::overlay_parent, 0x1e4270, 0x1e4283, 0x1e44f0, 0x40, 0x58, 0x5c}))
            gp[ebx] = local(0x1e4513, 0x40);
        gp[ebp] = local(0x1e4517, 0x10);
        scan(Pass::fallback);
        publish(parents({Pass::fallback_parent, 0x1e4760, 0x1e4773, 0x1e49e0, 0x40, 0x4c, 0x48}));
    }

    // 1E4B70. Try the transition for each mode returned by the wildcard
    // iterator, then touch resources on the selected graph and its parents.
    bool action_frame() {
        gp[esp] = flags.minus(gp[esp], 0x24, 4);
        gp[edx] = local(0x1e4b73, 0x2c);
        push(0x1e4b77, gp[ebp]);
        gp[ebp] = local(0x1e4b78, 0x54);
        gp[ecx] = flags.logic(none, 4);
        flags.minus(gp[eax], gp[ecx], 4);
        push(0x1e4b81, gp[edi]);
        gp[edi] = local(0x1e4b82, 0x5c);
        save(0x1e4b86, 0x5c, gp[ecx], 2);
        save(0x1e4b8b, 0x5e, gp[ecx], 2);
        if (flags.zf) {
            reached(missing);
            gp[eax] = local(0x1e514b, 0x5c);
            gp[edi] = take(0x1e514f);
            store(0x1e5150, gp[edx], gp[eax]);
            gp[eax] = gp[edx];
            gp[ebp] = take(0x1e5154);
            leave(0x1e5158, 0x24, 48);
            return false;
        }
        gp[edx] = local(0x1e4b96, 0x38);
        gp[ecx] = flags.logic(none, 4);
        save(0x1e4b9d, 12, gp[ecx]);
        save(0x1e4ba1, 0x58, gp[ecx]);
        save(0x1e4ba5, 8, gp[ecx]);
        gp[ecx] = local(0x1e4ba9, 0x30);
        save(0x1e4bad, 16, gp[ecx]);
        gp[ecx] = flags.logic(0, 4);
        push(0x1e4bb3, gp[ebx]);
        push(0x1e4bb4, gp[esi]);
        for (Word i = 0; i < 3; ++i) save(0x1e4bb5 + i * 4, 0x28 + i * 4, gp[ecx]);
        gp[ecx] = gp[esp] + 0x60;
        save(0x1e4bc5, 0x1c, gp[edx]);
        save(0x1e4bc9, 0x20, gp[eax]);
        gp[eax] = local(0x1e4bcd, 0x44);
        push(0x1e4bd1, gp[ecx]);
        gp[edx] = gp[esp] + 0x18;
        save(0x1e4bd6, 0x28, gp[eax]);
        push(0x1e4bda, gp[edx]);
        return true;
    }
    bool select_transition() {
        {
            const Fields args(s.memory, gp[esp] + 0x54, 12);
            gp[ecx] = field(0x1e4bf0, args, 8);
            gp[edx] = field(0x1e4bf4, args, 4);
            gp[esi] = field(0x1e4bf8, args, 0);
        }
        push(0x1e4bfc, gp[edi]);
        push(0x1e4bfd, gp[ebp]);
        push(0x1e4bfe, gp[ecx]);
        gp[ecx] = local(0x1e4bff, 0x5c);
        push(0x1e4c03, gp[edx]);
        gp[edx] = local(0x1e4c04, 0x5c);
        push(0x1e4c08, gp[esi]);
        push(0x1e4c09, gp[ecx]);
        gp[ecx] = local(0x1e4c0a, 0x60);
        push(0x1e4c0e, gp[edx]);
        push(0x1e4c0f, gp[ecx]);
        gp[edx] = gp[esp] + 0x60;
        push(0x1e4c14, gp[edx]);
        gp[ecx] = gp[eax];
        call(0x1e4c17, 0x1e3320);
        gp[eax] = read(0x1e4c1c, gp[eax]);
        gp[ecx] = flags.right(gp[eax], 16, 4, false);
        flags.minus(gp[ecx], none, 2);
        save(0x1e4c27, 0x64, gp[eax]);
        if (!flags.zf) return true;
        reached(retry);
        gp[eax] = gp[esp] + 0x60;
        push(0x1e4c31, gp[eax]);
        gp[ecx] = gp[esp] + 0x18;
        push(0x1e4c36, gp[ecx]);
        return false;
    }
    void action() {
        if (!action_frame()) return;
        do {
            gp[esi] = gp[esp] + 0x20;
            gp[ebx] = gp[esp] + 0x18;
            call(0x1e4be3, 0x2a0100);
            if (!flags.logic(gp[eax], 4)) {
                reached(no_mode);
                return publish(true);
            }
        } while (!select_transition());
        reached(selected);
        gp[ebx] = local(0x1e4c39, 0x38);
        push(0x1e4c3d, gp[eax]);
        gp[edx] = gp[ebx];
        call(0x1e4c40, 0x1e5c80);
        scan(Pass::action);
        publish(parents({Pass::action_parent, 0x1e4e78, 0x1e4e90, 0x1e5100, 0x38, 0x40, 0x44}));
    }
    void run() {
        if constexpr (Entry == 0x1e3f30) overlay();
        if constexpr (Entry == 0x1e4b70) action();
        if constexpr (Entry == 0x1e3320) transition();
    }
};

template<Word Entry, class State, class Reference, class Route>
Word bridge(State &s, Reference reference, Route route) {
    static const bool disabled = native_small_queries_detail::flag("HALO2_REFERENCE_UPDATE_VARIANTS");
    static const bool verify = native_small_queries_detail::flag("HALO2_VERIFY_UPDATE_VARIANTS");
    Word *cursor;
    if (disabled || !admitted<Entry>(s, cursor)) return none;
    using Operation = Frame<Entry, State, Route>;
    try {
        if (!verify) {
            Operation(s, cursor, nullptr, route).run();
            return 0;
        }
        static native_small_queries_detail::VerifySummary total(
            Entry == 0x1e3f30 ? "Overlay variants" : Entry == 0x1e4b70 ? "Transition variants" : "Transition key");
        tick::execute(s, cursor, true, total.hit, total.calls, total, reference,
            [&](State &state, Word *pc, tick::Trace<State> *record) {
                return Operation(state, pc, record, route);
            });
    } catch (native_move_queries::Resume continuation) {
        return continuation.pc;
    }
    return 0;
}
} // namespace halo2::native_update_variants
