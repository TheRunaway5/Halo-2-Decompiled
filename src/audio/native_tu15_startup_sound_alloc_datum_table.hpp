#pragma once
// Boundary adapter for startup sound datum table allocator, 11F5E0
// (native_tu15_startup_sound_alloc_datum_table_systems.hpp).
// ABI: eax=count, stack (name, stride) -> eax=table_ptr, RET 8.
// Routed children: 166A80, 16E450.
// HALO2_REFERENCE_STARTUP_SOUND_ALLOC_DATUM_TABLE=1 restores the translated body.
// HALO2_VERIFY_STARTUP_SOUND_ALLOC_DATUM_TABLE=1 records and replays against reference.
#include "audio/native_tu15_startup_sound_alloc_datum_table_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_startup_sound_alloc_datum_table_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_startup_sound_alloc_datum_table;
using Access = logic::startup_sound_alloc_datum_table::Access;
using Outcome = logic::startup_sound_alloc_datum_table::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_STARTUP_SOUND_ALLOC_DATUM_TABLE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_STARTUP_SOUND_ALLOC_DATUM_TABLE"); return v; }
enum Branch : unsigned { allocated, branch_count };
static_assert(unsigned(Outcome::allocated) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Startup sound alloc datum table"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x11f5e0u, 0x11f5e9u, 0x11f5efu, 0x11f613u, 0x11f625u, 0x11f630u, 0x11f636u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::arg_name_read) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;

    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &rt)
        : Port<State>(s, c, t, {}), route(rt) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t eax_val() const { return this->gp[eax]; }
    std::uint32_t esp_val() const { return this->gp[esp]; }

    void push_ebx_and_save_count(std::uint32_t count) {
        this->push(0x11f5e6u, this->gp[ebx]);
        this->gp[ebx] = count;
    }
    void push_ebp() { this->push(0x11f5eeu, this->gp[ebp]); }
    void push_esi_edi() {
        this->push(0x11f5f3u, this->gp[esi]);
        this->push(0x11f5f4u, this->gp[edi]);
    }
    std::uint32_t compute_aligned_alloc(
        std::uint32_t count, std::uint32_t stride, std::uint32_t base, std::uint32_t off,
        std::uint32_t header_bytes, std::uint32_t &alloc_bytes, std::uint32_t &new_off) {
        this->gp[ecx] = base + off;
        this->gp[edi] = this->flags.product(count, stride);
        this->gp[eax] = this->flags.right(count + 0x1fu, 5u, 4, true);
        this->gp[eax] = header_bytes + this->gp[edi] + this->gp[eax] * 4u;
        this->gp[esi] = this->gp[ecx] + 3u;
        this->gp[eax] = this->flags.minus(this->gp[eax], this->gp[ecx], 4);
        this->gp[esi] = this->flags.logic(this->gp[esi] & 0xfffffffcu, 4);
        this->gp[eax] = this->flags.plus(this->gp[eax], this->gp[esi], 4);
        this->gp[edx] = this->flags.plus(off, this->gp[eax], 4);
        alloc_bytes = this->gp[eax];
        new_off = this->gp[edx];
        return this->gp[esi];
    }
    void prepare_account_call(std::uint32_t tag) {
        this->push(0x11f617u, tag);
        this->gp[edi] = 4u;
        this->gp[eax] = this->gp[esp] + 0x1cu;
    }
    void call_account(std::uint32_t target) {
        this->call_routed(route, 0x11f62bu, 0x11f630u, target);
    }
    void call_init_table(std::uint32_t allocator, std::uint32_t name, std::uint32_t table,
                         std::uint32_t stride, std::uint32_t target) {
        this->push(0x11f63au, allocator);
        this->push(0x11f63bu, name);
        this->push(0x11f63cu, table);
        this->gp[ecx] = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4);
        this->gp[edx] = stride;
        this->call_routed(route, 0x11f641u, 0x11f646u, target);
    }
    void finish(std::uint32_t table, std::uint32_t pop_bytes) {
        this->gp[edi] = this->pop(0x11f646u);
        this->gp[eax] = table;
        this->gp[esi] = this->pop(0x11f649u);
        this->gp[ebp] = this->pop(0x11f64au);
        this->gp[ebx] = this->pop(0x11f64bu);
        this->ret(0x11f64cu, pop_bytes);
        this->publish(0x11f64cu);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        switch (a) {
        case arena_offset_read:
        case arg_name_read: this->gp[edx] = v; break;
        case arena_base_read: this->gp[eax] = v; break;
        case arg_stride_read: this->gp[ebp] = v; break;
        case allocator_read: this->gp[ecx] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::startup_sound_alloc_datum_table::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x11f5e0u, 0x11f64cu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route>(v, c, t, route);
        });
}
} // namespace halo2::native_startup_sound_alloc_datum_table_detail
