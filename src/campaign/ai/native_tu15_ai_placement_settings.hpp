#pragma once
// Boundary adapter for campaign AI placement settings resolver, 20B980
// (native_tu15_ai_placement_settings_systems.hpp).
// ABI: ECX = character_datum, ESI = out_flag_a, EDI = out_val,
// [ESP+4] = int16 kind, [ESP+8] = out_flag_b (RET 8); direct run_1ecc80;
// jump table 0x20BA30 via canonical_branch.
// HALO2_REFERENCE_AI_PLACEMENT_SETTINGS=1 restores the translated body.
// HALO2_VERIFY_AI_PLACEMENT_SETTINGS=1 records the native run and replays the
// unmodified translated body against it.
#include "campaign/ai/native_tu15_ai_placement_settings_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <stdexcept>

namespace halo2::native_ai_placement_settings_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ai_placement_settings;
using Access = logic::ai_placement_settings::Access;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_AI_PLACEMENT_SETTINGS"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_AI_PLACEMENT_SETTINGS"); return v; }
enum Branch : unsigned {
    no_settings,
    diff_campaign,
    diff_default,
    case0_positive,
    case0_nonpositive,
    case1_table_a,
    case2_table_c,
    case3_clear,
    case_default,
    skull_override_applied,
    skull_override_off,
    skull_non_campaign,
    branch_count
};
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"AI placement settings"}; return v; }

inline void set_low_word(std::uint32_t &reg, std::uint32_t v) {
    reg = (reg & 0xffff0000u) | (v & 0xffffu);
}

inline constexpr std::uint32_t sites[]{
    0x20b981u, 0x20b98eu, 0x20b994u, 0x20b99au, 0x20b9a8u,
    0x20b9b3u, 0x20b9c0u, 0x20b9cbu, 0x20b9ceu, 0x20b9d4u,
    0x20b9d7u, 0x20b9e0u, 0x20b9e3u, 0x20b9e7u, 0x20b9eeu,
    0x20b9f1u, 0x20b9f5u, 0x20b9fcu, 0x20b9ffu, 0x20ba03u,
    0x20ba07u, 0x20ba0au, 0x20ba0eu, 0x20ba13u, 0x20ba19u,
    0x20ba22u, 0x20ba25u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::skull_flag_b) + 1u);

template<class State, class BranchFn, class LookupFn> struct Adapter : Port<State> {
    BranchFn &branch_fn;
    LookupFn &lookup_fn;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, BranchFn &b, LookupFn &l)
        : Port<State>(s, c, t, {}), branch_fn(b), lookup_fn(l) {}

    std::uint32_t instruction(Access a, std::uint32_t) { return sites[unsigned(a)]; }

    void mark_no_settings() { this->reached(Branch::no_settings); }
    void mark_diff_campaign() { this->reached(Branch::diff_campaign); }
    void mark_diff_default() { this->reached(Branch::diff_default); }
    void mark_case0_positive() { this->reached(Branch::case0_positive); }
    void mark_case0_nonpositive() { this->reached(Branch::case0_nonpositive); }
    void mark_case1_table_a() { this->reached(Branch::case1_table_a); }
    void mark_case2_table_c() { this->reached(Branch::case2_table_c); }
    void mark_case3_clear() { this->reached(Branch::case3_clear); }
    void mark_case_default() { this->reached(Branch::case_default); }
    void mark_skull_override_applied() { this->reached(Branch::skull_override_applied); }
    void mark_skull_override_off() { this->reached(Branch::skull_override_off); }
    void mark_skull_non_campaign() { this->reached(Branch::skull_non_campaign); }

    void push_ebp() { this->push(0x20b980u, this->gp[ebp]); }
    std::uint32_t out_flag_b_arg_addr() const { return this->gp[esp] + 0xcu; }
    std::uint32_t kind_arg_addr() const { return this->gp[esp] + 0x8u; }

    std::uint32_t call_placement_lookup() {
        this->call(0x20b985u, 0x20b98au, logic::placement_lookup_target, lookup_fn);
        return this->gp[eax];
    }

    bool test_non_null(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !this->flags.zf;
    }

    bool is_campaign_mode(std::uint32_t mode) {
        this->flags.minus(mode, logic::campaign_game_mode, 4);
        return this->flags.zf != 0;
    }

    std::uint32_t set_default_difficulty() {
        this->gp[ecx] = logic::default_difficulty;
        return this->gp[ecx];
    }

    std::uint32_t dec_kind(std::uint32_t raw_kind) {
        this->gp[edx] = this->flags.increment(raw_kind, 4, true);
        return this->gp[edx];
    }

    bool cmp_le_jump_max(std::uint32_t sw_idx) {
        this->flags.minus(sw_idx, logic::jump_table_max_case, 4);
        return this->flags.cf || this->flags.zf;
    }

    std::uint32_t resolve_branch(std::uint32_t raw_target) {
        return branch_fn(raw_target, this->s.image);
    }

    [[noreturn]] void reject_branch() {
        throw std::runtime_error("Required original solver dispatch target unavailable");
    }

    void zero_xmm0() { this->s.xmm[0] = _mm_xor_ps(this->s.xmm[0], this->s.xmm[0]); }

    std::uint32_t widen_diff_to_ecx(std::uint32_t diff_reg) {
        this->gp[ecx] = logic::widen16(diff_reg);
        return this->gp[ecx];
    }

    std::uint32_t widen_diff_to_edx(std::uint32_t diff_reg) {
        this->gp[edx] = logic::widen16(diff_reg);
        return this->gp[edx];
    }

    bool is_positive_float(std::uint32_t bits) {
        this->s.xmm[1] = _mm_set_ss(std::bit_cast<float>(bits));
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[0], false);
        return !this->flags.cf && !this->flags.zf;
    }

    std::uint32_t xmm0_low_bits() const {
        return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[0]));
    }

    bool test_byte_nonzero(std::uint32_t b) {
        this->flags.logic((b & 0xffu) & (b & 0xffu), 1);
        return !this->flags.zf;
    }

    void epilogue() {
        this->gp[ebp] = this->pop(0x20ba29u);
        this->ret(0x20ba2au, 8u);
        this->publish(0x20ba2au);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        using enum Access;
        switch (a) {
        case out_flag_b_arg:
            gp[ebp] = v;
            break;
        case options_ptr_init:
            gp[ecx] = v;
            break;
        case options_difficulty:
            set_low_word(gp[ecx], v);
            break;
        case kind_arg:
            gp[edx] = logic::widen16(v);
            break;
        case case1_value_load:
        case options_ptr_skull:
            gp[eax] = v;
            break;
        case case2_value_load:
        case default_value_load:
            gp[edx] = v;
            break;
        case skull_override_byte:
            set_low_byte(gp[eax], v);
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        logic::ai_placement_settings::resolve(memory, *this, this->gp[esi], this->gp[edi]);
    }
};

template<class State, class Reference, class BranchFn, class LookupFn>
bool bridge(State &s, Reference reference, BranchFn branch_fn, LookupFn lookup_fn) {
    return run_owner(s, 0x20b980u, 0x20ba2au, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, BranchFn, LookupFn>(v, c, t, branch_fn, lookup_fn); });
}
} // namespace halo2::native_ai_placement_settings_detail
