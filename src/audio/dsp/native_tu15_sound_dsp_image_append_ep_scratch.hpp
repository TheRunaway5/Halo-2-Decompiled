#pragma once
// Boundary adapter for sound DSP image append EP scratch (38F5F3).
#include "audio/dsp/native_tu15_sound_dsp_image_append_ep_scratch_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <atomic>
#include <cstdint>

namespace halo2::native_sound_dsp_image_append_ep_scratch_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_sound_dsp_image_append_ep_scratch;
using Access = logic::Access;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_DSP_IMAGE_APPEND_EP_SCRATCH"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_DSP_IMAGE_APPEND_EP_SCRATCH"); return v; }

enum Branch : unsigned { appended, branch_count };

inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound DSP image append EP scratch"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x38f5f9u, 0x38f5fbu, 0x38f5feu, 0x38f602u, 0x38f60au,
    0x38f610u, 0x38f612u, 0x38f615u, 0x38f617u,
    0x38f621u, 0x38f626u,
    0x38f62du, 0x38f630u, 0x38f634u, 0x38f637u, 0x38f63au, 0x38f63fu, 0x38f641u,
    0x38f651u, 0x38f651u, 0x38f656u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::gp_mgr_read) + 1u);

template<class State, class AppendChild>
struct Adapter : Port<State> {
    AppendChild &append_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, AppendChild &ac) : Port<State>(s, c, t, {}), append_child(ac) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, unsigned, std::uint32_t v) {
        auto &gp = this->gp;
        switch (a) {
        case Access::ep_tbl_0_read:
        case Access::ep_bdesc_0_read:
        case Access::ep_dsp_0_read:
        case Access::ep_tbl_2_read: gp[Register::edx] = v; break;
        case Access::base_off_arg_read: gp[Register::edi] = v; break;
        case Access::ep_tbl_1_read:
        case Access::ep_bdesc_1_read:
        case Access::ep_dsp_1_read: gp[Register::eax] = v; break;
        case Access::loop_bdesc_0_read:
        case Access::loop_va_read:
        case Access::loop_bdesc_1_read:
        case Access::loop_phys_read: gp[Register::ebx] = v; break;
        case Access::gp_mgr_read: gp[Register::ecx] = v; break;
        default: break;
        }
    }

    std::uint32_t ebp_off(std::uint32_t off) const { return this->gp[Register::ebp] + off; }
    std::uint32_t prologue() {
        auto &gp = this->gp;
        this->push(0x38f5f3u, gp[Register::ebp]);
        gp[Register::ebp] = gp[Register::esp];
        gp[Register::esp] = this->flags.minus(gp[Register::esp], logic::frame_bytes, 4);
        return gp[Register::ecx];
    }
    void push_ebx_edi() {
        this->push(0x38f600u, this->gp[Register::ebx]);
        this->push(0x38f601u, this->gp[Register::edi]);
    }
    std::uint32_t shr2_eax(std::uint32_t v) {
        this->gp[Register::eax] = this->flags.right(v, 2u, 4, false);
        return this->gp[Register::eax];
    }
    std::uint32_t init_desc_ptr() {
        this->gp[Register::eax] = this->gp[Register::ebp] + 0xffffffd4u;
        return this->gp[Register::eax];
    }
    std::uint32_t add_ebx(std::uint32_t a, std::uint32_t b) {
        this->gp[Register::ebx] = this->flags.plus(a, b, 4);
        return this->gp[Register::ebx];
    }
    void advance_page_and_desc(std::uint32_t &base_off, std::uint32_t &desc_cur) {
        auto &gp = this->gp;
        gp[Register::edi] = this->flags.plus(gp[Register::edi], logic::page_stride, 4);
        gp[Register::eax] = this->flags.plus(gp[Register::eax], 0x10u, 4);
        base_off = gp[Register::edi];
        desc_cur = gp[Register::eax];
    }
    std::uint32_t dec_flags(std::uint32_t v) { return this->flags.increment(v, 4, true); }
    bool loop_continue() const { return !this->flags.zf; }
    void call_append_and_return() {
        this->reached(Branch::appended);
        auto &gp = this->gp;
        this->push(0x38f659u, 3u);
        gp[Register::eax] = gp[Register::ebp] + 0xffffffd0u;
        this->push(0x38f65eu, gp[Register::eax]);
        this->call(0x38f65fu, 0x38f664u, logic::append_pages_target, append_child);
        gp[Register::edi] = this->pop(0x38f664u);
        gp[Register::ebx] = this->pop(0x38f665u);
        gp[Register::esp] = gp[Register::ebp];
        gp[Register::ebp] = this->pop(0x38f666u);
        this->ret(0x38f667u, 4u);
        this->publish(0x38f667u);
    }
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

template<class State, class Reference, class AppendChild>
bool bridge(State &s, Reference reference, AppendChild append_child) {
    return run_owner(s, 0x38f5f3u, 0x38f667u, reference_mode(), verify_mode(), coverage(), summary(), reference,
                     [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, AppendChild>(v, c, t, append_child); });
}

} // namespace halo2::native_sound_dsp_image_append_ep_scratch_detail
