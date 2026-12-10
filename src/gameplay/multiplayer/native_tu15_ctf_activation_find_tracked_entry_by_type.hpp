#pragma once
// Boundary adapter for CTF tracked objective entry lookup by type, 160E50
// (native_tu15_ctf_activation_find_tracked_entry_by_type_systems.hpp).
// ABI: bx=target_type -> eax=entry_ptr or 0, leaf, RET 0.
// HALO2_REFERENCE_CTF_ACTIVATION_FIND_TRACKED_ENTRY_BY_TYPE=1 restores translated body.
// HALO2_VERIFY_CTF_ACTIVATION_FIND_TRACKED_ENTRY_BY_TYPE=1 verifies against reference.
#include "gameplay/multiplayer/native_tu15_ctf_activation_find_tracked_entry_by_type_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_ctf_activation_find_tracked_entry_by_type_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ctf_activation_find_tracked_entry_by_type;
using Access = logic::ctf_activation_find_tracked_entry_by_type::Access;
using Outcome = logic::ctf_activation_find_tracked_entry_by_type::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CTF_ACTIVATION_FIND_TRACKED_ENTRY_BY_TYPE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CTF_ACTIVATION_FIND_TRACKED_ENTRY_BY_TYPE"); return v; }
enum Branch : unsigned { no_active_engine, empty_table, not_found, found_entry, branch_count };
static_assert(unsigned(Outcome::found_entry) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"CTF activation find tracked entry by type"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x160e51u, 0x160e57u, 0x160e5du, 0x160e6bu, 0x160e80u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::slot_type_r) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t)
        : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::globals_r) this->gp[edi] = v;
        else if (a == Access::etype_r) this->gp[ecx] = v;
        else if (a == Access::engine_r) this->gp[edx] = v;
        else if (a == Access::count_r) this->gp[esi] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void push_edi() { this->push(0x160e50u, this->gp[edi]); }
    bool zero_eax_and_test_engine(std::uint32_t engine) {
        this->gp[eax] = this->flags.logic(0u, 4);
        this->flags.logic(engine & engine, 4);
        return !this->flags.zf;
    }
    void push_esi() { this->push(0x160e6au, this->gp[esi]); }
    bool begin_scan(std::uint32_t count) {
        this->gp[ecx] = this->flags.logic(0u, 4);
        this->flags.logic(count & count, 4);
        return !(this->flags.zf || (this->flags.sf != this->flags.of));
    }
    std::uint32_t set_edx_first_type(std::uint32_t p) {
        this->gp[edx] = p;
        return p;
    }
    bool match_type(std::uint16_t cur, std::uint16_t target) {
        this->flags.minus(cur, target, 2);
        return this->flags.zf;
    }
    void select_entry(std::uint32_t eg, std::uint32_t idx) {
        this->gp[ecx] = this->flags.shift(idx, 4u, 4);
        this->gp[eax] = 0xc1cu + this->gp[ecx] + eg;
    }
    bool step_scan(std::uint32_t &idx, std::uint32_t &ptr, std::uint32_t count) {
        idx = this->flags.increment(idx, 4, false);
        ptr = this->flags.plus(ptr, 0x10u, 4);
        this->gp[ecx] = idx;
        this->gp[edx] = ptr;
        this->flags.minus(idx, count, 4);
        return this->flags.sf != this->flags.of;
    }
    void finish_pop_edi() {
        this->gp[edi] = this->pop(0x160e9bu);
        this->ret(0x160e9cu, 0u);
        this->publish(0x160e9cu);
    }
    void finish_pop_esi_edi() {
        this->gp[esi] = this->pop(0x160e9au);
        finish_pop_edi();
    }
    void finish_pop_esi_edi_not_found() {
        this->gp[esi] = this->pop(0x160e8du);
        this->gp[edi] = this->pop(0x160e8eu);
        this->ret(0x160e8fu, 0u);
        this->publish(0x160e8fu);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ctf_activation_find_tracked_entry_by_type::run(
            memory, *this, std::uint16_t(this->gp[ebx] & 0xffffu));
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x160e50u, 0x160e9cu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_ctf_activation_find_tracked_entry_by_type_detail
