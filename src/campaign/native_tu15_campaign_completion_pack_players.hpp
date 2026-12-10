#pragma once
// Boundary adapter for campaign completion player roster packer, 154F80
// (native_tu15_campaign_completion_pack_players_systems.hpp).
// ABI: eax=dest_options -> void, RET 0.
// HALO2_REFERENCE_CAMPAIGN_COMPLETION_PACK_PLAYERS=1 restores translated body.
// HALO2_VERIFY_CAMPAIGN_COMPLETION_PACK_PLAYERS=1 verifies against reference.
#include "campaign/native_tu15_campaign_completion_pack_players_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_campaign_completion_pack_players_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_campaign_completion_pack_players;
using Access = logic::campaign_completion_pack_players::Access;
using Outcome = logic::campaign_completion_pack_players::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CAMPAIGN_COMPLETION_PACK_PLAYERS"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CAMPAIGN_COMPLETION_PACK_PLAYERS"); return v; }
enum Branch : unsigned { packed_none, packed_some, packed_capped_at_16, branch_count };
static_assert(unsigned(Outcome::packed_capped_at_16) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Campaign completion pack players"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x154f81u, 0x154f87u, 0x154f8bu, 0x154fa2u, 0x154fa2u, 0x154fa4u, 0x154faau,
    0x154fb6u, 0x154fbeu, 0x154fc0u, 0x154fcau, 0x154fd7u, 0x154fdfu,
    0x154fedu, 0x154ff2u, 0x154ff9u, 0x155011u,
    0x155026u, 0x15502cu, 0x15502fu, 0x15503bu, 0x155042u,
    0x155048u, 0x15504bu, 0x155051u, 0x15505eu,
    0x155064u, 0x155069u, 0x15506bu, 0x15506eu, 0x155071u, 0x155074u,
    0x15507au, 0x15507fu, 0x155081u, 0x155085u,
    0x155089u, 0x15508du, 0x155091u, 0x155094u,
    0x1550a2u, 0x1550a2u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::profile_copy_write) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp() const { return this->gp[Register::esp]; }
    bool df_set() const { return (this->s.other_flags & 0x400u) != 0u; }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::globals_ptr_read: this->gp[edx] = v; break;
        case Access::header_dword_read: this->gp[ecx] = v; break;
        case Access::header_byte_read: this->gp[ecx] = (this->gp[ecx] & ~0xffu) | (v & 0xffu); break;
        case Access::tail4_read: this->gp[esi] = v; break;
        case Access::tail2_read: this->gp[edx] = (this->gp[edx] & ~0xffffu) | (v & 0xffffu); break;
        case Access::table_ptr_scan_read: this->gp[eax] = v; break;
        case Access::table_count_read: this->gp[esi] = v; break;
        case Access::table_bitmap_ptr_read: this->gp[eax] = v; break;
        case Access::table_ptr_entry_read: this->gp[ecx] = v; break;
        case Access::table_stride_read: this->gp[eax] = v; break;
        case Access::table_data_ptr_read: this->gp[esi] = v; break;
        case Access::packed_count_inc_read: this->gp[esi] = v; break;
        case Access::src_flags_read: this->gp[edx] = (this->gp[edx] & ~0xffu) | (v & 0xffu); break;
        case Access::src_vec0_read:
        case Access::src_vec1_read:
        case Access::src_sub4_read: this->gp[edi] = v; break;
        case Access::src_vec2_read:
        case Access::src_u32_read: this->gp[edx] = v; break;
        case Access::src_sub2_read:
        case Access::src_u16_read: this->gp[edx] = (this->gp[edx] & ~0xffffu) | (v & 0xffffu); break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t prolog_and_dest() {
        this->push(0x154f80u, this->gp[ecx]);
        return this->gp[eax];
    }
    void save_ebx() { this->push(0x154f8au, this->gp[ebx]); }
    void prepare_header_copy(std::uint32_t globals, std::uint32_t dest_opt, std::uint32_t &src, std::uint32_t &dst) {
        this->push(0x154f91u, this->gp[ebp]);
        this->push(0x154f92u, this->gp[esi]);
        this->push(0x154f93u, this->gp[edi]);
        this->gp[esi] = globals + 0x30u;
        this->gp[edi] = dest_opt + 0x26cu;
        this->gp[ecx] = 0x18u;
        src = this->gp[esi];
        dst = this->gp[edi];
    }
    void step_movsd(std::uint32_t &src, std::uint32_t &dst, std::uint32_t step4) {
        this->gp[esi] = src + step4;
        this->gp[edi] = dst + step4;
        --this->gp[ecx];
        src = this->gp[esi];
        dst = this->gp[edi];
    }
    std::uint32_t add_globals_91(std::uint32_t globals) {
        this->gp[edx] = this->flags.plus(globals, 0x91u, 4);
        return this->gp[edx];
    }
    std::uint32_t set_dst_tail(std::uint32_t dest_opt) {
        this->gp[ecx] = dest_opt + 0x2cdu;
        return this->gp[ecx];
    }
    std::uint32_t set_area_base(std::uint32_t dest_opt) {
        this->gp[esi] = dest_opt + 0x2d4u;
        return this->gp[esi];
    }
    void prepare_area_zero(std::uint32_t area_base, std::uint32_t &dst) {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->gp[ecx] = 0x390u;
        this->gp[edi] = area_base;
        dst = this->gp[edi];
    }
    void step_stosd(std::uint32_t &dst, std::uint32_t step4) {
        this->gp[edi] = dst + step4;
        --this->gp[ecx];
        dst = this->gp[edi];
    }
    void init_loop_state(std::uint32_t area_base) {
        this->gp[ebp] = this->flags.logic(this->gp[ebp] | 0xffffffffu, 4);
        this->gp[ebx] = area_base;
    }
    std::uint32_t next_candidate_index() {
        this->gp[edx] = this->gp[ebp] + 1u;
        return this->gp[edx];
    }
    bool check_nonnegative(std::uint32_t idx) {
        this->flags.logic(idx & idx, 4);
        return this->flags.sf == this->flags.of;
    }
    bool check_below_count(std::uint32_t idx, std::uint32_t cnt) {
        this->flags.minus(idx, cnt, 4);
        return this->flags.sf != this->flags.of;
    }
    std::uint32_t prepare_bit_test(std::uint32_t idx) {
        this->gp[ecx] = this->flags.logic(idx & 0x1fu, 4);
        this->gp[edi] = this->flags.shift(1u, std::uint8_t(this->gp[ecx]), 4);
        this->gp[ecx] = this->flags.right(idx, 5u, 4, true);
        return this->gp[ecx] * 4u;
    }
    bool bit_is_set(std::uint32_t bits) {
        this->flags.logic(bits & this->gp[edi], 4);
        return !this->flags.zf;
    }
    bool increment_scan_index(std::uint32_t &idx, std::uint32_t cnt) {
        this->gp[edx] = this->flags.increment(this->gp[edx], 4, false);
        idx = this->gp[edx];
        this->flags.minus(idx, cnt, 4);
        return this->flags.sf != this->flags.of;
    }
    bool check_valid_index(std::uint32_t idx) {
        this->flags.minus(idx, 0xffffffffu, 4);
        return !this->flags.zf;
    }
    std::uint32_t compute_entry_ptr(std::uint32_t stride, std::uint32_t idx, std::uint32_t data_base) {
        this->gp[eax] = this->flags.product(stride, idx);
        this->gp[eax] = this->flags.plus(this->gp[eax], data_base, 4);
        this->gp[ebp] = idx;
        return this->flags.zf ? 0u : this->gp[eax];
    }
    bool check_under_16(std::uint32_t packed) {
        this->flags.minus(packed, 0x10u, 4);
        return this->flags.cf;
    }
    std::uint32_t set_rec_ptr() {
        this->gp[ecx] = this->gp[ebx];
        return this->gp[ecx];
    }
    std::uint32_t shift_and_inc_packed(std::uint8_t flags_b, std::uint32_t cur_packed) {
        const std::uint32_t shifted = this->flags.right(flags_b, 1u, 1, false);
        this->gp[edx] = (this->gp[edx] & ~0xffu) | (shifted & 0xffu);
        this->gp[esi] = this->flags.increment(cur_packed, 4, false);
        return this->gp[esi];
    }
    std::uint8_t advance_cursor_and_mask_bit() {
        this->gp[ebx] = this->flags.plus(this->gp[ebx], 0xe4u, 4);
        const std::uint32_t bit = this->flags.logic((this->gp[edx] & 0xffu) & 1u, 1);
        this->gp[edx] = (this->gp[edx] & ~0xffu) | (bit & 0xffu);
        return std::uint8_t(bit);
    }
    std::uint32_t lea_src(std::uint32_t base, std::uint32_t off) {
        this->gp[edx] = base + off;
        return this->gp[edx];
    }
    std::uint32_t lea_dst(std::uint32_t base, std::uint32_t off) {
        this->gp[esi] = base + off;
        return this->gp[esi];
    }
    void prepare_profile_copy(std::uint32_t entry_ptr, std::uint32_t rec, std::uint32_t &src, std::uint32_t &dst) {
        this->gp[edi] = rec + 0x1cu;
        this->gp[esi] = entry_ptr + 0x44u;
        this->gp[ecx] = 0x24u;
        src = this->gp[esi];
        dst = this->gp[edi];
    }
    void finish() {
        this->gp[edi] = this->pop(0x15501bu);
        this->gp[esi] = this->pop(0x15501cu);
        this->gp[ebp] = this->pop(0x15501du);
        this->gp[ebx] = this->pop(0x15501eu);
        this->gp[ecx] = this->pop(0x15501fu);
        this->ret(0x155020u, 0u);
        this->publish(0x155020u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::campaign_completion_pack_players::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x154f80u, 0x155020u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State>(v, c, t);
        });
}
} // namespace halo2::native_campaign_completion_pack_players_detail
