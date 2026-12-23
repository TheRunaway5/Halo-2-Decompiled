#pragma once
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
#include "halo2/detail/native_frame_accounting.hpp"
#endif

// LiveSupport, TU1.5. DFEE0 calls these three parts of a unit's movement
// update independently. Keep all clocks, definition data and thresholds in
// the current world. Each callback can change both memory and the child ABI.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_frame_object_body.hpp"
#include "physics/runtime/native_tu15_frame_object_position.hpp"
#include "physics/runtime/native_tu15_frame_object_velocity.hpp"
#include "physics/runtime/native_tu15_motion_call.hpp"
#include <bit>
#include <cstdint>
#include <cstring>
#include <span>

namespace halo2::native_move_unit {
using namespace native_object_tick_detail::boundary;
using Word = std::uint32_t;
constexpr Word none = 0xffffffffu;
constexpr Word clock_address = 0x51df54u;

template<class T> struct Field { Word offset; };
namespace unit {
constexpr Field<Word> definition{0}, support{0x12c}, flags{0x134}, parent{0x13c}, requests{0x148};
constexpr Field<std::int16_t> animation_offset{0x12a};
constexpr Field<std::uint8_t> movement{0x348}, fall_ticks{0x3ab}, mode{0x3dc};
constexpr Field<std::uint16_t> action{0x34c};
constexpr Field<Word> last_event{0x38c}, contact{0x394};
constexpr Field<std::int8_t> contact_ticks{0x398}, ready_ticks{0x399}, elapsed{0x39c}, retry{0x39e};
constexpr Word extent = mode.offset + 1;
}
constexpr Field<std::int16_t> ticks_per_second{2};
constexpr Field<Word> current_tick{8};

enum Path : unsigned {
    recovering, restart_delay, no_contact, rejected, check_parent, parent_rejected,
    new_contact, repeat_contact, elapsed_contact,
    advance_elapsed, max_elapsed, no_request, requested, wait_retry, wait_time,
    unit_ready, busy, failed, succeeded, advance_retry, max_retry,
    motion_blocked, mode_blocked, object_blocked, definition_blocked,
    no_support, animation_blocked, too_early, probe, mask_first, mask_second,
    no_hit, rising, support_changed, support_scale, below_limit, above_limit,
    clear_count, advance_count, max_count, short_count, recent, deliver, path_count
};
static_assert(path_count <= 64);
inline std::atomic<std::uint64_t> coverage{};

struct Resume { Word pc; };
template<Word Entry, class State>
bool admissible(const State &s, Word *&cursor) {
    constexpr Word end = Entry == 0xe54f0 ? 0xe560a : Entry == 0xe5610 ? 0xe58c8 : 0xe6cb7;
    if (s.active_mmx || s.image != SourcePhysicsContactImage::TitleUpdate15) return false;
    cursor = nullptr;
    if (!s.services.instruction) return !s.observe;
    if (!s.instruction_cursor) return native_census_detail::uncursored(s, Entry, end);
    const auto *policy = s.live_instruction_cursor();
    if (!policy || !State::has_literal_service_sites(*policy)) return false;
    return native_object_tick_detail::admitted(s, Entry, end, cursor, false);
}

// Whole ordinary rows can be read through a validated host address. Limit a
// borrow to the consecutive fields before a write, callback or foreign read.
// Missing or fragmented rows retain the original per-field reads and faults.
template<class Owner> struct UnitView {
    Owner &owner;
    Word base;
    const std::byte *bytes{};

    UnitView(Owner &o, Word at) : owner(o), base(at) {
        const auto &memory = owner.s.memory;
        if (const auto *page = memory.direct_page(at, unit::extent))
            bytes = page->bytes + (at & 4095u);
        else if (at <= none - (unit::extent - 1)) {
            if (const auto view = memory.try_read_view(at, unit::extent); view && view->size() == unit::extent)
                bytes = view->data();
        }
    }
    template<class T> T get(Word pc, Field<T> field) const {
        if (!bytes || field.offset > unit::extent - sizeof(T))
            return owner.get(pc, base, field);
        owner.at(pc);
        Word bits{};
        std::memcpy(&bits, bytes + field.offset, sizeof(T));
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
        execution_accounting::RequiredCall::copied(owner.s.memory, base + field.offset, sizeof(T));
#endif
        if (owner.trace) owner.trace->events.push_back({0, pc, base + field.offset, sizeof(T), bits});
        return static_cast<T>(bits);
    }
};

// Both source operands can carry distinct NaNs. Keep the destination's
// payload, upper lanes and the original scalar rounding at each operation.
inline __m128 product(__m128 a, __m128 b) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    asm volatile("mulss %1,%0" : "+x"(a) : "x"(b) : "memory");
    return a;
#else
    return _mm_mul_ss(a, b);
#endif
}
inline __m128 sum(__m128 a, __m128 b) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    asm volatile("addss %1,%0" : "+x"(a) : "x"(b) : "memory");
    return a;
#else
    return _mm_add_ss(a, b);
#endif
}

template<Word Entry, class State, class Route>
struct Movement : native_object_motion_tail::MotionCall<State, Route> {
    using Base = native_object_motion_tail::MotionCall<State, Route>;
    using Base::Base;
    using Base::s;
    using Base::gp;
    using Base::flags;
    using Base::reached;
    using Base::read;
    using Base::load;
    using Base::store;
    using Base::slot;
    using Base::save;
    using Base::scalar;
    using Base::spill;
    using Base::round_time;
    using Base::push;
    using Base::pop;
    using Base::finish;
    bool in_child{};

    template<class T> T get(Word pc, Word base, Field<T> field) {
        return static_cast<T>(read(pc, base + field.offset, sizeof(T)));
    }
    template<class T> void put(Word pc, Word base, Field<T> field, Word value) {
        store(pc, base + field.offset, sizeof(T), value);
    }
    void child(Word site, Word next, Word target) {
        push(site, next);
        this->enter(target, [&](State &state) {
            in_child = true;
            this->route(state, target, site);
            in_child = false;
        });
        // A service can replace the callback or enable tracing. Continue at
        // the actual return address without repeating a child or store.
        if (!admissible<Entry>(s, this->cursor)) throw Resume{next};
    }
    void object_table() {
        gp[ecx] = load(Entry, 0x4ecbd0u);
        gp[edx] = load(Entry + 6, gp[ecx] + 0x44);
    }
    void select(Word handle) {
        gp[eax] = 3 * flags.logic(handle & 0xffffu, 4);
    }
    Word selected_unit(Word pc) {
        return load(pc, gp[edx] + 4 * gp[eax] + 8);
    }
    void convert(__m128 &lane, Word value) {
        lane = _mm_cvtsi32_ss(lane, std::bit_cast<std::int32_t>(value));
    }
    void rate(Word pc) {
        gp[ecx] = get(pc, gp[eax], ticks_per_second);
        convert(s.xmm[0], gp[ecx]);
    }
    bool above(__m128 a, __m128 b) {
        flags.scalar_compare(a, b, false);
        return !flags.cf && !flags.zf;
    }
    // The two negative countdown writes spill through opposite stack slots.
    // The float is reloaded before FISTP, and the byte after the integer store.
    template<bool Restart> void delay_contact() {
        constexpr Word input = Restart ? 8 : 12, output = Restart ? 12 : 8;
        rate(Restart ? 0xe5530 : 0xe55db);
        s.xmm[0] = product(s.xmm[0], scalar(Restart ? 0xe5538 : 0xe55e3, 0x46a0cc));
        spill(Restart ? 0xe5540 : 0xe55eb, input, s.xmm[0]);
        round_time(Restart ? 0xe5546 : 0xe55f1, input, Restart ? 0xe554a : 0xe55f5, output);
        const auto ticks = read(Restart ? 0xe554e : 0xe55f9, gp[esp] + output, 1);
        set_low_byte(gp[edx], flags.minus(0, ticks, 1));
        if constexpr (Restart) gp[edi] = pop(0xe5554);
        put(Restart ? 0xe5555 : 0xe55ff, gp[esi], unit::contact_ticks, gp[edx]);
    }
    void return_contact(Word restore, Word end) {
        gp[esi] = pop(restore);
        gp[esp] = flags.plus(gp[esp], 8, 4);
        finish(end, 4);
    }
    // E54F0. A negative count recovers only while the contact is absent.
    // A new target starts at zero. A continuing target counts signed ticks
    // until the authored interval expires and the delay becomes negative.
    void update_contact() {
        gp[esp] = flags.minus(gp[esp], 8, 4);
        push(0xe54fc, gp[esi]);
        push(0xe54fd, gp[edi]);
        gp[edi] = gp[eax];
        select(gp[edi]);
        gp[esi] = selected_unit(0xe5508);
        const auto count = get(0xe550c, gp[esi], unit::contact_ticks);
        set_low_byte(gp[eax], count);
        this->test8(gp[eax]);
        flags.minus(gp[ebx], none, 4);
        if (count < 0) {
            if (gp[ebx] == none) {
                reached(recovering);
                set_low_byte(gp[eax], flags.increment(low_byte(gp[eax]), 1, false));
                gp[edi] = pop(0xe551d);
                put(0xe551e, gp[esi], unit::contact_ticks, gp[eax]);
                return return_contact(0xe5524, 0xe5528);
            }
            reached(restart_delay);
            gp[eax] = load(0xe552b, clock_address);
            delay_contact<true>();
            return return_contact(0xe555b, 0xe555f);
        }
        if (accept_contact()) {
            const auto previous = get(0xe5596, gp[esi], unit::contact);
            flags.minus(previous, gp[ebx], 4);
            if (previous != gp[ebx]) {
                reached(new_contact);
                gp[edi] = pop(0xe559e);
                put(0xe559f, gp[esi], unit::contact, gp[ebx]);
                put(0xe55a5, gp[esi], unit::contact_ticks, 0);
                return return_contact(0xe55ac, 0xe55b0);
            }
            reached(repeat_contact);
            const auto ticks = get(0xe55b3, gp[esi], unit::contact_ticks);
            set_low_byte(gp[eax], flags.increment(std::uint8_t(ticks), 1, false));
            put(0xe55bb, gp[esi], unit::contact_ticks, gp[eax]);
            gp[eax] = std::int8_t(gp[eax]);
            convert(s.xmm[0], gp[eax]);
            gp[eax] = load(0xe55c8, clock_address);
            s.xmm[0] = product(s.xmm[0], scalar(0xe55cd, gp[eax] + 4));
            if (above(s.xmm[0], scalar(0xe55d2, 0x46a178))) {
                reached(elapsed_contact);
                delay_contact<false>();
            }
        }
        gp[edi] = pop(0xe5605);
        return_contact(0xe5606, 0xe560a);
    }
    bool accept_contact() {
        if (gp[ebx] == none) { reached(no_contact); return false; }
        push(0xe556b, none);
        gp[eax] = gp[ebx];
        if (!native_frame_object_body::transfer_port(*this, 0xe556fu, 0xe5574u))
            child(0xe556f, 0xe5574, 0xbcdf0);
        this->test32(gp[eax]);
        if (!gp[eax]) { reached(rejected); return false; }
        gp[eax] = gp[ebx];
        child(0xe557e, 0xe5583, 0x1d1eb0);
        flags.minus(get(0xe5583, gp[esi], unit::parent), none, 4);
        if (!flags.zf) return true;
        reached(check_parent);
        push(0xe558c, gp[edi]);
        child(0xe558d, 0xe5592, 0x2039b0);
        this->test8(gp[eax]);
        if (flags.zf) reached(parent_rejected);
        return !flags.zf;
    }

    // E6BD0. The elapsed and retry counters are signed bytes. A successful
    // request writes the rounded interval and then ages it in the same tick.
    void update_request() {
        gp[esp] = flags.minus(gp[esp], 8, 4);
        select(gp[edi]);
        push(0xe6be6, gp[ebx]);
        push(0xe6be7, gp[esi]);
        gp[esi] = selected_unit(0xe6be8);
        {
            const UnitView row(*this, gp[esi]);
            gp[eax] = row.get(0xe6bec, unit::requests);
            set_low_byte(gp[ecx], row.get(0xe6bf2, unit::elapsed));
        }
        gp[eax] = flags.right(gp[eax], 1, 4, false);
        set_low_byte(gp[eax], flags.logic(gp[eax] & 1, 1));
        set_low_byte(gp[ebx], flags.logic(0, 1));
        flags.minus(low_byte(gp[ecx]), 127, 1);
        if (std::int8_t(gp[ecx]) < 127) {
            reached(advance_elapsed);
            set_low_byte(gp[ecx], flags.increment(low_byte(gp[ecx]), 1, false));
            put(0xe6c05, gp[esi], unit::elapsed, gp[ecx]);
        } else reached(max_elapsed);
        flags.minus(low_byte(gp[eax]), 0, 1);
        if (!low_byte(gp[eax])) {
            reached(no_request);
            put(0xe6caa, gp[esi], unit::retry, 0);
        } else {
            reached(requested);
            try_request();
            const auto ticks = get(0xe6c90, gp[esi], unit::retry);
            set_low_byte(gp[eax], ticks);
            flags.minus(low_byte(gp[eax]), 127, 1);
            if (ticks < 127) {
                reached(advance_retry);
                set_low_byte(gp[eax], flags.increment(low_byte(gp[eax]), 1, false));
                put(0xe6c9c, gp[esi], unit::retry, gp[eax]);
                return return_request(0xe6ca2, 0xe6ca5, 0xe6ca9);
            }
            reached(max_retry);
        }
        return_request(0xe6cb0, 0xe6cb3, 0xe6cb7);
    }
    void return_request(Word restore_unit, Word restore_saved, Word end) {
        gp[esi] = pop(restore_unit);
        set_low_byte(gp[eax], gp[ebx]);
        gp[ebx] = pop(restore_saved);
        gp[esp] = flags.plus(gp[esp], 8, 4);
        finish(end);
    }
    void try_request() {
        gp[eax] = load(0xe6c13, clock_address);
        rate(0xe6c18);
        s.xmm[0] = product(s.xmm[0], scalar(0xe6c20, 0x456918));
        spill(0xe6c28, 12, s.xmm[0]);
        round_time(0xe6c2e, 12, 0xe6c32, 8);
        flags.minus(get(0xe6c36, gp[esi], unit::parent), none, 4);
        if (!flags.zf) {
            gp[edx] = get(0xe6c3f, gp[esi], unit::retry);
            flags.minus(gp[edx], slot(0xe6c46, 8), 4);
            if (!this->less()) { reached(wait_retry); return; }
        }
        gp[ecx] = get(0xe6c4c, gp[esi], unit::elapsed);
        convert(s.xmm[0], gp[ecx]);
        s.xmm[0] = product(s.xmm[0], scalar(0xe6c57, gp[eax] + 4));
        if (!above(s.xmm[0], scalar(0xe6c5c, 0x46a284))) { reached(wait_time); return; }
        gp[eax] = gp[edi];
        child(0xe6c67, 0xe6c6c, 0xe65a0);
        this->test8(gp[eax]);
        if (low_byte(gp[eax])) { reached(unit_ready); return; }
        flags.minus(get(0xe6c70, gp[esi], unit::action), 1, 2);
        if (flags.zf) { reached(busy); return; }
        push(0xe6c7a, gp[edi]);
        child(0xe6c7b, 0xe6c80, 0xe6cc0);
        this->test8(gp[eax]);
        if (!low_byte(gp[eax])) { reached(failed); return; }
        reached(succeeded);
        set_low_byte(gp[edx], read(0xe6c84, gp[esp] + 8, 1));
        put(0xe6c88, gp[esi], unit::retry, gp[edx]);
        set_low_byte(gp[ebx], 1);
    }

    // E5610. Unit and definition tests precede the downward collision query.
    // The animation descriptor uses a signed displacement.
    bool probe_allowed() {
        {
            const UnitView row(*this, gp[edi]);
            const auto movement = row.get(0xe5630, unit::movement);
            set_low_byte(gp[eax], flags.right(movement, 7, 1, false));
            this->test8(gp[eax] & 1);
            if (movement & 0x80) { reached(motion_blocked); return false; }
            flags.minus(row.get(0xe5641, unit::mode), 1, 1);
            if (!flags.zf) { reached(mode_blocked); return false; }
            gp[ecx] = flags.right(row.get(0xe564e, unit::flags), 9, 4, false);
            this->test8(gp[ecx] & 1);
            if (gp[ecx] & 1) { reached(object_blocked); return false; }
            gp[edx] = row.get(0xe5660, unit::definition);
        }
        gp[eax] = load(0xe5662, 0x4f0414);
        gp[edx] = flags.shift(flags.logic(gp[edx] & 0xffffu, 4), 4, 4);
        gp[ecx] = load(0xe5670, gp[eax] + gp[edx] + 8);
        gp[edx] = flags.right(load(0xe5674, gp[ecx] + 0x1f0), 2, 4, false);
        this->test8(gp[edx] & 1);
        if (gp[edx] & 1) { reached(definition_blocked); return false; }
        {
            const UnitView row(*this, gp[edi]);
            flags.minus(row.get(0xe5686, unit::support), none, 4);
            if (flags.zf) { reached(no_support); return false; }
            gp[eax] = row.get(0xe5693, unit::animation_offset);
        }
        flags.minus(load(0xe569a, gp[edi] + gp[eax] + 0x7c), 0x0e0000c3, 4);
        if (flags.zf) { reached(animation_blocked); return false; }
        push(0xe56a8, 0x3f000000); // 0.5 seconds
        child(0xe56ad, 0xe56b2, 0x1494f0);
        gp[ecx] = get(0xe56b2, gp[edi], unit::ready_ticks);
        flags.minus(gp[ecx], gp[eax], 4);
        if (flags.zf || this->less()) { reached(too_early); return false; }
        return true;
    }
    void prepare_probe() {
        reached(probe);
        gp[edx] = load(0xe56c1, 0x4ecc1c);
        gp[ebp] = load(0xe56c7, gp[edx] + 0x144);
        gp[esi] = gp[esp] + 12;
        gp[eax] = gp[ebx];
        if (!native_frame_object_position::transfer_port(*this, 0xe56d3u, 0xe56d8u, gp[eax], gp[esi]))
            child(0xe56d3, 0xe56d8, 0xbbe00);

        // Subtract the small offset from the center, then form the full
        // displacement. The original publishes center.y after delta.y.
        auto &v = s.xmm;
        gp[eax] = load(0xe56d8, 0x474d1c);
        v[0] = scalar(0xe56dd, 0x46a240);
        v[1] = scalar(0xe56e5, gp[eax]);
        v[2] = scalar(0xe56e9, gp[esp] + 12);
        v[1] = product(v[1], v[0]);
        v[2] = _mm_sub_ss(v[2], v[1]);
        v[1] = product(scalar(0xe56f7, gp[eax] + 4), v[0]);
        spill(0xe5700, 12, v[2]);
        v[2] = _mm_sub_ss(scalar(0xe5706, gp[esp] + 16), v[1]);
        v[1] = product(scalar(0xe5710, gp[eax] + 8), v[0]);
        v[0] = _mm_sub_ss(scalar(0xe5719, gp[esp] + 20), v[1]);
        v[1] = scalar(0xe5723, gp[eax]);
        spill(0xe5727, 20, v[0]);
        v[0] = scalar(0xe572d, 0x46a10c);
        v[1] = product(v[1], v[0]);
        spill(0xe5739, 32, v[1]);
        v[1] = product(scalar(0xe573f, gp[eax] + 4), v[0]);
        spill(0xe5748, 36, v[1]);
        v[1] = product(scalar(0xe574e, gp[eax] + 8), v[0]);
        gp[eax] = gp[ebx];
        spill(0xe5759, 16, v[2]);
        spill(0xe575f, 40, v[1]);
        store(0xe5765, gp[esp] + 0x74, 2, 0xffff);
    }
    bool falling() {
        if (!probe_allowed()) return false;
        prepare_probe();
        child(0xe576c, 0xe5771, 0xe04b0);
        this->test8(gp[eax]);
        const bool first = !flags.zf;
        reached(first ? mask_first : mask_second);
        gp[eax] = gp[esp] + 0x50;
        push(0xe5777, gp[eax]);
        push(0xe5778, none);
        push(0xe577a, none);
        gp[ecx] = gp[esp] + 0x2c;
        gp[edx] = gp[esi];
        push(0xe5782, gp[ecx]);
        push(0xe5783, gp[edx]);
        push(first ? 0xe5786 : 0xe578d, first ? 0x800001 : 0x84000d);
        child(0xe5792, 0xe5797, 0x16c620);
        this->test8(gp[eax]);
        if (flags.zf) { reached(no_hit); return true; }

        // Save the hit point, then obtain the current center and velocity.
        gp[eax] = slot(0xe579f, 0x58);
        gp[ecx] = slot(0xe57a3, 0x5c);
        gp[edx] = slot(0xe57a7, 0x60);
        save(0xe57ab, 0x2c, gp[eax]);
        gp[esi] = gp[esp] + 0x44;
        gp[eax] = gp[ebx];
        save(0xe57b5, 0x30, gp[ecx]);
        save(0xe57b9, 0x34, gp[edx]);
        if (!native_frame_object_position::transfer_port(*this, 0xe57bdu, 0xe57c2u, gp[eax], gp[esi]))
            child(0xe57bd, 0xe57c2, 0xbbe00);
        push(0xe57c2, 0);
        gp[ecx] = gp[esp] + 0x3c;
        gp[eax] = gp[ebx];
        if (!native_frame_object_velocity::transfer_port(*this, 0xe57cau, 0xe57cfu))
            child(0xe57ca, 0xe57cf, 0xbc200);
        auto &v = s.xmm;
        v[1] = scalar(0xe57cf, gp[esp] + 0x40);
        if (above(v[1], scalar(0xe57d5, 0x46a0e8))) { reached(rising); return false; }
        gp[eax] = get(0xe57de, gp[edi], unit::support);
        flags.minus(gp[eax], none, 4);
        v[0] = scalar(0xe57e7, gp[ebp] + 0x64);
        if (gp[eax] != none) {
            reached(support_scale);
            child(0xe57ee, 0xe57f3, 0x1ea360);
        } else reached(support_changed);

        // Compare squared speed plus the acceleration term against the
        // squared threshold. Unordered follows the fall path.
        v[2] = scalar(0xe57f3, gp[esp] + 0x4c);
        v[2] = _mm_sub_ss(v[2], scalar(0xe57f9, gp[esp] + 0x34));
        gp[eax] = load(0xe57ff, 0x52be68);
        v[0] = product(v[0], scalar(0xe5804, 0x449fd4));
        v[2] = product(v[2], scalar(0xe580c, gp[eax]));
        v[2] = product(v[2], scalar(0xe5810, 0x46a11c));
        v[3] = product(v[1], v[1]);
        v[1] = v[0];
        v[2] = sum(v[2], v[3]);
        v[1] = product(v[1], v[0]);
        const bool below = above(v[1], v[2]);
        reached(below ? below_limit : above_limit);
        return !below;
    }
    void check_event() {
        gp[eax] = load(0xe584d, clock_address);
        rate(0xe5852);
        spill(0xe585a, 0x1c, s.xmm[0]);
        round_time(0xe5860, 0x1c, 0xe5864, 0x18);
        // A store or an overlapping stack slot may have changed the count.
        gp[edx] = get(0xe5868, gp[edi], unit::fall_ticks);
        flags.minus(gp[edx], slot(0xe586f, 0x18), 4);
        if (this->less()) { reached(short_count); return; }

        gp[ecx] = get(0xe5875, gp[edi], unit::last_event);
        gp[edx] = gp[ecx] - 1;
        this->test32(gp[edx]);
        // Only the exact value one takes this extra test in TU1.5.
        if (gp[ecx] == 1) {
            gp[edx] = get(0xe5882, gp[eax], ticks_per_second);
            convert(s.xmm[0], gp[edx]);
            s.xmm[0] = product(s.xmm[0], scalar(0xe588a, 0x46a0cc));
            convert(s.xmm[1], gp[ecx]);
            s.xmm[0] = sum(s.xmm[0], s.xmm[1]);
            convert(s.xmm[1], get(0xe589a, gp[eax], current_tick));
            if (!above(s.xmm[1], s.xmm[0])) { reached(recent); return; }
        }
        reached(deliver);
        gp[eax] = get(0xe58a4, gp[eax], current_tick);
        push(0xe58a7, 0);
        push(0xe58a9, 0xd);
        put(0xe58ab, gp[edi], unit::last_event, gp[eax]);
        push(0xe58b1, gp[ebx]);
        gp[eax] = flags.logic(none, 4);
        gp[edx] = 0xe;
        child(0xe58ba, 0xe58bf, 0x117240);
    }
    void update_fall() {
        gp[esp] = flags.minus(gp[esp], 0xa0, 4);
        push(0xe561f, gp[ebp]);
        select(gp[ebx]);
        push(0xe562a, gp[esi]);
        push(0xe562b, gp[edi]);
        gp[edi] = selected_unit(0xe562c);
        if (falling()) {
            const auto ticks = get(0xe582f, gp[edi], unit::fall_ticks);
            gp[eax] = flags.increment(ticks, 4, false);
            flags.minus(gp[eax], 254, 4);
            if (gp[eax] > 254) {
                reached(max_count);
                gp[eax] = 254;
            } else reached(advance_count);
        } else {
            reached(clear_count);
            gp[eax] = flags.logic(0, 4);
        }
        put(0xe5847, gp[edi], unit::fall_ticks, gp[eax]);
        check_event();
        gp[edi] = pop(0xe58bf);
        gp[esi] = pop(0xe58c0);
        gp[ebp] = pop(0xe58c1);
        gp[esp] = flags.plus(gp[esp], 0xa0, 4);
        finish(0xe58c8);
    }

    void run() {
        try {
            object_table();
            if constexpr (Entry == 0xe54f0) update_contact();
            if constexpr (Entry == 0xe5610) update_fall();
            if constexpr (Entry == 0xe6bd0) update_request();
        } catch (...) {
            // An interrupted load or store exposes the local instruction's
            // ABI. A child fault already owns the live state and cursor.
            if (!in_child) { s.gp = gp; s.flags = flags; }
            throw;
        }
    }
};

template<Word Entry, class State, class Reference, class Route>
Word bridge(State &s, Reference reference, Route route) {
    static_assert(Entry == 0xe54f0 || Entry == 0xe5610 || Entry == 0xe6bd0);
    static const bool disabled = native_small_queries_detail::flag("HALO2_REFERENCE_MOVE_UNIT");
    static const bool verify = native_small_queries_detail::flag("HALO2_VERIFY_MOVE_UNIT");
    Word *cursor;
    if (disabled || !admissible<Entry>(s, cursor)) return none;
    const auto make = [&](State &state, Word *pc, native_object_tick_detail::Trace<State> *trace) {
        return Movement<Entry, State, Route>(state, pc, trace, route);
    };
    try {
        if (verify) {
            static native_small_queries_detail::VerifySummary total("TU1.5 movement");
            native_object_tick_detail::execute(s, cursor, true, coverage, total.calls, total, reference, make);
            total.hit = coverage.load();
        } else {
            auto update = make(s, cursor, nullptr);
            update.load();
            update.run();
            if (native_census_detail::enabled()) coverage.fetch_or(update.hit, std::memory_order_relaxed);
        }
    } catch (Resume resume) {
        // The observed remainder belongs to the live translated invocation.
        // A partial native prefix cannot be replayed as a completed entry.
        return resume.pc;
    }
    return 0;
}
} // namespace halo2::native_move_unit
