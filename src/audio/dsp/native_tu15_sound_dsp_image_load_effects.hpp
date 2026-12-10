#pragma once
// Boundary adapter for sound DSP image load effects (388309).
// Note: 0x38846Eu is an authenticated service site (GP request publication).
// This adapter admits when 0x38846Eu is the only service site inside
// [0x388309, 0x38847B] and faithfully delivers s.services.instruction(0x38846Eu)
// right before publishing the GP request word at 0x38846Eu.
#include "audio/dsp/native_tu15_sound_dsp_image_load_effects_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <atomic>
#include <cstdint>

namespace halo2::native_sound_dsp_image_load_effects_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_sound_dsp_image_load_effects;
using Access = logic::Access;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_DSP_IMAGE_LOAD_EFFECTS"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_DSP_IMAGE_LOAD_EFFECTS"); return v; }

enum Branch : unsigned {
    freed_old_effects,
    no_old_effects,
    alloc_failed,
    resize_failed,
    header_decrypt_failed,
    entry_decrypt_failed,
    zero_entries,
    entries_relocated,
    published_ok,
    branch_count,
};

inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound DSP image load effects"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x388314u, 0x388317u, 0x38831au, 0x38831cu, 0x388322u, 0x388328u, 0x388332u,
    0x38833du, 0x388340u, 0x38834bu, 0x38834bu, 0x38834fu, 0x388361u, 0x388370u,
    0x388373u, 0x388389u, 0x38838cu, 0x388391u, 0x38839du, 0x3883a1u, 0x3883a8u,
    0x3883cau, 0x3883cau, 0x3883ceu, 0x3883d3u, 0x3883d6u, 0x3883deu, 0x3883e1u,
    0x3883e4u, 0x3883e7u, 0x388401u, 0x388404u, 0x388404u, 0x388407u, 0x38840au,
    0x38840du, 0x388410u, 0x388410u, 0x388417u, 0x388417u, 0x388421u, 0x388421u,
    0x388428u, 0x388434u, 0x388434u, 0x388437u, 0x38843au, 0x388442u, 0x388442u,
    0x388445u, 0x388445u, 0x388448u, 0x38844bu, 0x38844fu, 0x388452u, 0x388455u,
    0x38846eu, 0x388470u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::gp_req_poll_read) + 1u);

template<class State>
bool admitted_with_gp_site(const State &s, std::uint32_t *&cursor) {
    if (reference_mode() || s.image != SourcePhysicsContactImage::TitleUpdate15) return false;
    if constexpr (requires { s.active_mmx; }) if (s.active_mmx) return false;
    cursor = nullptr;
    if (!s.services.instruction) return true;
    if (native_census_detail::enabled() && !s.instruction_cursor &&
        !s.services.instruction.template target<PhysicsInstructionRemapTu15>()) return true;
    if (!s.literal_service_sites || !s.instruction_cursor || !s.instruction_cursor->position) return false;
    const auto *policy = s.instruction_cursor;
    if ((policy->first_trace && *policy->first_trace) || (policy->second_trace && *policy->second_trace) ||
        (s.observe && !policy->observation_only_stores))
        return false;
    for (const auto site : policy->service_sites)
        if (site >= 0x388309u && site <= 0x38847bu && site != 0x38846eu) return false;
    cursor = policy->position;
    return true;
}

template<class State, class ResizeChild, class KeyChild, class DecryptChild, class Dispatch>
struct Adapter : Port<State> {
    ResizeChild &resize_child;
    KeyChild &key_child;
    DecryptChild &decrypt_child;
    Dispatch &dispatch;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, ResizeChild &rc, KeyChild &kc, DecryptChild &dc, Dispatch &d)
        : Port<State>(s, c, t, {}), resize_child(rc), key_child(kc), decrypt_child(dc), dispatch(d) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, unsigned, std::uint32_t v) {
        auto &gp = this->gp;
        switch (a) {
        case Access::mgr_tbl_read:
        case Access::tbl_buf_desc_read:
        case Access::dsp_hdr_0c_read:
        case Access::eff_count_read:
        case Access::local_size_reload:
        case Access::local_size_reload2:
        case Access::eff_count_reload:
        case Access::local_tbl_end_reload:
        case Access::loop_entry_size_reload:
        case Access::loop_mgr_read:
        case Access::loop_mgr_tbl_read:
        case Access::loop_tbl_scratch_read:
        case Access::loop_idx_cmp_read:
            gp[Register::eax] = v; break;
        case Access::dsp_base_read:
            gp[Register::ebx] = v; break;
        case Access::mgr_effects_read:
        case Access::mgr_tbl_reload:
        case Access::loop_ep_hdr_read:
        case Access::loop_ep_base_read:
        case Access::copy_size_read:
            gp[Register::ecx] = v; break;
        case Access::loop_mgr_reload:
        case Access::copy_dst_read:
            gp[Register::edi] = v; break;
        default: break;
        }
    }

    std::uint32_t ebp_off(std::uint32_t off) const { return this->gp[Register::ebp] + off; }
    std::uint32_t current_ecx() const { return this->gp[Register::ecx]; }
    std::uint32_t current_edi() const { return this->gp[Register::edi]; }

    std::uint32_t prologue() {
        auto &gp = this->gp;
        this->push(0x388309u, gp[Register::ebp]);
        gp[Register::ebp] = gp[Register::esp];
        gp[Register::esp] = this->flags.minus(gp[Register::esp], logic::frame_bytes, 4);
        this->push(0x38830fu, gp[Register::ebx]);
        this->push(0x388310u, gp[Register::esi]);
        this->push(0x388311u, gp[Register::edi]);
        gp[Register::edi] = gp[Register::ecx];
        return gp[Register::edi];
    }
    std::uint32_t add_eax(std::uint32_t a, std::uint32_t b) {
        this->gp[Register::eax] = this->flags.plus(a, b, 4);
        return this->gp[Register::eax];
    }
    std::uint32_t set_esi_eff_hdr(std::uint32_t dsp_base, std::uint32_t sum) {
        this->gp[Register::esi] = dsp_base + 0x818u + sum * 4u;
        return this->gp[Register::esi];
    }
    std::uint32_t compute_eff_bytes_and_test_old(std::uint32_t cnt, std::uint32_t old_eff) {
        auto &gp = this->gp;
        gp[Register::eax] = this->flags.increment(cnt, 4, true);
        gp[Register::eax] = this->flags.shift(gp[Register::eax], 5u, 4);
        gp[Register::eax] = this->flags.plus(gp[Register::eax], 0x28u, 4);
        this->flags.logic(old_eff & old_eff, 4);
        return gp[Register::eax];
    }
    void call_free_effects(std::uint32_t old_eff) {
        this->push(0x388345u, old_eff);
        this->call(0x388346u, 0x38834bu, logic::pool_free_target,
                   [&](State &v) { dispatch(v, logic::pool_free_target, 0x388346u, false); });
    }
    std::uint32_t and_zero(std::uint32_t v) { return this->flags.logic(v & 0u, 4); }
    std::uint32_t call_alloc_effects(std::uint32_t bytes) {
        this->push(0x388352u, 1u);
        this->push(0x388354u, bytes);
        this->push(0x388355u, logic::pool_tag_dsbo);
        this->call(0x38835au, 0x38835fu, logic::pool_alloc_target,
                   [&](State &v) { dispatch(v, logic::pool_alloc_target, 0x38835au, false); });
        this->flags.logic(this->gp[Register::eax] & this->gp[Register::eax], 4);
        return this->gp[Register::eax];
    }
    void set_oom() { this->gp[Register::eax] = logic::err_out_of_memory; }
    void push_arg(std::uint32_t pc, std::uint32_t v) { this->push(pc, v); }
    bool call_resize_scratch_failed() {
        this->call(0x388376u, 0x38837bu, logic::resize_scratch_target, resize_child);
        this->flags.logic(this->gp[Register::eax] & this->gp[Register::eax], 4);
        return this->flags.sf != this->flags.of;
    }
    std::uint32_t set_eax_code_base(std::uint32_t dsp_base) {
        this->gp[Register::eax] = dsp_base + 0x818u;
        return this->gp[Register::eax];
    }
    void call_init_key() {
        this->gp[Register::eax] = this->gp[Register::ebp] + 0xffffffe4u;
        this->push(0x388397u, this->gp[Register::eax]);
        this->call(0x388398u, 0x38839du, logic::init_key_target, key_child);
    }
    std::uint32_t shl3_eax(std::uint32_t v) {
        this->gp[Register::eax] = this->flags.shift(v, 3u, 4);
        return this->gp[Register::eax];
    }
    bool call_decrypt_check_hr(std::uint32_t cpc, std::uint32_t npc) {
        if (cpc == 0x3883afu) {
            this->gp[Register::eax] = this->gp[Register::ebp] + 0xffffffe4u;
            this->push(0x3883aeu, this->gp[Register::eax]);
        }
        this->call(cpc, npc, logic::decrypt_buf_target, decrypt_child);
        auto &gp = this->gp;
        this->flags.logic(gp[Register::eax] & gp[Register::eax], 4);
        if (!(this->flags.zf || (this->flags.sf != this->flags.of))) {
            gp[Register::eax] = this->flags.logic(gp[Register::eax] & 0xffffu, 4);
            gp[Register::eax] = this->flags.logic(gp[Register::eax] | 0x80070000u, 4);
            this->flags.logic(gp[Register::eax] & gp[Register::eax], 4);
        }
        return this->flags.sf != this->flags.of;
    }
    bool cmp_gt_zero(std::uint32_t cnt) {
        this->flags.minus(cnt, 0u, 4);
        return !(this->flags.cf || this->flags.zf);
    }
    std::uint32_t set_edi_first_entry(std::uint32_t eff_hdr) {
        this->gp[Register::edi] = eff_hdr + 8u;
        return this->gp[Register::edi];
    }
    std::uint32_t add_flags(std::uint32_t a, std::uint32_t b) { return this->flags.plus(a, b, 4); }
    std::uint32_t sub_ecx(std::uint32_t a, std::uint32_t b) {
        this->gp[Register::ecx] = this->flags.minus(a, b, 4);
        return this->gp[Register::ecx];
    }
    std::uint32_t sub_eax(std::uint32_t a, std::uint32_t b) {
        this->gp[Register::eax] = this->flags.minus(a, b, 4);
        return this->gp[Register::eax];
    }
    std::uint32_t compute_state_delta_and_advance_edi(std::uint32_t d04) {
        auto &gp = this->gp;
        gp[Register::ecx] = 0xffa0be7au;
        gp[Register::ecx] = this->flags.minus(gp[Register::ecx], d04, 4);
        gp[Register::edi] = this->flags.plus(gp[Register::edi], 0x20u, 4);
        gp[Register::ecx] = this->flags.shift(gp[Register::ecx], 2u, 4);
        return gp[Register::edi];
    }
    std::uint32_t inc_flags(std::uint32_t v) { return this->flags.increment(v, 4, false); }
    bool cmp_lt(std::uint32_t a, std::uint32_t b) {
        this->flags.minus(a, b, 4);
        return this->flags.cf;
    }
    std::uint32_t copy_effects_and_prepare_req(std::uint32_t len, std::uint32_t) {
        auto &gp = this->gp;
        gp[Register::eax] = len;
        gp[Register::ecx] = this->flags.right(len, 2u, 4, false);
        const bool rev = (this->s.other_flags & 1024u) != 0u;
        const std::uint32_t d4 = rev ? 4294967292u : 4u;
        while (gp[Register::ecx]) {
            const auto x = this->read(0x38845du, gp[Register::esi], 4);
            this->store(0x38845du, gp[Register::edi], 4, x);
            gp[Register::esi] += d4;
            gp[Register::edi] += d4;
            --gp[Register::ecx];
        }
        gp[Register::ecx] = gp[Register::eax];
        this->push(0x388461u, 3u);
        gp[Register::eax] = this->pop(0x388463u);
        gp[Register::ecx] = this->flags.logic(gp[Register::ecx] & gp[Register::eax], 4);
        gp[Register::ebx] = this->flags.plus(gp[Register::ebx], 0x810u, 4);
        const std::uint32_t d1 = rev ? 4294967295u : 1u;
        while (gp[Register::ecx]) {
            const auto x = this->read(0x38846cu, gp[Register::esi], 1);
            this->store(0x38846cu, gp[Register::edi], 1, x);
            gp[Register::esi] += d1;
            gp[Register::edi] += d1;
            --gp[Register::ecx];
        }
        return gp[Register::ebx];
    }
    void deliver_publish_service_site() {
        if (this->cursor) *this->cursor = 0x38846eu;
        if (this->s.services.instruction) {
            bool deliver = !this->s.instruction_cursor;
            if (!deliver) {
                for (const auto site : this->s.instruction_cursor->service_sites)
                    if (site == 0x38846eu) { deliver = true; break; }
            }
            if (deliver) {
                this->s.gp = this->gp;
                this->s.flags = this->flags;
                this->s.services.instruction(0x38846eu);
                this->load();
            }
        }
    }
    bool cmp_zero(std::uint32_t v) { this->flags.minus(v, 0u, 4); return this->flags.zf; }
    void zero_eax() { this->gp[Register::eax] = this->flags.logic(this->gp[Register::eax] ^ this->gp[Register::eax], 4); }
    void epilogue_and_return() {
        auto &gp = this->gp;
        gp[Register::edi] = this->pop(0x388477u);
        gp[Register::esi] = this->pop(0x388478u);
        gp[Register::ebx] = this->pop(0x388479u);
        gp[Register::esp] = gp[Register::ebp];
        gp[Register::ebp] = this->pop(0x38847au);
        this->ret(0x38847bu, 4u);
        this->publish(0x38847bu);
    }
    void mark_freed_old_effects() { this->reached(Branch::freed_old_effects); }
    void mark_no_old_effects() { this->reached(Branch::no_old_effects); }
    void mark_alloc_failed() { this->reached(Branch::alloc_failed); }
    void mark_resize_failed() { this->reached(Branch::resize_failed); }
    void mark_header_decrypt_failed() { this->reached(Branch::header_decrypt_failed); }
    void mark_entry_decrypt_failed() { this->reached(Branch::entry_decrypt_failed); }
    void mark_zero_entries() { this->reached(Branch::zero_entries); }
    void mark_entries_relocated() { this->reached(Branch::entries_relocated); }
    void mark_published_ok() { this->reached(Branch::published_ok); }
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

template<class State, class Reference, class ResizeChild, class KeyChild, class DecryptChild, class Dispatch>
bool bridge(State &s, Reference reference, ResizeChild resize_child, KeyChild key_child, DecryptChild decrypt_child, Dispatch dispatch) {
    std::uint32_t *cursor{};
    if (!admitted_with_gp_site(s, cursor)) return false;
    native_object_tick_detail::execute(s, cursor, verify_mode(), coverage(), summary().calls, summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, ResizeChild, KeyChild, DecryptChild, Dispatch>(v, c, t, resize_child, key_child, decrypt_child, dispatch);
        });
    summary().hit = coverage().load();
    return true;
}

} // namespace halo2::native_sound_dsp_image_load_effects_detail
