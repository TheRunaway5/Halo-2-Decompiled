#pragma once

#include "halo2/source_physics_store_observers_tu15.hpp"
#include "physics/runtime/native_tu15_frame_world_queries_boundary.hpp"

namespace halo2::native_frame_callbacks {
using Word = std::uint32_t;
using Half = std::uint16_t;
using Byte = std::uint8_t;
namespace fp = physics_world_runtime_detail;
namespace sse = native_aim_clusters::sse;
constexpr Word none = 0xffffffffu;
constexpr Word objects = 0x4ecbd0, definitions = 0x4f0414, components = 0x52be5c;
inline Word signed_byte(Word value) { return Word(std::bit_cast<std::int8_t>(Byte(value))); }
inline Word signed_half(Word value) { return Word(std::bit_cast<std::int16_t>(Half(value))); }

inline bool reference() {
    static const bool enabled = [] {
        const auto* value = std::getenv("HALO2_REFERENCE_FRAME_CALLBACKS");
        return value && *value;
    }();
    return enabled;
}

// Scene and phantom callbacks already use selected TU1.5 sites. Preserve
// the real child owner, including its observed ABI and return PC. No field
// view or cursor survives a service call. An unrecognized remap keeps its
// normal per-site translation through the original callable.
template<class State> struct Boundary : native_frame_world_queries::Queries<State> {
    using Base = native_frame_world_queries::Queries<State>;
    using Base::s;
    using Base::gp;
    using Base::flags;
    using Base::at;
    using Base::push;
    using Base::read;
    using Base::store;
    using Route = typename Base::Child;
    decltype(fp::WorldState::xmm)& x = s.xmm;
    Word& sp = gp[4];

    bool admitted() {
        this->cursor = nullptr;
        if (!sse::available || s.image != SourcePhysicsContactImage::TitleUpdate15 || s.active_mmx)
            return false;
        if (!s.services.instruction) return !s.observe;
        if (!s.instruction_cursor)
            return !s.observe && native_census_detail::uncursored(s, this->first, this->last);
        const auto* policy = s.live_instruction_cursor();
        if (!policy || !s.literal_service_sites || !State::has_literal_service_sites(*policy) ||
            (policy->first_trace && *policy->first_trace) ||
            (policy->second_trace && *policy->second_trace) ||
            (!policy->observation_only_stores && !source_physics_store_observer_is_read_only_tu15(s.observe)))
            return false;
        for (const auto site : policy->service_sites)
            if (site >= this->first && site <= this->last) return false;
        this->cursor = policy->position;
        return true;
    }
    void call(Word pc, Word target = 0, Word width = 5) {
        push(pc, pc + width);
        this->child(s, pc, target);
        if (!admitted()) throw native_frame_world_queries::Resume{pc + width};
    }
    Word byte(Word pc, Word address) const { return this->template read<Byte>(pc, address); }
    Word half(Word pc, Word address) const { return this->template read<Half>(pc, address); }
    Word slot(Word pc, Word offset) const { return read(pc, sp + offset); }
    void save(Word pc, Word offset, Word value) const { store(pc, sp + offset, value); }
    void reserve(Word size) const { sp = flags.minus(sp, size, 4); }
    void release(Word size) const { sp = flags.plus(sp, size, 4); }
    void set_byte(unsigned reg, Word value) const { s.set(reg, value, 1, 0); }
    void set_half(unsigned reg, Word value) const { s.set(reg, value, 2, 0); }
    Word plus(Word a, Word b) const { return flags.plus(a, b, 4); }
    Word increment(Word a) const { return flags.increment(a, 4, false); }
    bool less() const { return flags.sf != flags.of; }
    bool positive() const { return !flags.zf && !less(); }
    Word index(Word datum) const { return flags.logic(datum & 0xffffu, 4); }
    Word tag(Word datum) const { return flags.shift(index(datum), 4, 4); }
};

template<class State, class Frame> Word run(State& state, Word first, Word last,
        typename Frame::Route child, void (Frame::*method)()) {
    if (reference()) return none;
    Frame frame{{{state, child, first, last, 0}}};
    if (!frame.admitted()) return none;
    try { (frame.*method)(); }
    catch (native_frame_world_queries::Resume resume) { return resume.pc; }
    return 0;
}
} // namespace halo2::native_frame_callbacks
