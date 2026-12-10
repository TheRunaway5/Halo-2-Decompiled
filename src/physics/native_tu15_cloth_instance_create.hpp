#pragma once
// Boundary adapter for cloth instance creator, 119060
// (native_tu15_cloth_instance_create_systems.hpp).
// ABI: [ESP+4] = cloth_tag_datum, [ESP+8] = object_handle -> EAX = cloth_handle or -1, RET 8.
// HALO2_REFERENCE_CLOTH_INSTANCE_CREATE=1 restores the translated body.
// HALO2_VERIFY_CLOTH_INSTANCE_CREATE=1 records the native run and replays
// the unmodified translated body against it.
#include "physics/native_tu15_cloth_instance_create_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_cloth_instance_create_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_cloth_instance_create;
using Access = logic::cloth_instance_create::Access;
using Outcome = logic::cloth_instance_create::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CLOTH_INSTANCE_CREATE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CLOTH_INSTANCE_CREATE"); return v; }
enum Branch : unsigned {
    invalid_tag_datum,
    invalid_object_handle,
    alloc_failed,
    init_failed_freed,
    created,
    branch_count,
};
static_assert(unsigned(Outcome::created) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Cloth instance create"}; return v; }

inline std::uint32_t scalar_bits(__m128 v) { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(v)); }

inline constexpr std::uint32_t sites[]{
    0x119061u, // arg_tag_datum_read
    0x11906eu, // arg_object_handle_read
    0x119077u, // cloth_table_alloc_read
    0x11908au, // cloth_data_read
    0x11909du, // cloth_tag_write
    0x1190a0u, // cloth_object_write
    0x1190a3u, // cloth_timer_write
    0x1190b6u, // cloth_table_free_read
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::cloth_table_free_read) + 1u);

template<class State, class Route, class InitCloth> struct Adapter : Port<State> {
    Route &route;
    InitCloth &init_cloth;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r, InitCloth &ic)
        : Port<State>(s, c, t, {}), route(r), init_cloth(ic) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t d) const { return this->gp[esp] + d; }
    std::uint32_t edx_val() const { return this->gp[edx]; }
    std::uint32_t xmm0_bits() const { return scalar_bits(this->s.xmm[0]); }

    void push_ebx() { this->push(0x119060u, this->gp[ebx]); }
    bool set_invalid_eax_and_check(std::uint32_t tag_datum, std::uint32_t inv) {
        this->gp[eax] = this->flags.logic(this->gp[eax] | 0xffffffffu, 4);
        this->flags.minus(tag_datum, inv, 4);
        return this->flags.zf;
    }
    void push_edi() { this->push(0x11906du, this->gp[edi]); }
    bool is_invalid(std::uint32_t v, std::uint32_t inv) {
        this->flags.minus(v, inv, 4);
        return this->flags.zf;
    }
    void push_esi() { this->push(0x11907du, this->gp[esi]); }
    std::uint32_t call_alloc(std::uint32_t target) {
        this->call_routed(route, 0x11907eu, 0x119083u, target);
        return this->gp[eax];
    }
    bool save_handle_and_is_invalid(std::uint32_t h, std::uint32_t inv) {
        this->gp[esi] = h;
        this->flags.minus(h, inv, 4);
        return this->flags.zf;
    }
    std::uint32_t compute_instance_ptr(std::uint32_t cdata, std::uint32_t mask, std::uint32_t stride) {
        this->s.xmm[0] = _mm_xor_ps(this->s.xmm[0], this->s.xmm[0]);
        this->gp[eax] = this->flags.logic(this->gp[eax] & mask, 4);
        this->gp[eax] = this->flags.product(this->gp[eax], stride);
        this->gp[eax] = this->flags.plus(this->gp[eax], cdata, 4);
        return this->gp[eax];
    }
    bool call_init(std::uint32_t cloth_h, std::uint32_t obj_h) {
        this->push(0x1190a8u, cloth_h);
        this->gp[eax] = obj_h;
        this->call(0x1190abu, 0x1190b0u, 0x119ac0u, init_cloth);
        const std::uint8_t al = std::uint8_t(this->gp[eax] & 0xffu);
        this->flags.logic(al & al, 1);
        this->gp[eax] = this->gp[esi];
        return !this->flags.zf;
    }
    void call_free_and_set_invalid(std::uint32_t target) {
        this->call_routed(route, 0x1190bcu, 0x1190c1u, target);
        this->gp[eax] = this->flags.logic(this->gp[eax] | 0xffffffffu, 4);
    }
    void finish_ebx(std::uint32_t ret_pop) {
        this->gp[ebx] = this->pop(0x1190c6u);
        this->ret(0x1190c7u, ret_pop);
        this->publish(0x1190c7u);
    }
    void finish_edi_ebx(std::uint32_t ret_pop) {
        this->gp[edi] = this->pop(0x1190c5u);
        finish_ebx(ret_pop);
    }
    void finish_all(std::uint32_t ret_pop) {
        this->gp[esi] = this->pop(0x1190c4u);
        finish_edi_ebx(ret_pop);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == arg_tag_datum_read) this->gp[ebx] = value;
        else if (a == arg_object_handle_read) this->gp[edi] = value;
        else if (a == cloth_table_alloc_read || a == cloth_table_free_read) this->gp[edx] = value;
        else if (a == cloth_data_read) this->gp[ecx] = value;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::cloth_instance_create::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route, class InitCloth>
bool bridge(State &s, Reference reference, Route route, InitCloth init_cloth) {
    return run_owner(s, 0x119060u, 0x1190c7u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route, InitCloth>(v, c, t, route, init_cloth); });
}
} // namespace halo2::native_cloth_instance_create_detail
