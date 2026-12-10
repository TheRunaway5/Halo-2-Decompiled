#pragma once
// Boundary adapter for renderer debug storage initializer, 1EFD0
// (native_tu15_renderer_debug_storage_init_systems.hpp).
// ABI: void -> AL = success bool (RET 0).
// Direct calls: 1383C0, 1CFE0.
// HALO2_REFERENCE_RENDERER_DEBUG_STORAGE_INIT=1 restores the translated body.
// HALO2_VERIFY_RENDERER_DEBUG_STORAGE_INIT=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "rendering/renderer/native_tu15_renderer_debug_storage_init_systems.hpp"

namespace halo2::native_renderer_debug_storage_init_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_renderer_debug_storage_init;
using Access = logic::renderer_debug_storage_init::Access;
using Outcome = logic::renderer_debug_storage_init::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_RENDERER_DEBUG_STORAGE_INIT"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_RENDERER_DEBUG_STORAGE_INIT"); return v; }
enum Branch : unsigned {
    alloc_failed,
    surface_create_failed,
    initialized_ok,
    backward_zero_fill,
    branch_count,
};
static_assert(unsigned(Outcome::backward_zero_fill) == Branch::backward_zero_fill);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Renderer debug storage init"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x1f002u, 0x1f00eu, 0x1f014u, 0x1f01au, 0x1f021u, 0x1f03au, 0x1f03cu, 0x1f03fu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::entry_w0_invalid) + 1u);

template<class State, class CallAllocBmp, class CallSurface> struct Adapter : Port<State> {
    CallAllocBmp call_alloc_bmp;
    CallSurface call_surface;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, CallAllocBmp ca, CallSurface cs)
        : Port<State>(s, c, t, {}), call_alloc_bmp(ca), call_surface(cs) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    bool direction_backward() const { return (this->s.other_flags & 1024u) != 0u; }

    std::uint32_t prologue_and_alloc_bitmap() {
        auto &gp = this->gp;
        this->push(0x1efd0u, gp[ebx]);
        this->push(0x1efd1u, gp[esi]);
        this->push(0x1efd2u, logic::debug_bitmap_flags);
        this->push(0x1efd7u, logic::debug_bitmap_format);
        this->push(0x1efd9u, 0u);
        this->push(0x1efdbu, logic::debug_bitmap_dim);
        gp[eax] = logic::debug_bitmap_dim;
        gp[ebx] = 1u;
        this->push(0x1efeau, 0x1efefu);
        this->enter(0x1383c0u, [&](State &st) { call_alloc_bmp(st); });
        gp[esi] = gp[eax];
        return gp[esi];
    }

    bool test_nonnull_esi(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !this->flags.zf;
    }

    std::uint32_t begin_storage_zero() {
        auto &gp = this->gp;
        this->push(0x1eff5u, gp[edi]);
        gp[eax] = this->flags.logic(gp[eax] ^ gp[eax], 4);
        gp[ecx] = logic::debug_storage_dwords;
        gp[edi] = logic::debug_storage_base;
        return logic::debug_storage_base;
    }

    void step_stosd(std::uint32_t next_edi, std::uint32_t rem) {
        this->gp[edi] = next_edi;
        this->gp[ecx] = rem;
    }

    bool call_surface_create_and_pop_edi() {
        this->push(0x1f004u, 0x1f009u);
        this->enter(0x1cfe0u, [&](State &st) { call_surface(st); });
        this->flags.logic((this->gp[eax] & 0xffu) & (this->gp[eax] & 0xffu), 1);
        this->gp[edi] = this->pop(0x1f00bu);
        return !this->flags.zf;
    }

    void clear_success_bl() {
        const std::uint32_t bl = this->flags.logic((this->gp[ebx] & 0xffu) ^ (this->gp[ebx] & 0xffu), 1);
        this->gp[ebx] = (this->gp[ebx] & ~0xffu) | (bl & 0xffu);
    }

    std::uint32_t init_entries_loop() {
        this->gp[eax] = logic::debug_entries_base;
        this->gp[ecx] = logic::debug_entry_count;
        return logic::debug_entries_base;
    }

    void begin_entry_step(std::uint32_t cur) {
        this->gp[edx] = this->flags.logic(this->gp[edx] ^ this->gp[edx], 4);
        this->gp[esi] = cur;
    }

    std::uint32_t advance_entry_step(std::uint32_t cur) {
        this->gp[eax] = this->flags.plus(cur, logic::debug_entry_stride, 4);
        this->gp[ecx] = this->flags.increment(this->gp[ecx], 4, true);
        return this->gp[eax];
    }

    void finish() {
        auto &gp = this->gp;
        gp[esi] = this->pop(0x1f04bu);
        gp[eax] = (gp[eax] & ~0xffu) | (gp[ebx] & 0xffu);
        gp[ebx] = this->pop(0x1f04eu);
        this->ret(0x1f04fu, 0u);
        this->publish(0x1f04fu);
    }

    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::renderer_debug_storage_init::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class CallAllocBmp, class CallSurface>
bool bridge(State &s, Reference reference, CallAllocBmp call_alloc_bmp, CallSurface call_surface) {
    return run_owner(s, 0x1efd0u, 0x1f04fu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, CallAllocBmp, CallSurface>(v, c, t, call_alloc_bmp, call_surface);
        });
}
} // namespace halo2::native_renderer_debug_storage_init_detail
