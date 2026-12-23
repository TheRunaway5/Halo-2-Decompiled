#pragma once
#include "halo2/source_physics_store_observers_tu15.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "physics/runtime/native_tu15_required_owner_policy.hpp"
#include <array>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>
#include <utility>
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
#include "physics/runtime/native_tu15_mopp_ray_controller.hpp"
#include "physics/runtime/native_tu15_mopp_ray_slab_frame.hpp"
#include "physics/runtime/native_tu15_mopp_ray_diagnostic_frame.hpp"
#endif

namespace halo2::native_mopp_ray_traversal_detail {
struct Noop {
    static constexpr bool silent_hook = true;
    template<class State> void operator()(State &, std::uint32_t) const noexcept {}
};
inline bool reference(){
    static const bool enabled=[]{const auto*p=std::getenv("HALO2_REFERENCE_MOPP_RAY_TRAVERSAL");return p&&*p;}();return enabled;
}
// Both the private traversal and the entry tranche use the exact cursor and
// floating-point admission. Retained tails keep their original child owners.
template<bool RegisteredObserver=false,class State>bool initial_state_admitted(const State&s){
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    if(reference()||s.image!=SourcePhysicsContactImage::TitleUpdate15)return false;
    if constexpr(requires{s.selected_observation_pcs;})if(!s.selected_observation_pcs)return false;
    const auto&c=s.services.instruction_cursor;
    if(s.services.instruction){
        if(s.instruction_cursor!=&c||!s.literal_service_sites||!c.position||!c.callback_type||
           s.services.instruction.target_type()!=*c.callback_type||c.executor!=std::this_thread::get_id()||
           !c.literal_service_sites||c.service_sites.size()!=3||c.service_sites[0]!=0x38846eu||
           c.service_sites[1]!=0x21f590u||c.service_sites[2]!=0x33b595u||
           (c.first_trace&&*c.first_trace)||(c.second_trace&&*c.second_trace)||
           (s.observe&&!c.observation_only_stores&&
            !(RegisteredObserver&&source_physics_store_observer_is_read_only_tu15(s.observe))))return false;
    }else if(s.instruction_cursor||s.literal_service_sites||c.position||c.literal_service_sites||s.observe)return false;
    // The complete original CFG reaches three temporary x87 values. Every
    // recursive/external call is balanced at zero temporaries. Capacity for
    // all authored branches therefore requires at most five incoming values.
    return s.fp.count<=5u&&native_raw_x87_detail::supported(s);
#else
    (void)s;return false;
#endif
}
template<bool RegisteredObserver=false,class State>bool admitted(const State&s){
    if(!initial_state_admitted<RegisteredObserver>(s))return false;
    // A real child can rebind policy while this continuation is parked. This
    // explicit owned callback/capture contract is independent of the cursor
    // and store-observer capability; arbitrary providers remain refused.
    return native_required_owner_policy_detail::preserves_instruction_policy(s.services);
}
// The entry tranche ends before a retained branch or diagnostic instruction.
enum class EntryContinuation : std::uint8_t { retained, classify, diagnostic };
enum class EntryOwner : std::uint8_t { death, ai };

struct EntryRouteCounts {
    const char *owner;
    std::array<std::atomic<std::uint64_t>,3> calls{};
    ~EntryRouteCounts() {
        std::fprintf(stderr,"MOPP ray entry %s: retained=%llu classify=%llu diagnostic=%llu\n",owner,
            static_cast<unsigned long long>(calls[0].load(std::memory_order_relaxed)),
            static_cast<unsigned long long>(calls[1].load(std::memory_order_relaxed)),
            static_cast<unsigned long long>(calls[2].load(std::memory_order_relaxed)));
    }
};
template<EntryOwner Owner> EntryContinuation count_entry_route(EntryContinuation route) noexcept {
    // A route witness for live qualification. Never replay a guest store.
    static const bool report=[] {
        const auto *value=std::getenv("HALO2_REPORT_MOPP_RAY_ENTRY");
        return value && *value;
    }();
    if(report) {
        static EntryRouteCounts counts{Owner==EntryOwner::death ? "death" : "ai"};
        counts.calls[static_cast<unsigned>(route)].fetch_add(1,std::memory_order_relaxed);
    }
    return route;
}

template<EntryOwner Owner,class State> EntryContinuation entry_prefix(State &s) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    // Only DeathCycle's private live owner can supply a bound root.
    // Consume it before a recursive traversal can use this register file.
    if constexpr (Owner == EntryOwner::death && requires { s.ray_input; }) {
        if (const auto *input = std::exchange(s.ray_input, nullptr)) {
            auto &g = s.gp;
            g[5] = g[4] - 4;
            g[4] = s.flags.minus(s.flags.logic(g[5] & ~15u, 4), 0x194u, 4) - 12;
            g[6] = input->address;
            g[0] = input->opcode;
            s.flags.minus(g[0], 0x6bu, 4);
            g[7] = input->bounds;
            g[3] = input->variables;
            *s.instruction_cursor->position = 0x30aa9du;
            return count_entry_route<Owner>(EntryContinuation::classify);
        }
    }
    if(!admitted(s))return count_entry_route<Owner>(EntryContinuation::retained);
    Noop hook;
    native_mopp_ray_caller_detail::HostedMemory before{hook};
    const auto route=native_mopp_ray_caller_detail::with_deferred_hosted_frame(s,before,
        [&](auto &frame,auto) {
            if(frame.begin().valid_program_class)return EntryContinuation::classify;
            // 30AA94 is the last retired instruction on the invalid edge.
            if(s.instruction_cursor)*s.instruction_cursor->position=0x30aa94u;
            return EntryContinuation::diagnostic;
        });
    return count_entry_route<Owner>(route);
#else
    (void)s;
    return count_entry_route<Owner>(EntryContinuation::retained);
#endif
}

template<bool RegisteredObserver=false,class State,class Dispatch,class Before=Noop>
bool bridge(State&s,Dispatch dispatch,Before before={}){
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    if(!admitted<RegisteredObserver>(s))return false;
    auto slab=[](auto&state,auto&observe,auto&scope,auto opcode,auto&program){return native_mopp_ray_caller_detail::slab(state,observe,scope,opcode,program);};
    auto diagnostic=[](auto&state,auto&observe,auto&scope,auto&child){native_mopp_ray_caller_detail::DiagnosticFrame view{state,observe,scope,child};view.invoke();};
    native_mopp_ray_caller_detail::traverse(s,before,dispatch,slab,diagnostic);return true;
#else
    (void)s;(void)dispatch;(void)before;return false;
#endif
}

// Private equivalent of the retained caller's memory and observer interface.
template<bool RegisteredObserver=false,class State,class Dispatch,class Before=Noop>
bool bridge_hosted(State &state, Dispatch dispatch, Before before = {}) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    return bridge<RegisteredObserver>(state, std::move(dispatch), native_mopp_ray_caller_detail::HostedMemory{before});
#else
    (void)state; (void)dispatch; (void)before; return false;
#endif
}

template<class State,class Dispatch>
bool bridge_instanced_ray(State &state, Dispatch dispatch) {
    if (!state.observe || !source_physics_store_observer_is_read_only_tu15(state.observe) ||
        !admitted<true>(state)) return false;
    const auto return_slot = state.memory.try_read_view(state.gp[4], sizeof(std::uint32_t));
    if (!return_slot) return false;
    std::uint32_t return_pc{};
    std::memcpy(&return_pc, return_slot->data(), sizeof(return_pc));
    if (return_pc != 0x30b957u) return false;
    return bridge_hosted<true>(state, std::move(dispatch));
}
}
