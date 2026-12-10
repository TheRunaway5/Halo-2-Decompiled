#pragma once
// Boundary adapter for sound DSP image next physical page (38E6DF).
#include "audio/dsp/native_tu15_sound_dsp_image_next_physical_page_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <atomic>
#include <cstdint>

namespace halo2::native_sound_dsp_image_next_physical_page_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_sound_dsp_image_next_physical_page;
using Access = logic::Access;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_DSP_IMAGE_NEXT_PHYSICAL_PAGE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_DSP_IMAGE_NEXT_PHYSICAL_PAGE"); return v; }

enum Branch : unsigned { clamped_to_page, clamped_to_rem, chunk_written, chunk_null, branch_count };

inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound DSP image next physical page"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x38e6e3u, 0x38e6e7u, 0x38e6f0u, 0x38e6f2u, 0x38e6f9u, 0x38e700u,
    0x38e709u, 0x38e709u, 0x38e70bu, 0x38e70bu, 0x38e70du, 0x38e716u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::out_chunk_write) + 1u);

template<class State, class QueryChild>
struct Adapter : Port<State> {
    QueryChild &query_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, QueryChild &qc) : Port<State>(s, c, t, {}), query_child(qc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, unsigned, std::uint32_t v) {
        if (a == Access::rem_ptr_read) this->gp[Register::esi] = v;
        else if (a == Access::va_ptr_read) this->gp[Register::edi] = v;
        else if (a == Access::rem_reload || a == Access::out_chunk_ptr_read) this->gp[Register::edx] = v;
    }

    std::uint32_t ebp_off(std::uint32_t off) const { return this->gp[Register::ebp] + off; }
    void prologue_begin() {
        auto &gp = this->gp;
        this->push(0x38e6dfu, gp[Register::ebp]);
        gp[Register::ebp] = gp[Register::esp];
        this->push(0x38e6e2u, gp[Register::esi]);
    }
    void push_edi() { this->push(0x38e6e6u, this->gp[Register::edi]); }
    void push_query_prefix() {
        this->push(0x38e6eau, 0u);
        this->gp[Register::eax] = this->gp[Register::ebp] + 0xcu;
        this->push(0x38e6efu, this->gp[Register::eax]);
    }
    void push_arg(std::uint32_t pc, std::uint32_t v) { this->push(pc, v); }
    void call_query_span() { this->call(0x38e6f4u, 0x38e6f9u, logic::query_span_target, query_child); }
    std::uint32_t compute_step(std::uint32_t page_off, std::uint32_t rem) {
        auto &gp = this->gp;
        gp[Register::ecx] = logic::page_bytes;
        gp[Register::ecx] = this->flags.minus(gp[Register::ecx], page_off, 4);
        this->flags.minus(gp[Register::ecx], rem, 4);
        if (this->flags.cf) {
            this->reached(Branch::clamped_to_page);
        } else {
            this->reached(Branch::clamped_to_rem);
            gp[Register::ecx] = rem;
        }
        return gp[Register::ecx];
    }
    std::uint32_t add_flags(std::uint32_t a, std::uint32_t b) { return this->flags.plus(a, b, 4); }
    std::uint32_t sub_flags(std::uint32_t a, std::uint32_t b) { return this->flags.minus(a, b, 4); }
    bool test_out_and_pop_regs(std::uint32_t out_chunk) {
        this->flags.logic(out_chunk & out_chunk, 4);
        this->gp[Register::edi] = this->pop(0x38e712u);
        this->gp[Register::esi] = this->pop(0x38e713u);
        return !this->flags.zf;
    }
    void epilogue_and_return() {
        this->gp[Register::ebp] = this->pop(0x38e718u);
        this->ret(0x38e719u, 12u);
        this->publish(0x38e719u);
    }
    void mark_chunk_written() { this->reached(Branch::chunk_written); }
    void mark_chunk_null() { this->reached(Branch::chunk_null); }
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

template<class State, class Reference, class QueryChild>
bool bridge(State &s, Reference reference, QueryChild query_child) {
    return run_owner(s, 0x38e6dfu, 0x38e719u, reference_mode(), verify_mode(), coverage(), summary(), reference,
                     [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, QueryChild>(v, c, t, query_child); });
}

} // namespace halo2::native_sound_dsp_image_next_physical_page_detail
