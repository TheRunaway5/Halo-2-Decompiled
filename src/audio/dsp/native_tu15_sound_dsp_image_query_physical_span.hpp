#pragma once
// Boundary adapter for sound DSP image query physical span (38E668).
#include "audio/dsp/native_tu15_sound_dsp_image_query_physical_span_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <atomic>
#include <cstdint>

namespace halo2::native_sound_dsp_image_query_physical_span_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_sound_dsp_image_query_physical_span;
using Access = logic::Access;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_DSP_IMAGE_QUERY_PHYSICAL_SPAN"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_DSP_IMAGE_QUERY_PHYSICAL_SPAN"); return v; }

enum Branch : unsigned {
    off_written, off_null, contig_null, single_page, contig_break, contig_reached_len, branch_count,
};

inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound DSP image query physical span"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x38e66cu, 0x38e66fu, 0x38e675u, 0x38e67au, 0x38e684u, 0x38e689u,
    0x38e68bu, 0x38e69cu, 0x38e6a1u, 0x38e6aau, 0x38e6afu, 0x38e6b5u,
    0x38e6c3u, 0x38e6c8u, 0x38e6ceu, 0x38e6d1u, 0x38e6d5u, 0x38e6d8u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::local_phys_ret_read) + 1u);

template<class State, class Dispatch>
struct Adapter : Port<State> {
    Dispatch &dispatch;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d) : Port<State>(s, c, t, {}), dispatch(d) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, unsigned, std::uint32_t v) {
        auto &gp = this->gp;
        switch (a) {
        case Access::out_off_arg_read: gp[Register::ecx] = v; break;
        case Access::va_arg_mask_read:
        case Access::va_arg_loop_read:
        case Access::va_delta_reload:
        case Access::out_contig_ptr_read:
        case Access::local_phys_ret_read: gp[Register::eax] = v; break;
        case Access::len_clamp_read: gp[Register::esi] = v; break;
        default: break;
        }
    }

    std::uint32_t ebp_off(std::uint32_t off) const { return this->gp[Register::ebp] + off; }
    void prologue() {
        auto &gp = this->gp;
        this->push(0x38e668u, gp[Register::ebp]);
        gp[Register::ebp] = gp[Register::esp];
        this->push(0x38e66bu, gp[Register::ecx]);
    }
    void push_arg(std::uint32_t pc, std::uint32_t v) { this->push(pc, v); }
    std::uint32_t call_get_phys(std::uint32_t cpc, std::uint32_t npc, std::uint32_t fn) {
        this->call(cpc, npc, fn, [&](State &v) { dispatch(v, fn, cpc, false); });
        return this->gp[Register::eax];
    }
    void save_base_phys_edx(std::uint32_t v) { this->gp[Register::edx] = v; }
    std::uint32_t mask_page_off_and_test_out(std::uint32_t va, std::uint32_t out_off) {
        this->gp[Register::eax] = this->flags.logic(va & 0xfffu, 4);
        this->flags.logic(out_off & out_off, 4);
        return this->gp[Register::eax];
    }
    bool cmp_nonzero(std::uint32_t v) { this->flags.minus(v, 0u, 4); return !this->flags.zf; }
    std::uint32_t init_span_probe(std::uint32_t page_off) {
        auto &gp = this->gp;
        this->push(0x38e691u, gp[Register::esi]);
        this->push(0x38e692u, gp[Register::edi]);
        gp[Register::edi] = logic::page_bytes;
        gp[Register::esi] = this->flags.minus(gp[Register::edi], page_off, 4);
        return gp[Register::esi];
    }
    bool span_lt(std::uint32_t span, std::uint32_t max_len) {
        this->flags.minus(span, max_len, 4);
        return this->flags.cf;
    }
    std::uint32_t init_contig_loop(std::uint32_t va, std::uint32_t base_phys, std::uint32_t span) {
        auto &gp = this->gp;
        gp[Register::eax] = this->flags.minus(va, base_phys, 4);
        this->push(0x38e6a6u, gp[Register::ebx]);
        gp[Register::ebx] = span + base_phys;
        return gp[Register::eax];
    }
    std::uint32_t add_eax_ebx(std::uint32_t delta) {
        this->gp[Register::eax] = this->flags.plus(delta, this->gp[Register::ebx], 4);
        return this->gp[Register::eax];
    }
    bool phys_eq_ebx(std::uint32_t got_phys) {
        this->flags.minus(this->gp[Register::ebx], got_phys, 4);
        return this->flags.zf;
    }
    std::uint32_t advance_contig_page() {
        auto &gp = this->gp;
        gp[Register::esi] = this->flags.plus(gp[Register::esi], gp[Register::edi], 4);
        gp[Register::ebx] = this->flags.plus(gp[Register::ebx], gp[Register::edi], 4);
        return gp[Register::esi];
    }
    bool cmp_span_pop_ebx(std::uint32_t span, std::uint32_t max_len) {
        this->flags.minus(span, max_len, 4);
        this->gp[Register::ebx] = this->pop(0x38e6cbu);
        return this->flags.cf;
    }
    void pop_edi() { this->gp[Register::edi] = this->pop(0x38e6d4u); }
    void pop_esi() { this->gp[Register::esi] = this->pop(0x38e6d7u); }
    void epilogue_and_return() {
        auto &gp = this->gp;
        gp[Register::esp] = gp[Register::ebp];
        gp[Register::ebp] = this->pop(0x38e6dbu);
        this->ret(0x38e6dcu, 16u);
        this->publish(0x38e6dcu);
    }
    void mark_off_written() { this->reached(Branch::off_written); }
    void mark_off_null() { this->reached(Branch::off_null); }
    void mark_contig_null() { this->reached(Branch::contig_null); }
    void mark_single_page() { this->reached(Branch::single_page); }
    void mark_contig_break() { this->reached(Branch::contig_break); }
    void mark_contig_reached_len() { this->reached(Branch::contig_reached_len); }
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

template<class State, class Reference, class Dispatch>
bool bridge(State &s, Reference reference, Dispatch dispatch) {
    return run_owner(s, 0x38e668u, 0x38e6dcu, reference_mode(), verify_mode(), coverage(), summary(), reference,
                     [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Dispatch>(v, c, t, dispatch); });
}

} // namespace halo2::native_sound_dsp_image_query_physical_span_detail
