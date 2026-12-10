#pragma once
// Boundary adapter for renderer resource storage initializer, 1D640
// (native_tu15_renderer_resource_storage_init_systems.hpp).
// ABI: void (RET 0).
// HALO2_REFERENCE_RENDERER_RESOURCE_STORAGE_INIT=1 restores the translated body.
// HALO2_VERIFY_RENDERER_RESOURCE_STORAGE_INIT=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "rendering/renderer/native_tu15_renderer_resource_storage_init_systems.hpp"

namespace halo2::native_renderer_resource_storage_init_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_renderer_resource_storage_init;
using Access = logic::renderer_resource_storage_init::Access;
using Outcome = logic::renderer_resource_storage_init::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_RENDERER_RESOURCE_STORAGE_INIT"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_RENDERER_RESOURCE_STORAGE_INIT"); return v; }
enum Branch : unsigned { initialized_forward, initialized_backward, branch_count };
static_assert(unsigned(Outcome::initialized_backward) == Branch::initialized_backward);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Renderer resource storage init"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x1d645u, 0x1d64bu, 0x1d65bu, 0x1d667u, 0x1d66du,
    0x1d673u, 0x1d679u, 0x1d67fu, 0x1d685u, 0x1d687u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::storage_initialized_write) + 1u);

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    bool direction_backward() const { return (this->s.other_flags & 1024u) != 0u; }

    void prologue() {
        auto &gp = this->gp;
        gp[edx] = this->flags.logic(gp[edx] ^ gp[edx], 4);
        this->push(0x1d642u, gp[edi]);
        gp[eax] = this->flags.logic(gp[eax] ^ gp[eax], 4);
    }

    std::uint32_t begin_primary_zero() {
        this->gp[ecx] = logic::primary_table_dwords;
        this->gp[edi] = logic::primary_table_base;
        return logic::primary_table_base;
    }

    void step_primary_stosd(std::uint32_t next_edi, std::uint32_t remaining) {
        this->gp[edi] = next_edi;
        this->gp[ecx] = remaining;
    }

    std::uint32_t setup_secondary_zero() {
        this->gp[ecx] = logic::secondary_table_dwords;
        this->gp[edi] = logic::secondary_table_base;
        return logic::secondary_table_base;
    }

    void step_secondary_stosd(std::uint32_t next_edi, std::uint32_t remaining) {
        this->gp[edi] = next_edi;
        this->gp[ecx] = remaining;
    }

    void finish() {
        this->gp[edi] = this->pop(0x1d68eu);
        this->ret(0x1d68fu, 0u);
        this->publish(0x1d68fu);
    }

    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::renderer_resource_storage_init::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x1d640u, 0x1d68fu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_renderer_resource_storage_init_detail
