#pragma once
// Boundary adapter for render object LRU cache initializer, 13FC50
// (native_tu15_render_object_init_lru_cache_systems.hpp).
// ABI: stdcall(9 args = 36 bytes) -> void, children 16E450, 16E600, 32A4E0, RET 36.
// HALO2_REFERENCE_RENDER_OBJECT_INIT_LRU_CACHE=1 restores translated body.
// HALO2_VERIFY_RENDER_OBJECT_INIT_LRU_CACHE=1 verifies against reference.
#include "rendering/renderer/native_tu15_render_object_init_lru_cache_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_render_object_init_lru_cache_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_render_object_init_lru_cache;
using Access = logic::render_object_init_lru_cache::Access;
using Outcome = logic::render_object_init_lru_cache::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_RENDER_OBJECT_INIT_LRU_CACHE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_RENDER_OBJECT_INIT_LRU_CACHE"); return v; }
enum Branch : unsigned { initialized, branch_count };
static_assert(unsigned(Outcome::initialized) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Render object init lru cache"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x13fc50u, 0x13fc55u, 0x13fc5au, 0x13fc5fu, 0x13fc7cu, 0x13fc84u, 0x13fc95u,
    0x13fc9cu, 0x13fca0u, 0x13fca4u, 0x13fca7u, 0x13fcabu, 0x13fcaeu, 0x13fcb2u,
    0x13fcb5u, 0x13fcb8u, 0x13fcbcu, 0x13fcbfu, 0x13fcc2u, 0x13fcc5u,
    0x13fcd1u, 0x13fcd4u, 0x13fcd7u, 0x13fcdbu, 0x13fce1u, 0x13fce4u,
    0x13fceeu, 0x13fcf1u, 0x13fcf4u, 0x13fcf7u, 0x13fcfau, 0x13fcfdu, 0x13fd00u, 0x13fd03u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::bucket7_write) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp() const { return this->gp[Register::esp]; }
    bool df_set() const { return (this->s.other_flags & 0x400u) != 0u; }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::default_alloc_read: this->gp[eax] = v; break;
        case Access::arg_name_read: this->gp[ecx] = v; break;
        case Access::arg_count_read: this->gp[ebx] = v; break;
        case Access::arg_cache_read: this->gp[ebp] = v; break;
        case Access::arg_name2_read: this->gp[edx] = v; break;
        case Access::arg_a20_read:
        case Access::arg_a28_read:
        case Access::arg_a34_read: this->gp[eax] = v; break;
        case Access::arg_a24_read:
        case Access::arg_a30_read: this->gp[edx] = v; break;
        case Access::arg_a6c_read: this->gp[ecx] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void save_ebx() { this->push(0x13fc59u, this->gp[ebx]); }
    void save_ebp() { this->push(0x13fc5eu, this->gp[ebp]); }
    std::uint32_t call_init_datum(std::uint32_t def_alloc, std::uint32_t name_ptr, std::uint32_t cache) {
        this->push(0x13fc63u, this->gp[esi]);
        this->push(0x13fc64u, this->gp[edi]);
        this->push(0x13fc65u, def_alloc);
        this->push(0x13fc66u, name_ptr);
        this->gp[esi] = cache + 0x70u;
        this->push(0x13fc6au, this->gp[esi]);
        this->gp[ecx] = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4);
        this->gp[edx] = 0x18u;
        this->call_routed(route, 0x13fc72u, 0x13fc77u, 0x16e450u);
        this->gp[ebx] = 1u;
        return this->gp[esi];
    }
    void call_datum_reset() {
        this->call_routed(route, 0x13fc7fu, 0x13fc84u, 0x16e600u);
    }
    std::uint32_t begin_zero_header(std::uint32_t name_ptr2, std::uint32_t cache) {
        this->push(0x13fc88u, 0x20u);
        this->push(0x13fc8au, name_ptr2);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->gp[ecx] = 0x1cu;
        this->gp[edi] = cache;
        this->push(0x13fc94u, cache);
        return this->gp[edi];
    }
    void step_stosd(std::uint32_t &dst, std::uint32_t step4) {
        this->gp[edi] = dst + step4;
        --this->gp[ecx];
        dst = this->gp[edi];
    }
    void call_strncpy() {
        this->call_routed(route, 0x13fc97u, 0x13fc9cu, 0x32a4e0u);
    }
    void pop_strncpy_args_and_zero_ecx() {
        this->gp[Register::esp] = this->flags.plus(this->gp[Register::esp], 0xcu, 4);
        this->gp[ecx] = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4);
    }
    void set_neg1() { this->gp[eax] = this->flags.logic(this->gp[eax] | 0xffffffffu, 4); }
    void set_intmax_and_pop_edi_esi() {
        this->gp[eax] = 0x7fffffffu;
        this->gp[edi] = this->pop(0x13fcecu);
        this->gp[esi] = this->pop(0x13fcedu);
    }
    void epilog() {
        this->gp[ebp] = this->pop(0x13fd06u);
        this->gp[ebx] = this->pop(0x13fd07u);
        this->ret(0x13fd08u, 36u);
        this->publish(0x13fd08u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::render_object_init_lru_cache::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x13fc50u, 0x13fd08u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route>(v, c, t, route);
        });
}
} // namespace halo2::native_render_object_init_lru_cache_detail
