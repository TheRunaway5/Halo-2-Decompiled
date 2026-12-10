#pragma once
// Boundary adapter for sound DSP image decrypt buffer (38DFFF).
#include "audio/dsp/native_tu15_sound_dsp_image_decrypt_buffer_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <atomic>
#include <bit>
#include <cstdint>

namespace halo2::native_sound_dsp_image_decrypt_buffer_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_sound_dsp_image_decrypt_buffer;
using Access = logic::Access;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_DSP_IMAGE_DECRYPT_BUFFER"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_DSP_IMAGE_DECRYPT_BUFFER"); return v; }

enum Branch : unsigned {
    hdr_with_iv_out,
    hdr_null_iv_out,
    nohdr_null_iv_error,
    nohdr_iv_loaded,
    bytes_decrypted,
    zero_length,
    branch_count,
};

inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound DSP image decrypt buffer"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x38e012u, 0x38e017u, 0x38e025u, 0x38e028u, 0x38e02eu, 0x38e034u, 0x38e03bu, 0x38e03eu,
    0x38e040u, 0x38e043u, 0x38e048u, 0x38e054u, 0x38e056u, 0x38e059u, 0x38e05cu, 0x38e061u,
    0x38e064u, 0x38e06cu, 0x38e071u, 0x38e071u, 0x38e075u, 0x38e075u, 0x38e079u, 0x38e07eu,
    0x38e081u, 0x38e085u, 0x38e088u, 0x38e090u, 0x38e094u, 0x38e09du, 0x38e0a0u, 0x38e0afu,
    0x38e0b7u, 0x38e0bau, 0x38e0beu, 0x38e0c1u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::loop_dst_byte_write) + 1u);

template<class State, class KeyChild, class StepChild>
struct Adapter : Port<State> {
    KeyChild &key_child;
    StepChild &step_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, KeyChild &kc, StepChild &sc)
        : Port<State>(s, c, t, {}), key_child(kc), step_child(sc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, unsigned, std::uint32_t v) {
        auto &gp = this->gp;
        switch (a) {
        case Access::src_hdr_read: gp[Register::esi] = v; break;
        case Access::hdr_src_byte_read: set_low_byte(gp[Register::edx], v); break;
        case Access::iv_ptr_hdr_read:
        case Access::iv_ptr_nohdr_read:
        case Access::iv_in_hi_read:
        case Access::src_diff_read: gp[Register::eax] = v; break;
        case Access::iv_lo_copy_read:
        case Access::iv_hi_copy_read:
        case Access::iv_in_lo_read:
        case Access::loop_dst_read:
        case Access::loop_diff_read: gp[Register::ecx] = v; break;
        case Access::loop_key_byte_read: set_low_byte(gp[Register::ebx], v); break;
        case Access::loop_iv_byte_read: set_low_byte(gp[Register::eax], v); break;
        case Access::loop_src_byte_read: set_low_byte(gp[Register::ecx], v); break;
        default: break;
        }
    }

    std::uint32_t ebp_off(std::uint32_t off) const { return this->gp[Register::ebp] + off; }
    std::uint32_t current_ecx() const { return this->gp[Register::ecx]; }

    void prologue_and_init_key() {
        auto &gp = this->gp;
        this->push(0x38dfffu, gp[Register::ebp]);
        gp[Register::ebp] = gp[Register::esp];
        gp[Register::esp] = this->flags.minus(gp[Register::esp], logic::frame_bytes, 4);
        this->push(0x38e005u, gp[Register::esi]);
        this->push(0x38e006u, gp[Register::edi]);
        gp[Register::eax] = gp[Register::ebp] + 0xfffffff8u;
        this->push(0x38e00au, gp[Register::eax]);
        this->call(0x38e00bu, 0x38e010u, logic::init_key_target, key_child);
        gp[Register::edi] = this->flags.logic(gp[Register::edi] ^ gp[Register::edi], 4);
    }
    bool cmp_nonzero_edi(std::uint32_t v) {
        this->flags.minus(v, this->gp[Register::edi], 4);
        return !this->flags.zf;
    }
    std::uint32_t prep_hdr_xor(std::uint32_t src) {
        auto &gp = this->gp;
        gp[Register::eax] = gp[Register::ebp] + 0xfffffff8u;
        gp[Register::ecx] = this->flags.logic(gp[Register::ecx] ^ gp[Register::ecx], 4);
        gp[Register::esi] = this->flags.minus(src, gp[Register::eax], 4);
        return gp[Register::esi];
    }
    std::uint32_t set_eax_key_byte(std::uint32_t idx) {
        this->gp[Register::eax] = this->gp[Register::ebp] + 0xfffffff8u + idx;
        return this->gp[Register::eax];
    }
    std::uint32_t xor_dl_and_inc(std::uint32_t sb, std::uint32_t kb) {
        auto &gp = this->gp;
        set_low_byte(gp[Register::edx], this->flags.logic((sb & 0xffu) ^ (kb & 0xffu), 1));
        gp[Register::ecx] = this->flags.increment(gp[Register::ecx], 4, false);
        this->flags.minus(gp[Register::ecx], 8u, 4);
        return gp[Register::edx] & 0xffu;
    }
    bool hdr_loop_continue() const { return this->flags.cf; }
    void set_eax_neg1() { this->gp[Register::eax] = this->flags.logic(this->gp[Register::eax] | 0xffffffffu, 4); }
    void push_reseed_zeros() {
        this->push(0x38e05fu, this->gp[Register::edi]);
        this->push(0x38e060u, this->gp[Register::edi]);
    }
    void push_arg(std::uint32_t pc, std::uint32_t v) { this->push(pc, v); }
    void call_lfsr_reseed() { this->call(0x38e067u, 0x38e06cu, logic::lfsr_step_target, step_child); }
    std::uint32_t add_flags(std::uint32_t a, std::uint32_t b) { return this->flags.plus(a, b, 4); }
    std::uint32_t sub_flags(std::uint32_t a, std::uint32_t b) { return this->flags.minus(a, b, 4); }
    bool cmp_gt_edi(std::uint32_t v) {
        this->flags.minus(v, this->gp[Register::edi], 4);
        return !(this->flags.cf || this->flags.zf);
    }
    std::uint32_t sub_eax_push_ebx(std::uint32_t src, std::uint32_t dst) {
        auto &gp = this->gp;
        gp[Register::eax] = this->flags.minus(src, dst, 4);
        this->push(0x38e084u, gp[Register::ebx]);
        return gp[Register::eax];
    }
    std::uint32_t mask_edi_7() {
        this->gp[Register::eax] = this->flags.logic(this->gp[Register::edi] & 7u, 4);
        return this->gp[Register::eax];
    }
    std::uint32_t imul_al_bl(std::uint32_t ivb, std::uint32_t kb) {
        auto &gp = this->gp;
        const std::int32_t x = std::int32_t(std::bit_cast<std::int8_t>(std::uint8_t(ivb))) *
                               std::int32_t(std::bit_cast<std::int8_t>(std::uint8_t(kb)));
        gp[Register::eax] = (gp[Register::eax] & 0xffff0000u) | (std::uint32_t(x) & 0xffffu);
        this->flags.cf = this->flags.of = (x != std::int32_t(std::bit_cast<std::int8_t>(std::uint8_t(x))));
        return gp[Register::eax] & 0xffu;
    }
    std::uint32_t set_esi_dst_pos(std::uint32_t dst) {
        this->gp[Register::esi] = this->gp[Register::edi] + dst;
        return this->gp[Register::esi];
    }
    std::uint32_t sub_cl_al_and_push_step(std::uint32_t sb, std::uint32_t prod_lo) {
        auto &gp = this->gp;
        set_low_byte(gp[Register::ecx], this->flags.minus(sb & 0xffu, prod_lo & 0xffu, 1));
        this->push(0x38e0a5u, 1u);
        gp[Register::eax] = gp[Register::ebp] + 0xfu;
        this->push(0x38e0aau, gp[Register::eax]);
        this->push(0x38e0abu, 0u);
        this->push(0x38e0adu, 0u);
        return gp[Register::ecx] & 0xffu;
    }
    void call_lfsr_byte() { this->call(0x38e0b2u, 0x38e0b7u, logic::lfsr_step_target, step_child); }
    void xor_bl(std::uint32_t rb) {
        auto &gp = this->gp;
        set_low_byte(gp[Register::ebx], this->flags.logic((gp[Register::ebx] & 0xffu) ^ (rb & 0xffu), 1));
    }
    std::uint32_t xor_bl_and_inc_edi(std::uint32_t tb) {
        auto &gp = this->gp;
        set_low_byte(gp[Register::ebx], this->flags.logic((gp[Register::ebx] & 0xffu) ^ (tb & 0xffu), 1));
        gp[Register::edi] = this->flags.increment(gp[Register::edi], 4, false);
        return gp[Register::ebx] & 0xffu;
    }
    bool cmp_edi_lt(std::uint32_t total_len) {
        this->flags.minus(this->gp[Register::edi], total_len, 4);
        return this->flags.cf;
    }
    void pop_ebx() { this->gp[Register::ebx] = this->pop(0x38e0c5u); }
    void zero_eax() { this->gp[Register::eax] = this->flags.logic(this->gp[Register::eax] ^ this->gp[Register::eax], 4); }
    void epilogue_and_return() {
        auto &gp = this->gp;
        gp[Register::edi] = this->pop(0x38e0c8u);
        gp[Register::esi] = this->pop(0x38e0c9u);
        gp[Register::esp] = gp[Register::ebp];
        gp[Register::ebp] = this->pop(0x38e0cau);
        this->ret(0x38e0cbu, 20u);
        this->publish(0x38e0cbu);
    }
    void mark_hdr_with_iv_out() { this->reached(Branch::hdr_with_iv_out); }
    void mark_hdr_null_iv_out() { this->reached(Branch::hdr_null_iv_out); }
    void mark_nohdr_null_iv_error() { this->reached(Branch::nohdr_null_iv_error); }
    void mark_nohdr_iv_loaded() { this->reached(Branch::nohdr_iv_loaded); }
    void mark_bytes_decrypted() { this->reached(Branch::bytes_decrypted); }
    void mark_zero_length() { this->reached(Branch::zero_length); }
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

template<class State, class Reference, class KeyChild, class StepChild>
bool bridge(State &s, Reference reference, KeyChild key_child, StepChild step_child) {
    return run_owner(s, 0x38dfffu, 0x38e0cbu, reference_mode(), verify_mode(), coverage(), summary(), reference,
                     [&](State &v, std::uint32_t *c, Trace<State> *t) {
                         return Adapter<State, KeyChild, StepChild>(v, c, t, key_child, step_child);
                     });
}

} // namespace halo2::native_sound_dsp_image_decrypt_buffer_detail
