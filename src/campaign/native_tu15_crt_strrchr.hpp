#pragma once
// Boundary adapter for CRT strrchr, 32C0A0
// (native_tu15_crt_strrchr_systems.hpp).
// ABI: cdecl(const char *str, int ch) -> eax pointer or 0, RET 0.
// HALO2_REFERENCE_CRT_STRRCHR=1 restores translated body.
// HALO2_VERIFY_CRT_STRRCHR=1 verifies against reference.
#include "campaign/native_tu15_crt_strrchr_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_crt_strrchr_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_crt_strrchr;
using Access = logic::crt_strrchr::Access;
using Outcome = logic::crt_strrchr::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CRT_STRRCHR"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CRT_STRRCHR"); return v; }
enum Branch : unsigned { char_found, char_not_found, branch_count };
static_assert(unsigned(Outcome::char_not_found) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"CRT strrchr"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x32c0a4u, 0x32c0acu, 0x32c0b6u, 0x32c0bau, 0x32c0bfu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::verify_match_byte_read) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t ebp() const { return this->gp[Register::ebp]; }
    bool df_set() const { return (this->s.other_flags & 0x400u) != 0u; }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::arg_str_read) this->gp[edi] = v;
        else if (a == Access::arg_char_read) this->gp[eax] = (this->gp[eax] & ~0xffu) | (v & 0xffu);
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void prolog() {
        this->push(0x32c0a0u, this->gp[Register::ebp]);
        this->gp[Register::ebp] = this->gp[esp];
        this->push(0x32c0a3u, this->gp[edi]);
    }
    void init_nul_scan() {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->gp[ecx] = this->flags.logic(this->gp[ecx] | 0xffffffffu, 4);
    }
    bool step_nul_scan(std::uint8_t b, std::uint32_t &cur, std::uint32_t step) {
        this->flags.minus(this->gp[eax] & 0xffu, b, 1);
        this->gp[edi] = cur + step;
        --this->gp[ecx];
        cur = this->gp[edi];
        return this->flags.zf || this->gp[ecx] == 0u;
    }
    std::uint32_t prepare_reverse_scan() {
        this->gp[ecx] = this->flags.plus(this->gp[ecx], 1u, 4);
        this->gp[ecx] = this->flags.minus(0u, this->gp[ecx], 4);
        this->gp[edi] = this->flags.minus(this->gp[edi], 1u, 4);
        return this->gp[edi];
    }
    void set_df() { this->s.other_flags |= 0x400u; }
    bool step_reverse_scan(std::uint8_t target, std::uint8_t b, std::uint32_t &cur) {
        this->flags.minus(target, b, 1);
        this->gp[edi] = cur + 0xffffffffu;
        --this->gp[ecx];
        cur = this->gp[edi];
        return this->flags.zf || this->gp[ecx] == 0u;
    }
    std::uint32_t advance_after_reverse() {
        this->gp[edi] = this->flags.plus(this->gp[edi], 1u, 4);
        return this->gp[edi];
    }
    bool check_match(std::uint8_t check_b, std::uint8_t target) {
        this->flags.minus(check_b, target, 1);
        return this->flags.zf;
    }
    void finish(bool found, std::uint32_t cur) {
        if (found) {
            this->gp[eax] = cur;
        } else {
            this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        }
        this->s.other_flags &= ~0x400u;
        this->gp[edi] = this->pop(0x32c0cau);
        this->gp[esp] = this->gp[Register::ebp];
        this->gp[Register::ebp] = this->pop(0x32c0cbu);
        this->ret(0x32c0ccu, 0u);
        this->publish(0x32c0ccu);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::crt_strrchr::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x32c0a0u, 0x32c0ccu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State>(v, c, t);
        });
}
} // namespace halo2::native_crt_strrchr_detail
