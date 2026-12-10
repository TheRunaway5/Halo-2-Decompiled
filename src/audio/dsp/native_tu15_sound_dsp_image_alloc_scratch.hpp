#pragma once
// Boundary adapter for sound DSP image alloc scratch (388294).
#include "audio/dsp/native_tu15_sound_dsp_image_alloc_scratch_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <atomic>
#include <cstdint>

namespace halo2::native_sound_dsp_image_alloc_scratch_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_sound_dsp_image_alloc_scratch;
using Access = logic::Access;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_DSP_IMAGE_ALLOC_SCRATCH"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_DSP_IMAGE_ALLOC_SCRATCH"); return v; }

enum Branch : unsigned {
    hdr_alloc_ok, hdr_alloc_null, tbl_alloc_ok, tbl_alloc_null, upload_called, upload_skipped, branch_count,
};

inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound DSP image alloc scratch"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x3882abu, 0x3882abu, 0x3882aeu, 0x3882aeu,
    0x3882bau, 0x3882beu, 0x3882c4u,
    0x3882e8u, 0x3882f0u, 0x3882f7u,
    0x3882fau, 0x3882fdu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::hdr_code_read) + 1u);

template<class State, class InitChild, class BuildChild, class WriteChild, class Dispatch>
struct Adapter : Port<State> {
    InitChild &init_child;
    BuildChild &build_child;
    WriteChild &write_child;
    Dispatch &dispatch;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, InitChild &ic, BuildChild &bc, WriteChild &wc, Dispatch &d)
        : Port<State>(s, c, t, {}), init_child(ic), build_child(bc), write_child(wc), dispatch(d) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, unsigned, std::uint32_t v) {
        if (a == Access::self_tbl_reload) this->gp[Register::ecx] = v;
        else if (a == Access::self_hdr_reload) this->gp[Register::esi] = v;
    }

    std::uint32_t prologue_and_alloc_hdr() {
        auto &gp = this->gp;
        this->push(0x388294u, gp[Register::esi]);
        this->push(0x388295u, gp[Register::edi]);
        this->push(0x388296u, 1u);
        this->push(0x388298u, 8u);
        gp[Register::edi] = logic::pool_tag_dsbo;
        this->push(0x38829fu, gp[Register::edi]);
        gp[Register::esi] = gp[Register::ecx];
        return gp[Register::esi];
    }
    std::uint32_t call_alloc(std::uint32_t pc, std::uint32_t next) {
        this->call(pc, next, logic::pool_alloc_target,
                   [&](State &v) { dispatch(v, logic::pool_alloc_target, pc, false); });
        this->flags.logic(this->gp[Register::eax] & this->gp[Register::eax], 4);
        return this->gp[Register::eax];
    }
    std::uint32_t and_zero(std::uint32_t v) { return this->flags.logic(v & 0u, 4); }
    std::uint32_t zero_eax() {
        this->gp[Register::eax] = this->flags.logic(this->gp[Register::eax] ^ this->gp[Register::eax], 4);
        return 0u;
    }
    void push_table_alloc_prefix() {
        this->push(0x3882b6u, 1u);
        this->push(0x3882b8u, 0x28u);
    }
    void push_pool_tag() { this->push(0x3882bdu, this->gp[Register::edi]); }
    std::uint32_t call_init_table(std::uint32_t tbl) {
        this->push(0x3882d4u, 1u);
        this->gp[Register::ecx] = tbl;
        this->call(0x3882d8u, 0x3882ddu, logic::init_table_target, init_child);
        return this->gp[Register::eax];
    }
    void prep_build_table(std::uint32_t tbl) {
        this->push(0x3882e1u, logic::reserved_scratch_pages);
        this->gp[Register::ecx] = tbl;
    }
    void call_build_table() { this->call(0x3882ebu, 0x3882f0u, logic::build_table_target, build_child); }
    bool ptr_nonzero(std::uint32_t p) { this->flags.logic(p & p, 4); return !this->flags.zf; }
    void push_upload_arg(std::uint32_t pc, std::uint32_t v) { this->push(pc, v); }
    void call_write_bytes() {
        this->push(0x3882ffu, 0u);
        this->call(0x388301u, 0x388306u, logic::write_bytes_target, write_child);
    }
    void epilogue_and_return() {
        this->gp[Register::edi] = this->pop(0x388306u);
        this->gp[Register::esi] = this->pop(0x388307u);
        this->ret(0x388308u, 0u);
        this->publish(0x388308u);
    }
    void mark_hdr_alloc_ok() { this->reached(Branch::hdr_alloc_ok); }
    void mark_hdr_alloc_null() { this->reached(Branch::hdr_alloc_null); }
    void mark_tbl_alloc_ok() { this->reached(Branch::tbl_alloc_ok); }
    void mark_tbl_alloc_null() { this->reached(Branch::tbl_alloc_null); }
    void mark_upload_called() { this->reached(Branch::upload_called); }
    void mark_upload_skipped() { this->reached(Branch::upload_skipped); }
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

template<class State, class Reference, class InitChild, class BuildChild, class WriteChild, class Dispatch>
bool bridge(State &s, Reference reference, InitChild init_child, BuildChild build_child, WriteChild write_child, Dispatch dispatch) {
    return run_owner(s, 0x388294u, 0x388308u, reference_mode(), verify_mode(), coverage(), summary(), reference,
                     [&](State &v, std::uint32_t *c, Trace<State> *t) {
                         return Adapter<State, InitChild, BuildChild, WriteChild, Dispatch>(v, c, t, init_child, build_child, write_child, dispatch);
                     });
}

} // namespace halo2::native_sound_dsp_image_alloc_scratch_detail
