#pragma once
// Boundary adapter for sound DSP image build page table (38DD54).
#include "audio/dsp/native_tu15_sound_dsp_image_build_page_table_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "halo2/source_sound_dsp_image_tu15.hpp"
#include <atomic>
#include <cstdint>

namespace halo2::native_sound_dsp_image_build_page_table_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_sound_dsp_image_build_page_table;
using Access = logic::Access;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_DSP_IMAGE_BUILD_PAGE_TABLE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_DSP_IMAGE_BUILD_PAGE_TABLE"); return v; }

enum Branch : unsigned { loop_entered, loop_skipped, gp_mmio, ep_mmio, branch_count };

inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound DSP image build page table"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x38dd5du, 0x38dd63u, 0x38dd6bu, 0x38dd6bu, 0x38dd7eu, 0x38dd87u, 0x38dd8au,
    0x38dd93u, 0x38dd95u, 0x38dd98u, 0x38dd9au, 0x38dd9du, 0x38dd9du, 0x38dda1u,
    0x38dda4u, 0x38dda6u, 0x38ddc0u, 0x38ddc3u, 0x38ddc3u, 0x38ddc8u, 0x38ddcbu,
    0x38ddd2u, 0x38ddd7u, 0x38dddbu, 0x38dddeu, 0x38dde8u, 0x38ddeau, 0x38ddf9u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::total_pages_ep_read) + 1u);

template<class State, class PageChild>
struct Adapter : Port<State> {
    PageChild &page_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, PageChild &pc) : Port<State>(s, c, t, {}), page_child(pc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, unsigned, std::uint32_t v) {
        auto &gp = this->gp;
        switch (a) {
        case Access::arg_reserved_read: gp[Register::ebx] = v; break;
        case Access::pt_bytes_read: gp[Register::edx] = v; break;
        case Access::pt_va_read: gp[Register::edi] = v; break;
        case Access::buf_bytes_read:
        case Access::loop_idx_read: gp[Register::ecx] = v; break;
        case Access::buf_va_read:
        case Access::total_pages_reload:
        case Access::pt_desc_reload:
        case Access::pt_phys_read:
        case Access::total_pages_gp_read:
        case Access::total_pages_ep_read: gp[Register::eax] = v; break;
        default: break;
        }
    }

    std::uint32_t ebp_off(std::uint32_t off) const { return this->gp[Register::ebp] + off; }
    void prologue_begin() {
        auto &gp = this->gp;
        this->push(0x38dd54u, gp[Register::ebp]);
        gp[Register::ebp] = gp[Register::esp];
        gp[Register::esp] = this->flags.minus(gp[Register::esp], logic::frame_bytes, 4);
        gp[Register::eax] = this->flags.logic(gp[Register::eax] ^ gp[Register::eax], 4);
        this->push(0x38dd5cu, gp[Register::ebx]);
    }
    std::uint32_t prologue_finish() {
        auto &gp = this->gp;
        this->push(0x38dd60u, gp[Register::esi]);
        gp[Register::esi] = gp[Register::ecx];
        return gp[Register::esi];
    }
    void cmp_kind_and_push_edi(std::uint32_t kind) {
        auto &gp = this->gp;
        this->flags.minus(kind, 1u, 4);
        this->push(0x38dd67u, gp[Register::edi]);
        set_low_byte(gp[Register::eax], this->flags.zf ? 0u : 1u);
    }
    std::uint32_t and_zero(std::uint32_t v) { return this->flags.logic(v & 0u, 4); }
    std::uint32_t compute_buf_desc() {
        auto &gp = this->gp;
        gp[Register::eax] = 0xcu + gp[Register::eax] + gp[Register::eax];
        gp[Register::eax] = this->flags.shift(gp[Register::eax], 4u, 4);
        gp[Register::ecx] = gp[Register::eax];
        gp[Register::eax] = logic::buf_desc_table_base + gp[Register::ecx];
        return gp[Register::eax];
    }
    std::uint32_t compute_pt_desc() {
        this->gp[Register::ecx] = logic::pt_desc_table_base + this->gp[Register::ecx];
        return this->gp[Register::ecx];
    }
    std::uint32_t shr3_zext16_edx(std::uint32_t v) {
        auto &gp = this->gp;
        gp[Register::edx] = this->flags.right(v, 3u, 4, false);
        gp[Register::edx] = gp[Register::edx] & 0xffffu;
        return gp[Register::edx];
    }
    bool sub_nonzero(std::uint32_t total, std::uint32_t reserved) {
        this->gp[Register::eax] = this->flags.minus(total, reserved, 4);
        return !this->flags.zf;
    }
    std::uint32_t call_next_phys_page() {
        auto &gp = this->gp;
        gp[Register::eax] = gp[Register::ebp] + 0xfffffffcu;
        this->push(0x38ddb2u, gp[Register::eax]);
        gp[Register::eax] = gp[Register::ebp] + 0xfffffff8u;
        this->push(0x38ddb6u, gp[Register::eax]);
        gp[Register::eax] = gp[Register::ebp] + 0xfffffff4u;
        this->push(0x38ddbau, gp[Register::eax]);
        this->call(0x38ddbbu, 0x38ddc0u, logic::next_phys_page_target, page_child);
        return gp[Register::eax];
    }
    std::uint32_t inc_and_cmp(std::uint32_t idx, std::uint32_t tot, std::uint32_t reserved) {
        auto &gp = this->gp;
        gp[Register::ecx] = this->flags.increment(idx, 4, false);
        gp[Register::eax] = this->flags.minus(tot, reserved, 4);
        this->flags.minus(gp[Register::ecx], gp[Register::eax], 4);
        return gp[Register::ecx];
    }
    bool loop_continue() const { return this->flags.cf; }
    bool cmp_zero(std::uint32_t v) { this->flags.minus(v, 0u, 4); return this->flags.zf; }
    std::uint32_t sub_eax(std::uint32_t a, std::uint32_t b) {
        this->gp[Register::eax] = this->flags.minus(a, b, 4);
        return this->gp[Register::eax];
    }
    void dsp_write(std::uint32_t pc, std::uint32_t addr, std::uint32_t val) {
        if (auto *mmio = dynamic_cast<halo2::SourceSoundDspImageMmioTu15 *>(&this->s.memory)) {
            if (this->cursor) *this->cursor = pc;
            mmio->write_sound_dsp_mmio(pc, addr, val);
            if (this->trace) this->trace->events.push_back({1, pc, addr, 4, val});
            return;
        }
        this->store(pc, addr, 4, val);
    }
    void epilogue_and_return() {
        auto &gp = this->gp;
        gp[Register::edi] = this->pop(0x38de00u);
        gp[Register::esi] = this->pop(0x38de01u);
        gp[Register::ebx] = this->pop(0x38de02u);
        gp[Register::esp] = gp[Register::ebp];
        gp[Register::ebp] = this->pop(0x38de03u);
        this->ret(0x38de04u, 4u);
        this->publish(0x38de04u);
    }
    void mark_loop_entered() { this->reached(Branch::loop_entered); }
    void mark_loop_skipped() { this->reached(Branch::loop_skipped); }
    void mark_gp_mmio() { this->reached(Branch::gp_mmio); }
    void mark_ep_mmio() { this->reached(Branch::ep_mmio); }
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

template<class State, class Reference, class PageChild>
bool bridge(State &s, Reference reference, PageChild page_child) {
    return run_owner(s, 0x38dd54u, 0x38de04u, reference_mode(), verify_mode(), coverage(), summary(), reference,
                     [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, PageChild>(v, c, t, page_child); });
}

} // namespace halo2::native_sound_dsp_image_build_page_table_detail
