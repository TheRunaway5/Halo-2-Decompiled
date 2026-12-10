#pragma once
// Boundary adapter for CRT strncpy, 32A4E0
// (native_tu15_crt_strncpy_systems.hpp).
// ABI: cdecl (char *dst, const char *src, size_t count) -> EAX = dst (RET 0).
// HALO2_REFERENCE_CRT_STRNCPY=1 restores the translated body.
// HALO2_VERIFY_CRT_STRNCPY=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "platform/native_tu15_crt_strncpy_systems.hpp"

namespace halo2::native_crt_strncpy_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_crt_strncpy;
using Access = logic::crt_strncpy::Access;
using Outcome = logic::crt_strncpy::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CRT_STRNCPY"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CRT_STRNCPY"); return v; }
enum Branch : unsigned {
    zero_count,
    unaligned_exhausted,
    unaligned_nul_padded,
    dword_nul_byte0,
    dword_nul_byte1,
    dword_nul_byte2,
    dword_nul_byte3,
    dword_false_positive_done,
    tail_nul_padded,
    full_nonnull_copy,
    branch_count,
};
static_assert(unsigned(Outcome::full_nonnull_copy) == Branch::full_nonnull_copy);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"CRT strncpy"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x32a4e0u, 0x32a4f1u, 0x32a4fbu, 0x32a50cu, 0x32a511u,
    0x32a533u, 0x32a538u, 0x32a546u, 0x32a556u, 0x32a573u,
    0x32a57fu, 0x32a585u, 0x32a594u, 0x32a59du, 0x32a5c1u,
    0x32a5cbu, 0x32a5d5u, 0x32a5dbu, 0x32a5e9u, 0x32a5fcu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::ret_dst_pad_done_read) + 1u);

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[esp] + off; }

    void push_edi() { this->push(0x32a4e4u, this->gp[edi]); }

    bool test_zero32(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return this->flags.zf;
    }

    bool test_zero8(std::uint32_t v) {
        const std::uint32_t b = v & 0xffu;
        this->flags.logic(b & b, 1);
        return this->flags.zf;
    }

    void push_esi_ebx_copy_count(std::uint32_t cnt) {
        this->push(0x32a4edu, this->gp[esi]);
        this->push(0x32a4eeu, this->gp[ebx]);
        this->gp[ebx] = cnt;
    }

    bool test_aligned(std::uint32_t p) {
        this->flags.logic(p & logic::align_mask, 4);
        return this->flags.zf;
    }

    std::uint32_t shr2(std::uint32_t v) {
        this->gp[ecx] = this->flags.right(v, 2u, 4, false);
        return this->gp[ecx];
    }

    std::uint32_t inc_esi(std::uint32_t v) {
        this->gp[esi] = this->flags.plus(v, 1u, 4);
        return this->gp[esi];
    }

    std::uint32_t add_esi4(std::uint32_t v) {
        this->gp[esi] = this->flags.plus(v, 4u, 4);
        return this->gp[esi];
    }

    std::uint32_t inc_edi(std::uint32_t v) {
        this->gp[edi] = this->flags.plus(v, 1u, 4);
        return this->gp[edi];
    }

    std::uint32_t add_edi4(std::uint32_t v) {
        this->gp[edi] = this->flags.plus(v, 4u, 4);
        return this->gp[edi];
    }

    std::uint32_t dec_ecx(std::uint32_t v) {
        this->gp[ecx] = this->flags.minus(v, 1u, 4);
        return this->gp[ecx];
    }

    std::uint32_t dec_ebx(std::uint32_t v) {
        this->gp[ebx] = this->flags.minus(v, 1u, 4);
        return this->gp[ebx];
    }

    std::uint32_t copy_ebx_from_ecx(std::uint32_t v) {
        this->gp[ebx] = v;
        return v;
    }

    std::uint32_t mask_ebx3(std::uint32_t v) {
        this->gp[ebx] = this->flags.logic(v & logic::align_mask, 4);
        return this->gp[ebx];
    }

    void set_edx_magic() { this->gp[edx] = logic::nul_magic_add; }

    std::uint32_t eval_nul_magic(std::uint32_t word) {
        auto &gp = this->gp;
        gp[edx] = this->flags.plus(gp[edx], word, 4);
        gp[eax] = this->flags.logic(word ^ 0xffffffffu, 4);
        gp[eax] = this->flags.logic(gp[eax] ^ gp[edx], 4);
        return gp[eax];
    }

    bool test_nul_magic_clear(std::uint32_t v) {
        this->flags.logic(v & logic::nul_magic_mask, 4);
        return this->flags.zf;
    }

    bool test_byte0_zero(std::uint32_t v) {
        const std::uint32_t b = v & 0xffu;
        this->flags.logic(b & b, 1);
        return this->flags.zf;
    }

    bool test_byte1_zero(std::uint32_t v) {
        const std::uint32_t b = (v >> 8u) & 0xffu;
        this->flags.logic(b & b, 1);
        return this->flags.zf;
    }

    bool test_byte2_zero(std::uint32_t v) {
        this->flags.logic(v & 0xff0000u, 4);
        return this->flags.zf;
    }

    bool test_byte3_zero(std::uint32_t v) {
        this->flags.logic(v & 0xff000000u, 4);
        return this->flags.zf;
    }

    std::uint32_t zero_edx() {
        this->gp[edx] = this->flags.logic(this->gp[edx] ^ this->gp[edx], 4);
        return this->gp[edx];
    }

    std::uint32_t mask_edx(std::uint32_t v, std::uint32_t m) {
        this->gp[edx] = this->flags.logic(v & m, 4);
        return this->gp[edx];
    }

    void zero_eax() {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
    }

    void pop_ebx_esi_for_57f() {
        this->gp[ebx] = this->pop(0x32a57du);
        this->gp[esi] = this->pop(0x32a57eu);
    }

    void finish_54d() {
        this->gp[ebx] = this->pop(0x32a54au);
        this->gp[esi] = this->pop(0x32a54bu);
        this->gp[edi] = this->pop(0x32a54cu);
        this->ret(0x32a54du, 0u);
        this->publish(0x32a54du);
    }

    void finish_584() {
        this->gp[edi] = this->pop(0x32a583u);
        this->ret(0x32a584u, 0u);
        this->publish(0x32a584u);
    }

    void finish_603() {
        this->gp[ebx] = this->pop(0x32a600u);
        this->gp[esi] = this->pop(0x32a601u);
        this->gp[edi] = this->pop(0x32a602u);
        this->ret(0x32a603u, 0u);
        this->publish(0x32a603u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        using enum Access;
        switch (a) {
        case count_arg_read:
            gp[ecx] = v;
            break;
        case src_arg_read:
            gp[esi] = v;
            break;
        case dst_arg_read:
            gp[edi] = v;
            break;
        case head_byte_read:
        case tail_byte_read:
            set_low_byte(gp[eax], v);
            break;
        case ret_dst_nonnull_read:
        case ret_dst_zero_or_tailpad_read:
        case dword_scan_read:
        case ret_dst_pad_done_read:
            gp[eax] = v;
            break;
        case dword_reload_read:
            gp[edx] = v;
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::crt_strncpy::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x32a4e0u, 0x32a603u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_crt_strncpy_detail
