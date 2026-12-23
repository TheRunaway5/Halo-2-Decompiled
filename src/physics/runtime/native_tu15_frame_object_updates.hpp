#pragma once
#include "physics/runtime/native_tu15_committed_store.hpp"
#include <array>
#include <cstdint>
#include <type_traits>

namespace halo2::physics_world_runtime_detail { struct WorldState; }

namespace halo2::native_frame_object_updates {
using State = physics_world_runtime_detail::WorldState;
using Word = std::uint32_t;
using Registers = std::array<Word,8>;

// These are the values at the LiveSupport callers. BE74C fixes the zero
// notice-suppression byte. 1DC352 has already pushed its frame argument
// when it supplies the object handle, unlike 1DC2DA.
// BE718 and BE72F both select component body 0. Each sends its own
// scratch address and re-reads the current component after the prior call.
struct Channel { Word site, component, output; };
struct Velocity { Word handle, linear, angular; Word resume = 0xbe753u; bool arg_pushed = false; };
struct Frame { Word site, handle, output; bool arg_pushed = false; };
struct Island { Word site, component; };
constexpr Word linear_site = 0xbe718u, angular_site = 0xbe72fu;
constexpr Word single_site = 0x1dc2dau, multiple_site = 0x1dc352u;
constexpr Word tick_site = 0x1d6fc4u, cluster_site = 0xbe664u;
struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    bool (*velocity)(const void *,State &,const Registers &,Word *,Velocity);
    bool (*frame)(const void *,State &,const Registers &,Word *,Frame);
    bool (*island)(const void *,State &,const Registers &,Word *,Island);
    bool (*channel)(const void *,State &,const Registers &,Word *,Channel);
};

template<class Caller, class Arguments>
bool attempt(Caller &s, Word *cursor, const Registers &gp, Arguments args) {
    if constexpr (std::is_convertible_v<Caller *,State *>) {
        const auto *provider = Provider::current;
        if (!provider) return false;
        const auto call = [&] {
            if constexpr (std::is_same_v<Arguments, Velocity>) return provider->velocity;
            else if constexpr (std::is_same_v<Arguments, Island>) return provider->island;
            else if constexpr (std::is_same_v<Arguments, Channel>) return provider->channel;
            else return provider->frame;
        }();
        return call && call(provider->context,s,gp,cursor,args);
    }
    return false;
}

template<class Port, class Arguments>
bool transfer(Port &port, Arguments args) {
    if (port.trace) return false;
    Word *cursor = port.cursor;
    if constexpr (std::is_convertible_v<decltype(&port.s),State *>) {
        if (!cursor) {
            const auto *pc = port.s.live_instruction_cursor();
            cursor = pc ? pc->position : nullptr;
        }
    }
    if (!attempt(port.s,cursor,port.gp,args)) return false;
    port.gp = port.s.gp;
    port.flags = port.s.flags;
    return true;
}

// The callers keep their GP registers in the port between calls.
// Publish them for each saved register as well as the CALL return word.
template<class Port>
void saved(Port &port, Word pc, Word value) {
    if constexpr (std::is_convertible_v<decltype(&port.s),State *>) {
        if (!port.trace) {
            port.s.gp = port.gp;
            port.s.flags = port.flags;
            port.at(pc);
            native_committed_store::push_word(port.s,pc,value);
            port.gp = port.s.gp;
            return;
        }
    }
    port.push(pc,value);
}

// A guard can reject either store, and an observer can stop immediately
// after it. Publish the caller's prepared operands before the first PUSH.
// Keep the replay port's original store and child log when verifying.
template<class Port, class Route>
void checked(Port &port, Route &route, Word argument_pc, Word value, Word site, Word next, Word target) {
    if constexpr (std::is_convertible_v<decltype(&port.s),State *>) {
        if (!port.trace) {
            auto &s = port.s;
            s.gp = port.gp;
            s.flags = port.flags;
            port.at(argument_pc);
            native_committed_store::push_word(s,argument_pc,value);
            port.at(site);
            native_committed_store::push_word(s,site,next);
            route(s,target,site);
            port.gp = s.gp;
            port.flags = s.flags;
            return;
        }
    }
    port.push(argument_pc,value);
    port.call_routed(route,site,next,target);
}
} // namespace halo2::native_frame_object_updates
