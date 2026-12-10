#pragma once
// Boundary adapter for final startup reset AI globals (1D0250).
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "platform/native_tu15_final_startup_reset_ai_globals_systems.hpp"
#include <atomic>
#include <cstdint>

namespace halo2::native_final_startup_reset_ai_globals_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_final_startup_reset_ai_globals;
using Access = logic::Access;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_FINAL_STARTUP_RESET_AI_GLOBALS"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_FINAL_STARTUP_RESET_AI_GLOBALS"); return v; }

enum Branch : unsigned { df_forward, df_reverse, branch_count };

inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Final startup reset AI globals"}; return v; }

inline constexpr std::uint32_t sites[]{ 0x1d0251u, 0x1d0260u, 0x1d0271u, 0x1d0274u, 0x1d0277u };
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::slot_count_write) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, unsigned, std::uint32_t v) {
        if (a == Access::globals_ptr_read) this->gp[Register::edi] = v;
        else if (a == Access::queue_ptr_read) this->gp[Register::eax] = v;
    }

    void push_edi() { this->push(0x1d0250u, this->gp[Register::edi]); }
    void zero_globals(std::uint32_t) {
        auto &gp = this->gp;
        gp[Register::eax] = this->flags.logic(gp[Register::eax] ^ gp[Register::eax], 4);
        gp[Register::ecx] = logic::globals_dwords;
        const bool rev = (this->s.other_flags & 1024u) != 0u;
        this->reached(rev ? Branch::df_reverse : Branch::df_forward);
        const std::uint32_t delta = rev ? 4294967292u : 4u;
        while (gp[Register::ecx]) {
            this->store(0x1d025eu, gp[Register::edi], 4, gp[Register::eax]);
            gp[Register::edi] += delta;
            --gp[Register::ecx];
        }
    }
    std::uint32_t prepare_queue_loop(std::uint32_t queue) {
        auto &gp = this->gp;
        gp[Register::eax] = this->flags.plus(queue, 0xau, 4);
        gp[Register::ecx] = logic::queue_slots;
        gp[Register::edx] = this->flags.logic(gp[Register::edx] | 0xffffffffu, 4);
        gp[Register::edi] = this->pop(0x1d0270u);
        return gp[Register::eax];
    }
    bool advance_queue_slot(std::uint32_t &cur) {
        auto &gp = this->gp;
        gp[Register::eax] = this->flags.plus(gp[Register::eax], 0x1cu, 4);
        gp[Register::ecx] = this->flags.increment(gp[Register::ecx], 4, true);
        cur = gp[Register::eax];
        return !this->flags.zf;
    }
    void return_done() {
        this->ret(0x1d0282u, 0u);
        this->publish(0x1d0282u);
    }
    using Port<State>::read;
    template<unsigned N, class A>
    std::uint32_t read(A a, std::uint32_t addr) {
        const auto v = Port<State>::read(this->instruction(a, addr), addr, N);
        if constexpr (requires(Adapter &self) { self.loaded(a, addr, N, v); }) this->loaded(a, addr, N, v);
        return v;
    }
    template<unsigned N, class A>
    void write(A a, std::uint32_t addr, std::uint32_t val) {
        Port<State>::store(this->instruction(a, addr), addr, N, val);
    }
    void run() {
        logic::Runtime::run(*this);
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x1d0250u, 0x1d0282u, reference_mode(), verify_mode(), coverage(), summary(), reference,
                     [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}

} // namespace halo2::native_final_startup_reset_ai_globals_detail
