#pragma once

#include "physics/runtime/native_tu15_aim_clusters_systems.hpp"
#include "physics/runtime/native_tu15_frame_animation_systems.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_frame_animation {
using logic::Word;
using logic::Manager;
using logic::Channel;
using logic::Keys;
using logic::none;
using enum native_object_tick_detail::boundary::Register;
namespace tick = native_object_tick_detail;
namespace sse = native_aim_clusters::sse;
namespace option = logic::option;
using sse::scalar;
using sse::bits;

template<class State> bool admissible(const State &s, Word *&cursor, Word first, Word last) {
    if (!sse::available || s.image != SourcePhysicsContactImage::TitleUpdate15 || s.active_mmx) return false;
    cursor = nullptr;
    if (!s.services.instruction) return !s.observe;
    if (!s.instruction_cursor)
        return !s.observe && native_census_detail::uncursored(s, first, last);
    const auto *policy = s.live_instruction_cursor();
    if (!policy || !State::has_literal_service_sites(*policy)) return false;
    return tick::admitted(s, first, last, cursor, false);
}

// A group covers only consecutive reads, with no writes, child calls or
// adapters between them. In particular, the keys are reloaded one at a
// time once the first live key store has been issued.
struct Group {
    Word base;
    std::span<const std::byte> bytes{};
    Group(const SourcePhysicsContactMemory &memory, Word address, std::size_t size) : base(address) {
        if (size > (std::uint64_t{1} << 32) - address) return;
        if (const auto view = memory.try_read_view(address, size); view && view->size() == size)
            bytes = *view;
    }
};

// An instruction subscriber or MMX alias can become live inside any
// child. The generated owner has one continuation at each return site.
struct Resume { Word pc; };

template<class State, class Services, Word first, Word last>
struct Boundary : tick::boundary::Port<State, true> {
    using Base = tick::boundary::Port<State, true>;
    using Base::s;
    using Base::gp;
    using Base::flags;
    using Base::cursor;
    using Base::trace;
    Services services;
    Boundary(State &state, Word *position, tick::Trace<State> *record, Services routes)
        : Base(state, position, record, {}), services(routes) {}

    Word slot(Word offset) const { return gp[esp] + offset; }
    void byte(unsigned reg, Word value) { s.set(reg, value, 1, 0); }
    Word read(Word pc, Word address, unsigned width = 4) {
        if (cursor) *cursor = pc;
        const Word value = physics_step_detail::r(s.memory, address, width);
        if (trace) trace->events.push_back({0, pc, address, width, value});
        return value;
    }
    Word field(const Group &group, Word pc, unsigned offset = 0, unsigned width = 4) {
        if (group.bytes.empty()) return read(pc, group.base + offset, width);
        Word value = 0;
        std::memcpy(&value, group.bytes.data() + offset, width);
        if (trace) trace->events.push_back({0, pc, group.base + offset, width, value});
        return value;
    }
    void write(Word pc, Word address, Word value, unsigned width = 4) {
        if (cursor) *cursor = pc;
        physics_step_detail::w(s.memory, s.observe, pc, address, width, value);
        if (trace) trace->events.push_back({1, pc, address, width, value & tick::width_mask(width)});
    }
    void push(Word pc, Word value) {
        gp[esp] -= 4;
        write(pc, gp[esp], value);
    }
    Word pop(Word pc) {
        const auto value = read(pc, gp[esp]);
        gp[esp] += 4;
        return value;
    }
    void call(Word pc, Word target) {
        if (native_frame_direct_dispatch::try_port(*this, pc, pc + 5, target)) return;
        push(pc, pc + 5);
        this->enter(target, [&](State &v) { services(v, target, pc); });
        if (!admissible(s, cursor, first, last)) throw Resume{pc + 5};
    }
    bool result() {
        this->test8(gp[eax]);
        return !flags.zf;
    }
    bool active(Word channel, Word graph_pc, Word index_pc) {
        const Group current{s.memory, channel, 8};
        flags.minus(field(current, graph_pc), gp[esi], 4);
        if (flags.zf) return false;
        flags.minus(field(current, index_pc, offsetof(Channel, animation), 2), gp[esi], 2);
        return !flags.zf;
    }

    bool above(__m128 a, __m128 b) {
        flags.scalar_compare(a, b, false);
        return !flags.cf && !flags.zf;
    }
};
} // namespace halo2::native_frame_animation
