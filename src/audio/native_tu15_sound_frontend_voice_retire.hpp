#pragma once
// Boundary adapter for sound frontend hardware voice retirement, 38AFC1
// (native_tu15_sound_frontend_voice_retire_systems.hpp).
// ABI: ECX = voice_ptr, [ESP+4] = queue_dpc_flag -> retires HW voice, RET 4.
// HALO2_REFERENCE_SOUND_FRONTEND_VOICE_RETIRE=1 restores the translated body.
// HALO2_VERIFY_SOUND_FRONTEND_VOICE_RETIRE=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_frontend_voice_retire_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <utility>

namespace halo2::native_sound_frontend_voice_retire_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_frontend_voice_retire;
using Access = logic::sound_frontend_voice_retire::Access;
using Outcome = logic::sound_frontend_voice_retire::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_FRONTEND_VOICE_RETIRE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_FRONTEND_VOICE_RETIRE"); return v; }
enum Branch : unsigned {
    deferred_stop_cleared,
    completed_no_dpc,
    completed_queued_dpc,
    branch_count,
};
static_assert(unsigned(Outcome::completed_queued_dpc) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound frontend voice retire"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x38afcau, 0x38afd4u, 0x38afdbu, 0x38afe1u, 0x38afe4u, 0x38afeau,
    0x38aff0u, 0x38aff6u, 0x38affcu, 0x38afffu, 0x38b009u, 0x38b00eu,
    0x38b01fu, 0x38b023u, 0x38b029u, 0x38b03eu, 0x38b041u,
    0x38b049u, 0x38b056u, 0x38b05fu, 0x38b063u, 0x38b066u,
    0x38b06eu, 0x38b071u, 0x38b074u, 0x38b077u,
    0x38b083u, 0x38b086u, 0x38b08bu, 0x38b092u, 0x38b097u,
    0x38b09eu, 0x38b0a1u, 0x38b0b0u, 0x38b0bcu, 0x38b0beu, 0x38b0c4u,
    0x38b0cbu, 0x38b0d0u, 0x38b0d5u, 0x38b0dfu, 0x38b0f5u, 0x38b0f8u, 0x38b0ffu, 0x38b106u,
    0x38b10eu, 0x38b113u, 0x38b119u, 0x38b11cu, 0x38b123u, 0x38b12au,
    0x38b13cu, 0x38b141u, 0x38b153u, 0x38b158u, 0x38b15bu,
    0x38b161u, 0x38b16du, 0x38b16fu, 0x38b172u, 0x38b175u, 0x38b177u, 0x38b179u,
    0x38b17cu, 0x38b186u, 0x38b191u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::dpc_fn_ptr_read) + 1u);

template<class State, class Route, class UnlinkNode, class MaskFlags> struct Adapter : Port<State> {
    Route &route;
    UnlinkNode &unlink_node;
    MaskFlags &mask_flags;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r, UnlinkNode &ul, MaskFlags &mf)
        : Port<State>(s, c, t, {}), route(r), unlink_node(ul), mask_flags(mf) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t ebp_off(std::int32_t d) const { return this->gp[ebp] + std::uint32_t(d); }
    std::uint32_t edx_val() const { return this->gp[edx]; }
    std::uint32_t ecx_val() const { return this->gp[ecx]; }
    std::uint32_t ebx_val() const { return this->gp[ebx]; }

    std::uint32_t prologue(std::uint32_t fbytes) {
        this->push(0x38afc1u, this->gp[ebp]);
        this->gp[ebp] = this->gp[esp];
        this->gp[esp] = this->flags.minus(this->gp[esp], fbytes, 4);
        this->push(0x38afc7u, this->gp[esi]);
        this->gp[esi] = this->gp[ecx];
        return this->gp[esi];
    }
    std::uint32_t compute_list_tbl_off(std::uint8_t lidx) {
        this->gp[ecx] = lidx;
        this->gp[eax] = this->gp[ecx] * 3u;
        this->gp[eax] = this->flags.shift(this->gp[eax], 2u, 4);
        return this->gp[eax];
    }
    void push_edi() { this->push(0x38afdau, this->gp[edi]); }
    std::uint32_t compute_list_sentinel(std::uint32_t ctx, std::uint32_t heads_off) {
        this->gp[ecx] = heads_off + ctx + this->gp[ecx] * 8u;
        return this->gp[ecx];
    }
    bool cmp_prev_sentinel(std::uint32_t sentinel, std::uint32_t prev_node) {
        this->flags.minus(sentinel, prev_node, 4);
        return this->flags.zf;
    }
    void set_prev_sentinel_regs(std::uint32_t inv) {
        this->gp[edi] = this->flags.logic(this->gp[edi] ^ this->gp[edi], 4);
        this->gp[eax] = inv;
    }
    std::uint32_t set_prev_voice(std::uint32_t pv) { this->gp[edi] = pv; return pv; }
    std::uint32_t set_prev_tail_id(std::uint16_t tid) { this->gp[eax] = tid; return tid; }
    void push_ebx() { this->push(0x38b028u, this->gp[ebx]); }
    bool cmp_next_sentinel(std::uint32_t sentinel, std::uint32_t next_node) {
        this->flags.minus(sentinel, next_node, 4);
        return this->flags.zf;
    }
    void rmw_zero_next_voice_local() {
        const std::uint32_t addr = this->gp[ebp] - 0xcu;
        this->at(0x38b030u);
        const std::uint32_t cur = this->read(0x38b030u, addr, 4);
        const std::uint32_t res = this->flags.logic(cur & 0u, 4);
        this->store(0x38b030u, addr, 4, res);
    }
    std::uint32_t set_ebx_invalid(std::uint32_t inv) { this->gp[ebx] = inv; return inv; }
    std::uint32_t add_next_voice_delta(std::uint32_t nn, std::uint32_t delta) {
        this->gp[ebx] = this->flags.plus(nn, delta, 4);
        return this->gp[ebx];
    }
    std::uint32_t set_ebx_next_id(std::uint16_t nid) { this->gp[ebx] = nid; return nid; }
    bool is_prev_voice_nonzero() {
        this->flags.logic(this->gp[edi] & this->gp[edi], 4);
        return !this->flags.zf;
    }
    std::uint32_t compute_hw_link_addr_eax(std::uint32_t id, std::uint32_t hwtbl, std::uint32_t sh, std::uint32_t loff) {
        this->gp[eax] = this->flags.shift(id, sh, 4);
        this->gp[ecx] = loff + this->gp[eax] + hwtbl;
        return this->gp[ecx];
    }
    std::uint32_t patch_hw_link_ebx(std::uint32_t cur, std::uint32_t umask) {
        this->gp[eax] = this->flags.logic(cur & umask, 4);
        this->gp[eax] = this->flags.logic(this->gp[eax] | this->gp[ebx], 4);
        return this->gp[eax];
    }
    void zero_eax() { this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4); }
    bool cmp_subcnt_gt_zero(std::uint8_t sc) {
        this->flags.minus(sc, std::uint8_t(this->gp[eax] & 0xffu), 1);
        return !this->flags.cf && !this->flags.zf;
    }
    void init_subvoice_ptr(std::uint32_t p) { this->gp[edx] = p; }
    bool cmp_local_eq_subvoice(std::uint32_t local_v, std::uint16_t sv) {
        this->gp[eax] = sv;
        this->flags.minus(local_v, this->gp[eax], 4);
        return this->flags.zf;
    }
    bool cmp_local_eq_eax(std::uint32_t local_v) {
        this->flags.minus(local_v, this->gp[eax], 4);
        return this->flags.zf;
    }
    std::uint32_t compute_hw_self_link(std::uint16_t sv, std::uint32_t hwtbl, std::uint32_t sh, std::uint32_t loff) {
        this->gp[edi] = sv;
        this->gp[eax] = this->flags.shift(this->gp[edi], sh, 4);
        this->gp[ecx] = loff + this->gp[eax] + hwtbl;
        return this->gp[ecx];
    }
    std::uint32_t patch_hw_link_edi(std::uint32_t cur, std::uint32_t umask) {
        this->gp[eax] = this->flags.logic(cur & umask, 4);
        this->gp[eax] = this->flags.logic(this->gp[eax] | this->gp[edi], 4);
        return this->gp[eax];
    }
    void rmw_inc_iter_local() {
        const std::uint32_t addr = this->gp[ebp] - 8u;
        this->at(0x38b0b9u);
        const std::uint32_t cur = this->read(0x38b0b9u, addr, 4);
        const std::uint32_t res = this->flags.increment(cur, 4, false);
        this->store(0x38b0b9u, addr, 4, res);
    }
    void advance_subvoice_ptr(std::uint8_t sc) {
        this->gp[eax] = sc;
        this->gp[edx] = this->flags.increment(this->gp[edx], 4, false);
        this->gp[edx] = this->flags.increment(this->gp[edx], 4, false);
    }
    bool more_subvoices(std::uint32_t iter_v) {
        this->flags.minus(iter_v, this->gp[eax], 4);
        return this->flags.cf;
    }
    bool cmp_nonzero_eax(std::uint32_t v) {
        this->flags.minus(v, this->gp[eax], 4);
        return !this->flags.zf;
    }
    void set_ecx_invalid(std::uint32_t inv) { this->gp[ecx] = inv; }
    std::uint32_t prep_cur_next_link(std::uint32_t hwtbl, std::uint32_t sh, std::uint32_t loff) {
        this->gp[ecx] = this->gp[ebx];
        this->gp[ebx] = this->flags.shift(this->gp[ebx], sh, 4);
        return loff + this->gp[ebx] + hwtbl;
    }
    bool extract_next_id_is_invalid(std::uint32_t lw, std::uint32_t inv) {
        this->gp[eax] = inv;
        this->gp[ebx] = this->flags.logic(lw & this->gp[eax], 4);
        this->flags.minus(this->gp[ebx], this->gp[eax], 4);
        return this->flags.zf;
    }
    void set_ebx_val(std::uint32_t v) { this->gp[ebx] = v; }
    std::uint32_t triple_eax(std::uint8_t lidx) {
        this->gp[eax] = std::uint32_t(lidx) * 3u;
        return this->gp[eax];
    }
    bool is_zero_dword(std::uint32_t v) {
        this->flags.minus(v, 0u, 4);
        return this->flags.zf;
    }
    void call_dlist_unlink(std::uint32_t node_addr) {
        this->gp[eax] = node_addr;
        this->push(0x38b133u, node_addr);
        this->call(0x38b134u, 0x38b139u, 0x383d40u, unlink_node);
    }
    std::uint32_t set_ecx_flags12(std::uint32_t addr) { this->gp[ecx] = addr; return addr; }
    bool test_deferred_stop(std::uint16_t fl, std::uint16_t mask) {
        this->flags.logic(fl & mask, 2);
        return !this->flags.zf;
    }
    void pop_ebx() { this->gp[ebx] = this->pop(0x38b145u); }
    void call_clear_deferred_stop(std::uint16_t mask) {
        this->gp[edx] = (this->gp[edx] & ~0xffffu) | mask;
        this->call(0x38b14cu, 0x38b151u, 0x38c5cau, mask_flags);
    }
    void zero_edx() { this->gp[edx] = this->flags.logic(this->gp[edx] ^ this->gp[edx], 4); }
    bool cmp_queue_dpc_nonzero(std::uint32_t flag_v) {
        this->flags.minus(flag_v, this->gp[edx], 4);
        return !this->flags.zf;
    }
    std::pair<std::uint32_t, std::uint32_t> prep_dpc_append(std::uint32_t node, std::uint32_t ctx, std::uint32_t head_off) {
        this->gp[eax] = node;
        this->gp[ecx] = this->flags.plus(ctx, head_off, 4);
        return {node, this->gp[ecx]};
    }
    void rmw_or_dpc_irq(std::uint32_t addr, std::uint32_t bit) {
        this->at(0x38b17fu);
        const std::uint32_t cur = this->read(0x38b17fu, addr, 4);
        const std::uint32_t res = this->flags.logic(cur | bit, 4);
        this->store(0x38b17fu, addr, 4, res);
    }
    void push_dpc_queue_args(std::uint32_t ctx, std::uint32_t obj_off) {
        this->push(0x38b189u, this->gp[edx]);
        this->push(0x38b18au, this->gp[edx]);
        this->gp[eax] = this->flags.plus(ctx, obj_off, 4);
        this->push(0x38b190u, this->gp[eax]);
    }
    void call_dpc_queue(std::uint32_t fn) {
        this->call_routed(route, 0x38b191u, 0x38b197u, fn);
    }
    void finish(std::uint32_t pop_bytes) {
        this->gp[edi] = this->pop(0x38b197u);
        this->gp[esi] = this->pop(0x38b198u);
        this->gp[esp] = this->gp[ebp];
        this->gp[ebp] = this->pop(0x38b199u);
        this->ret(0x38b19au, pop_bytes);
        this->publish(0x38b19au);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        switch (a) {
        case head_reg_off_read: this->gp[edx] = v; break;
        case mmio_head_val_read:
        case cur_reg_off_read:
        case mmio_cur_val_read: this->gp[edi] = v; break;
        case tail_reg_off_read:
        case mmio_tail_val_read:
        case voice_ctx_init_read:
        case voice_list_prev_read:
        case prev_subcnt_read:
        case hw_prev_link_read:
        case hw_self_link_read:
        case hw_table_cur_read:
        case cur_reg_off_write_read:
        case tail_reg_off_write_read:
        case voice_cb_ctx_read:
        case voice_ctx_irq_read:
        case voice_ctx_dpc_obj_read: this->gp[eax] = v; break;
        case voice_list_next_read:
        case hw_cur_link_read: this->gp[ebx] = v; break;
        case hw_table_prev_read:
        case hw_table_self_read:
        case voice_ctx_dpc_read:
        case dpc_list_tail_read:
        case dpc_node_next_reload_read: this->gp[ecx] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_frontend_voice_retire::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route, class UnlinkNode, class MaskFlags>
bool bridge(State &s, Reference reference, Route route, UnlinkNode unlink_node, MaskFlags mask_flags) {
    return run_owner(s, 0x38afc1u, 0x38b19au, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route, UnlinkNode, MaskFlags>(v, c, t, route, unlink_node, mask_flags);
        });
}
} // namespace halo2::native_sound_frontend_voice_retire_detail
