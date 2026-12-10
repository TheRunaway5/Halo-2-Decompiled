#pragma once
// Boundary adapter for geometry cache vertex buffer release pass, 22A810
// (native_tu15_geom_cache_release_vertex_buffers_systems.hpp).
// ABI: EAX = block_ptr, ESI = GeomResourceHeader* -> releases D3D buffers, RET 0.
// HALO2_REFERENCE_GEOM_CACHE_RELEASE_VERTEX_BUFFERS=1 restores the translated body.
// HALO2_VERIFY_GEOM_CACHE_RELEASE_VERTEX_BUFFERS=1 records the native run and replays
// the unmodified translated body against it.
#include "rendering/native_tu15_geom_cache_release_vertex_buffers_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_geom_cache_release_vertex_buffers_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_geom_cache_release_vertex_buffers;
using Access = logic::geom_cache_release_vertex_buffers::Access;
using Outcome = logic::geom_cache_release_vertex_buffers::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_GEOM_CACHE_RELEASE_VERTEX_BUFFERS"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_GEOM_CACHE_RELEASE_VERTEX_BUFFERS"); return v; }
enum Branch : unsigned {
    empty_resources,
    released_none,
    released_direct,
    released_indirect,
    branch_count,
};
static_assert(unsigned(Outcome::released_indirect) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Geom cache release vertex buffers"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x22a813u, 0x22a823u, 0x22a826u, 0x22a831u, 0x22a836u,
    0x22a841u, 0x22a849u, 0x22a850u, 0x22a859u, 0x22a865u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::count_loop_read) + 1u);

template<class State, class Route> struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r) : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t edi_val() const { return this->gp[edi]; }

    std::uint32_t prologue() {
        this->push(0x22a810u, this->gp[ebx]);
        this->gp[ebx] = this->gp[eax];
        return this->gp[esi];
    }
    std::uint32_t init_loop_and_payload(std::uint32_t off) {
        this->push(0x22a816u, this->gp[ebp]);
        this->gp[ebx] = this->flags.plus(this->gp[ebx], off, 4);
        this->gp[ebp] = this->flags.logic(this->gp[ebp] ^ this->gp[ebp], 4);
        return this->gp[ebx];
    }
    bool has_resources(std::uint32_t cnt) {
        this->flags.logic(cnt & cnt, 4);
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }
    void push_edi_zero() {
        this->push(0x22a820u, this->gp[edi]);
        this->gp[edi] = this->flags.logic(this->gp[edi] ^ this->gp[edi], 4);
    }
    std::uint32_t add_entry_ptr(std::uint32_t base) {
        this->gp[eax] = this->flags.plus(base, this->gp[edi], 4);
        return this->gp[eax];
    }
    bool is_status_invalid(std::uint32_t st, std::uint32_t inv) {
        this->flags.minus(st, inv, 4);
        return this->flags.zf;
    }
    bool is_vertex_buffer_kind(std::uint8_t k, std::uint8_t want) {
        this->flags.minus(k, want, 1);
        return this->flags.zf;
    }
    bool is_direct_sub_index(std::uint16_t sub, std::uint16_t direct_v) {
        this->gp[ecx] = (this->gp[ecx] & ~0xffffu) | sub;
        this->flags.minus(sub, direct_v, 2);
        return this->flags.zf;
    }
    std::uint32_t add_direct_payload(std::uint16_t poff, std::uint32_t payload) {
        this->gp[eax] = this->flags.plus(std::uint32_t(poff), payload, 4);
        return this->gp[eax];
    }
    void load_indirect_indices(std::uint16_t poff, std::uint16_t sub) {
        this->gp[edx] = std::uint32_t(poff);
        this->gp[eax] = std::uint32_t(sub);
    }
    std::uint32_t add_sub_element(std::uint32_t arr, std::uint32_t sh) {
        this->gp[eax] = this->flags.shift(this->gp[eax], sh, 4);
        this->gp[eax] = this->flags.plus(this->gp[eax], arr, 4);
        return this->gp[eax];
    }
    bool is_obj_nonzero(std::uint32_t obj) {
        this->gp[eax] = obj;
        this->flags.logic(obj & obj, 4);
        return !this->flags.zf;
    }
    void call_release_buffer(std::uint32_t target) {
        this->call_routed(route, 0x22a860u, 0x22a865u, target);
    }
    bool advance_resource_loop(std::uint32_t lim, std::uint32_t stride) {
        this->gp[ebp] = this->flags.increment(this->gp[ebp], 4, false);
        this->gp[edi] = this->flags.plus(this->gp[edi], stride, 4);
        this->flags.minus(this->gp[ebp], lim, 4);
        return this->flags.sf != this->flags.of;
    }
    void finish_no_edi() {
        this->gp[ebp] = this->pop(0x22a871u);
        this->gp[ebx] = this->pop(0x22a872u);
        this->ret(0x22a873u, 0u);
        this->publish(0x22a873u);
    }
    void finish_with_edi() {
        this->gp[edi] = this->pop(0x22a870u);
        finish_no_edi();
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        switch (a) {
        case count_init_read:
        case resources_ptr_read:
        case count_loop_read: this->gp[eax] = v; break;
        case entry_status_read:
        case sub_array_ptr_read: this->gp[ecx] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::geom_cache_release_vertex_buffers::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x22a810u, 0x22a873u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_geom_cache_release_vertex_buffers_detail
