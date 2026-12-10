#pragma once
// Boundary adapter for sound DSP image map scratch pages (38DE07).
#include "audio/dsp/native_tu15_sound_dsp_image_map_scratch_pages_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "halo2/source_sound_dsp_image_tu15.hpp"
#include <atomic>
#include <cstdint>

namespace halo2::native_sound_dsp_image_map_scratch_pages_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_sound_dsp_image_map_scratch_pages;
using Access = logic::Access;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_DSP_IMAGE_MAP_SCRATCH_PAGES"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_DSP_IMAGE_MAP_SCRATCH_PAGES"); return v; }

enum Branch : unsigned { mapped_pages, zero_pages, branch_count };

inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound DSP image map scratch pages"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x38de07u, 0x38de0au, 0x38de0du, 0x38de17u, 0x38de1au, 0x38de24u, 0x38de2eu,
    0x38de30u, 0x38de30u, 0x38de34u, 0x38de41u, 0x38de43u, 0x38de46u, 0x38de53u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::out_off_write) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, unsigned, std::uint32_t v) {
        auto &gp = this->gp;
        switch (a) {
        case Access::rem_read:
        case Access::pt_va_read:
        case Access::total_reload: gp[Register::edx] = v; break;
        case Access::total_read: gp[Register::eax] = v; break;
        case Access::count_arg_read: gp[Register::edi] = v; break;
        case Access::pages_arg_read: gp[Register::esi] = v; break;
        case Access::page_phys_read: gp[Register::ebx] = v; break;
        case Access::out_off_arg_read: gp[Register::ecx] = v; break;
        default: break;
        }
    }

    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[Register::esp] + off; }
    std::uint32_t current_ecx() const { return this->gp[Register::ecx]; }
    std::uint32_t current_edx() const { return this->gp[Register::edx]; }
    std::uint32_t current_esi() const { return this->gp[Register::esi]; }
    void push_edi() { this->push(0x38de0cu, this->gp[Register::edi]); }
    std::uint32_t sub_start_and_rem(std::uint32_t total, std::uint32_t rem, std::uint32_t count) {
        auto &gp = this->gp;
        gp[Register::eax] = this->flags.minus(total, rem, 4);
        gp[Register::edx] = this->flags.minus(rem, count, 4);
        this->flags.logic(count & count, 4);
        return gp[Register::eax];
    }
    bool count_positive() const { return !(this->flags.cf || this->flags.zf); }
    void push_ebx_esi() {
        this->push(0x38de22u, this->gp[Register::ebx]);
        this->push(0x38de23u, this->gp[Register::esi]);
    }
    std::uint32_t init_loop_ptrs(std::uint32_t pt_va, std::uint32_t start_idx, std::uint32_t pages) {
        auto &gp = this->gp;
        gp[Register::edx] = pt_va + start_idx * 8u;
        gp[Register::esi] = this->flags.plus(pages, 4u, 4);
        return gp[Register::edx];
    }
    std::uint32_t and_zero(std::uint32_t v) { return this->flags.logic(v & 0u, 4); }
    bool advance_loop(std::uint32_t &pte, std::uint32_t &src) {
        auto &gp = this->gp;
        gp[Register::edx] = this->flags.plus(gp[Register::edx], 8u, 4);
        gp[Register::esi] = this->flags.plus(gp[Register::esi], 0x10u, 4);
        gp[Register::edi] = this->flags.increment(gp[Register::edi], 4, true);
        pte = gp[Register::edx];
        src = gp[Register::esi];
        return !this->flags.zf;
    }
    void pop_esi_ebx() {
        this->gp[Register::esi] = this->pop(0x38de3fu);
        this->gp[Register::ebx] = this->pop(0x38de40u);
    }
    std::uint32_t sub_edx(std::uint32_t a, std::uint32_t b) {
        this->gp[Register::edx] = this->flags.minus(a, b, 4);
        return this->gp[Register::edx];
    }
    std::uint32_t shl12_eax(std::uint32_t v) {
        this->gp[Register::eax] = this->flags.shift(v, 0xcu, 4);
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
        this->gp[Register::edi] = this->pop(0x38de55u);
        this->ret(0x38de56u, 12u);
        this->publish(0x38de56u);
    }
    void mark_mapped_pages() { this->reached(Branch::mapped_pages); }
    void mark_zero_pages() { this->reached(Branch::zero_pages); }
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

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x38de07u, 0x38de56u, reference_mode(), verify_mode(), coverage(), summary(), reference,
                     [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}

} // namespace halo2::native_sound_dsp_image_map_scratch_pages_detail
