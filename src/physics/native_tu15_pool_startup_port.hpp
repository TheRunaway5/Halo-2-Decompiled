#pragma once
// Dual-image Port subclass for physics_pool_startup_runtime_generated.cpp,
// where store/push observer sites use canonical MP1.1 PCs while instruction
// cursor publication uses TU1.5 selected() PCs (pc + CursorDelta).
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_pool_startup_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;

template<class State, std::uint32_t CursorDelta>
struct PoolStartupPort : Port<State> {
    using Base = Port<State>;
    PoolStartupPort(State &s, std::uint32_t *c, Trace<State> *t, std::span<const Edge> e = {}) : Base(s, c, t, e) {}

    void set_cursor(std::uint32_t pc) {
        if (this->cursor) *this->cursor = pc + CursorDelta;
    }

    std::uint32_t read(std::uint32_t pc, std::uint32_t address, unsigned width) {
        set_cursor(pc);
        const auto value = physics_step_detail::r(this->s.memory, address, width);
        if (this->trace) this->trace->events.push_back({0, pc, address, width, value});
        return value;
    }

    void store(std::uint32_t pc, std::uint32_t address, unsigned width, std::uint32_t value) {
        set_cursor(pc);
        physics_step_detail::w(this->s.memory, this->s.observe, pc, address, width, value);
        if (this->trace) {
            this->trace->events.push_back({1, pc, address, width,
                value & native_object_tick_detail::width_mask(width)});
        }
    }

    void push(std::uint32_t pc, std::uint32_t value) {
        this->gp[esp] -= 4u;
        store(pc, this->gp[esp], 4, value);
    }

    std::uint32_t pop(std::uint32_t pc) {
        const auto value = read(pc, this->gp[esp], 4);
        this->gp[esp] += 4u;
        return value;
    }

    void ret(std::uint32_t pc, std::uint32_t bytes) {
        pop(pc);
        this->gp[esp] += bytes;
    }

    template<class Child>
    void call(std::uint32_t pc, std::uint32_t next, std::uint32_t target, Child &&child) {
        push(pc, next);
        this->enter(target, child);
    }

    template<class Route>
    void call_routed(Route &route, std::uint32_t pc, std::uint32_t next, std::uint32_t target) {
        push(pc, next);
        this->enter(target, [&](State &v) { route(v, target, pc); });
    }

    void publish(std::uint32_t final_pc) {
        this->s.gp = this->gp;
        this->s.flags = this->flags;
        set_cursor(final_pc);
    }
};
} // namespace halo2::native_pool_startup_detail
