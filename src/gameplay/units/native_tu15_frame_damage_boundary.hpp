#pragma once

#include "halo2/source_physics_store_observers_tu15.hpp"
#include "physics/runtime/native_tu15_frame_world_queries_boundary.hpp"
#include "physics/runtime/native_tu15_move_unit.hpp"
#include <cerrno>
#include <cstdio>
#include <cstdlib>

namespace halo2::native_frame_damage {
using Word = std::uint32_t;
using Half = std::uint16_t;
using Byte = std::uint8_t;
namespace fp = physics_world_runtime_detail;
namespace sse = native_aim_clusters::sse;
using native_move_unit::product;
using native_move_unit::sum;
using sse::bits;
using sse::scalar;

constexpr Word none = 0xffffffffu;
constexpr Word objects = 0x4ecbd0, definitions = 0x4f0414, globals = 0x4ecc1c;
constexpr Word game_options = 0x4f3218, random_state = 0x4f3cd8;
constexpr Word one = 0x46a0d0, zero = 0x46a0ec, unsigned_bias = 0x46a0c8, random_scale = 0x46a160;
constexpr Word object_rows = 0x44, object_stride = 12, object_body = 8;
constexpr Word datum_index = 0xffff;
constexpr Word clock = 0x51df54;
inline Word signed_short(Word value) { return Word(std::bit_cast<std::int16_t>(Half(value))); }
inline Word signed_byte(Word value) { return Word(std::bit_cast<std::int8_t>(Byte(value))); }

inline bool reference() {
    static const bool value = []{
        const auto* p = std::getenv("HALO2_REFERENCE_FRAME_DAMAGE");
        return p && *p;
    }();
    return value;
}
inline bool report() {
    static const bool value = []{
        const auto* p = std::getenv("HALO2_FRAME_DAMAGE_STATS");
        return p && *p;
    }();
    return value;
}

struct Resume { Word pc; };

// The game selects actual TU1.5 operands and return addresses in both
// observation modes. Public disc observers still see the canonical sites.
// No address or mutable field pointer can survive a child or a store.
template<class State> struct Delivery {
    using Route = void (*)(State&, Word, Word);
    using Branch = Word (*)(Word, SourcePhysicsContactImage);
    State& s;
    const Word first, last, delta;
    Route child;
    Branch branch;
    Word* cursor{};
    decltype(fp::WorldState::gp)& gp = s.gp;
    decltype(fp::WorldState::flags)& flags = s.flags;
    Word& sp = gp[4];
    decltype(fp::WorldState::xmm)& x = s.xmm;

    bool admit() {
        cursor = nullptr;
        if (!sse::available || s.image != SourcePhysicsContactImage::TitleUpdate15 || s.active_mmx)
            return false;
        if (!s.services.instruction) return !s.observe;
        if (!s.instruction_cursor)
            return !s.observe && native_census_detail::uncursored(s, first - delta, last);
        const auto* policy = s.live_instruction_cursor();
        if (!policy || !s.literal_service_sites || !State::has_literal_service_sites(*policy) ||
            (policy->first_trace && *policy->first_trace) ||
            (policy->second_trace && *policy->second_trace) ||
            (!policy->observation_only_stores && !source_physics_store_observer_is_read_only_tu15(s.observe)))
            return false;
        for (const auto site : policy->service_sites)
            if (site >= first - delta && site <= last) return false;
        cursor = policy->position;
        return true;
    }
    Word at(Word pc) const {
        const Word visible = s.selected_observation_pcs ? pc : pc - delta;
        if (cursor) *cursor = visible;
        return visible;
    }
    template<class T = Word> Word read(Word pc, Word ptr) const {
        at(pc);
        if (const auto value = native_frame_world_queries::ordinary<T>(s.memory, ptr)) return *value;
        return physics_step_detail::r(s.memory, ptr, sizeof(T));
    }
    Word byte(Word pc, Word ptr) const { return read<Byte>(pc, ptr); }
    Word half(Word pc, Word ptr) const { return read<Half>(pc, ptr); }
    __m128 real(Word pc, Word ptr) const { return scalar(read(pc, ptr)); }
    long double extended(Word pc, Word ptr) const { return fp::ext(std::bit_cast<float>(read(pc, ptr))); }
    void store(Word pc, Word ptr, Word value, unsigned width = 4) const {
        physics_step_detail::w(s.memory, s.observe, at(pc), ptr, width, value);
    }
    void write(Word pc, Word ptr, __m128 value) const { store(pc, ptr, bits(value)); }
    void push(Word pc, Word value) const { s.push(at(pc), value); }
    Word pop(Word pc) const {
        const auto value = read(pc, sp);
        sp += 4;
        return value;
    }
    void finish(Word pc, Word args = 0) const { pop(pc); sp += args; }
    void call(Word pc, Word target = 0, Word width = 5) {
        push(pc, pc + width);
        child(s, pc, target);
        // A child may have enabled tracing or changed the observation
        // policy. Resume after the completed call, never replay it.
        if (!admit()) throw Resume{pc + width - delta};
    }
    void set_byte(unsigned reg, Word value) const { s.set(reg, value, 1, 0); }
    void set_half(unsigned reg, Word value) const { s.set(reg, value, 2, 0); }
    bool equal(Word a, Word b, unsigned width = 4) const {
        flags.minus(a,b,width);
        return flags.zf;
    }
    bool test(Word value, unsigned width = 4) const {
        flags.logic(value,width);
        return !flags.zf;
    }
    bool less() const { return flags.sf != flags.of; }
    bool above() const { return !flags.cf && !flags.zf; }
    bool greater(__m128 a, __m128 b) const {
        flags.scalar_compare(a, b, false);
        return above();
    }
    Word increase(Word value) const { return flags.increment(value, 4, false); }
    Word plus(Word value, Word add) const { return flags.plus(value, add, 4); }
    void reserve(Word amount) const { sp = flags.minus(sp, amount, 4); }
    void release(Word amount) const { sp = plus(sp, amount); }
    __m128 local(Word pc, Word offset) const { return real(pc, sp + offset); }
    void spill(Word pc, Word offset, __m128 value) const { write(pc, sp + offset, value); }
    void add_extended(Word pc) const {
        at(pc);
        s.fp.st(1) = fp::add(s.fp.st(1), s.fp.st(0));
        s.fp.pop();
    }
    // UCOMISS, followed by LAHF and TEST AH,44h. The parity flag is set
    // for unequal or unordered values. The AH residue is visible at faults.
    bool different(__m128 left, __m128 right) const {
        flags.scalar_compare(left, right, true);
        s.set(0, flags.bits() | 2, 1, 8);
        test((gp[0] >> 8) & 0x44, 1);
        return flags.pf;
    }
    void integer(Word pc, Word at_offset) const {
        at(pc);
        save(pc, at_offset, fp::integer_spill(s.fp.st(0)));
        s.fp.pop();
    }
    Word index(Word value) const { return flags.logic(value & datum_index, 4); }
    Word tag(Word value) const { return flags.shift(index(value), 4, 4); }
    void set_bits(Word pc, Word address, Word mask) const {
        store(pc, address, flags.logic(read(pc, address) | mask, 4));
    }
    void set_half_bits(Word pc, Word address, Word mask) const {
        store(pc, address, flags.logic(half(pc, address) | Half(mask), 2), 2);
    }
    void set_byte_bits(Word pc, Word address, Word mask) const {
        store(pc, address, flags.logic(byte(pc, address) | Byte(mask), 1), 1);
    }
    Word slot(Word pc, Word offset) const { return read(pc, sp + offset); }
    // The paired source reads each lane just before its own write. Keep
    // this ordering when the source and destination overlap in the bank.
    void vector(Word pc, Word& source, Word& target, Word& lane, Word destination) const {
        lane = read(pc, source);
        target = destination;
        store(pc + 5, target, lane);
        lane = read(pc + 7, source + 4);
        store(pc + 10, target + 4, lane);
        source = read(pc + 13, source + 8);
        store(pc + 16, target + 8, source);
    }
    void save(Word pc, Word offset, Word value) const { store(pc, sp + offset, value); }
    template<bool Copy = false> void transfer(Word pc) const {
        at(pc);
        const Word delta = s.other_flags & 1024 ? 0u - 4 : 4;
        while (gp[1]) {
            const Word value = Copy ? read(pc, gp[6]) : gp[0];
            store(pc, gp[7], value);
            if constexpr (Copy) gp[6] += delta;
            gp[7] += delta;
            --gp[1];
        }
    }

    void random();
    void object_event();
    void deferred_session();
    void difficulty();
    template<bool Shield> void maximum();
    void response_index();
    void directional_reaction();
    void publish_event();
    void play_reaction();
    void signed_angle();
    void detach();
    void deplete();
    void occupied();
    void body_damage();
    void shield_damage();
    void voice_sound();
    void voice_priority();
    void damage_voice();
    void reaction_level();
    void reaction_kind();
    void prepare_reaction();
    void attached_damage();
    void material_scale();
    void seat_scale();
    void disable_shield();
    void finish_section();
    void scale_section();
    void response_effect();
    void begin_units();
    void next_unit();
    void player_scale();
    void unit_feedback();
    void deliver_report();
    void report_response();
    void spatial_record();
    void notify_spatial();
    void notify_chain();
    void query_animation();
    void prepare_report();
    void owner_chain();
    void owner();
    void section_response();
    void section_damage();
    void distribute_regions();
};

template<class State> Word run(State& s, Word canonical, Word first, Word last,
        void (Delivery<State>::*method)(), typename Delivery<State>::Route route,
        typename Delivery<State>::Branch branch) {
    if (reference()) return none;
    Delivery<State> frame{s, first, last, first - canonical, route, branch};
    const bool admitted = frame.admit();
    if (report()) {
        const int saved_errno = errno;
        const auto* cursor = s.live_instruction_cursor();
        std::fprintf(stderr, "Damage frame entry=%x native=%u selected=%u cursor=%u trace=%u stores=%s\n",
            first, unsigned(admitted), unsigned(s.selected_observation_pcs), unsigned(bool(cursor)),
            cursor ? unsigned((cursor->first_trace && *cursor->first_trace) ||
                              (cursor->second_trace && *cursor->second_trace)) : 0,
            s.observe ? s.observe.target_type().name() : "none");
        errno = saved_errno;
    }
    if (!admitted) return none;
    try { (frame.*method)(); }
    catch (Resume resume) { return resume.pc; }
    return 0;
}
} // namespace halo2::native_frame_damage
