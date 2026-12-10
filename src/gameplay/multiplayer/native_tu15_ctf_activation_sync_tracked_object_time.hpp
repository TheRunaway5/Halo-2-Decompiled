#pragma once
// Boundary adapter for CTF tracked objective holder timestamp sync, 160D40
// (native_tu15_ctf_activation_sync_tracked_object_time_systems.hpp).
// ABI: esi=object_datum -> void, leaf, RET 0.
// HALO2_REFERENCE_CTF_ACTIVATION_SYNC_TRACKED_OBJECT_TIME=1 restores translated body.
// HALO2_VERIFY_CTF_ACTIVATION_SYNC_TRACKED_OBJECT_TIME=1 verifies against reference.
#include "gameplay/multiplayer/native_tu15_ctf_activation_sync_tracked_object_time_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_ctf_activation_sync_tracked_object_time_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ctf_activation_sync_tracked_object_time;
using Access = logic::ctf_activation_sync_tracked_object_time::Access;
using Outcome = logic::ctf_activation_sync_tracked_object_time::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CTF_ACTIVATION_SYNC_TRACKED_OBJECT_TIME"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CTF_ACTIVATION_SYNC_TRACKED_OBJECT_TIME"); return v; }
enum Branch : unsigned { no_active_engine, no_holder, synced_time, branch_count };
static_assert(unsigned(Outcome::synced_time) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"CTF activation sync tracked object time"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x160d40u, 0x160d45u, 0x160d4bu, 0x160d56u, 0x160d67u, 0x160d72u,
    0x160d7au, 0x160d80u, 0x160d8bu, 0x160d8fu, 0x160d95u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::entry_time_w) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t)
        : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::globals_r || a == Access::entry_holder_r || a == Access::holder_ptr_r) this->gp[eax] = v;
        else if (a == Access::etype_r || a == Access::tracked_count_r ||
                 a == Access::objects_array_r || a == Access::objects_base_r || a == Access::holder_time_r) {
            this->gp[ecx] = v;
        } else if (a == Access::engine_r) {
            this->gp[edx] = v;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    bool test_nonnull(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !this->flags.zf;
    }
    bool begin_scan(std::uint32_t count) {
        this->gp[edx] = this->flags.logic(0u, 4);
        this->flags.logic(count & count, 4);
        return !(this->flags.zf || (this->flags.sf != this->flags.of));
    }
    std::uint32_t add_eax_c1c(std::uint32_t eg) {
        this->gp[eax] = this->flags.plus(eg, 0xc1cu, 4);
        return this->gp[eax];
    }
    std::uint32_t cmov_match(std::uint32_t d, std::uint32_t target, std::uint32_t cursor, std::uint32_t found) {
        this->flags.minus(d, target, 4);
        if (this->flags.zf) {
            this->gp[edx] = cursor;
            return cursor;
        }
        return found;
    }
    std::uint32_t add_eax_10(std::uint32_t cur) {
        this->gp[eax] = this->flags.plus(cur, 0x10u, 4);
        return this->gp[eax];
    }
    std::uint32_t dec_ecx(std::uint32_t count) {
        this->gp[ecx] = this->flags.increment(count, 4, true);
        return this->gp[ecx];
    }
    bool is_zero() const { return this->flags.zf; }
    bool is_invalid(std::uint32_t d) {
        this->flags.minus(d, logic::kInvalidDatum, 4);
        return this->flags.zf;
    }
    std::uint32_t scale_holder_slot(std::uint32_t holder) {
        const std::uint32_t idx = this->flags.logic(holder & 0xffffu, 4);
        this->gp[eax] = idx + idx * 2u;
        return this->gp[eax];
    }
    void finish() {
        this->ret(0x160d98u, 0u);
        this->publish(0x160d98u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ctf_activation_sync_tracked_object_time::run(memory, *this, this->gp[esi]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x160d40u, 0x160d98u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_ctf_activation_sync_tracked_object_time_detail
