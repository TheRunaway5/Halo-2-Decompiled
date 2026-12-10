#pragma once
// Native TU1.5 sound frontend hardware voice retirement (38AFC1).
// Pure logic: detaches a hardware voice and its sub-voices from the active
// MMIO hardware voice linked list (0xFE800000 + 0x390A7C/80/84 table), resets
// sub-voice hardware next-pointers in [0x391390], unlinks voice+0x4C via
// 383D40, clears active list index (+0x65 = 0xFF), and either clears bit 15
// of voice+0x12 via 38C5CA or marks completion on voice->cb_ctx+0x3F and
// optionally enqueues DPC via [0x41B7C4].
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_frontend_voice_retire {

inline constexpr std::uint32_t mmio_base_addr = 0xfe800000u;
inline constexpr std::uint32_t list_head_reg_table_global = 0x390a7cu;
inline constexpr std::uint32_t list_cur_reg_table_global = 0x390a80u;
inline constexpr std::uint32_t list_tail_reg_table_global = 0x390a84u;
inline constexpr std::uint32_t hw_voice_table_global = 0x391390u;
inline constexpr std::uint32_t dpc_queue_fn_ptr_global = 0x41b7c4u;
inline constexpr std::uint32_t invalid_hw_id = 0xffffu;
inline constexpr std::uint32_t hw_voice_stride_shift = 7u;
inline constexpr std::uint32_t hw_voice_link_offset = 0x7cu;
inline constexpr std::uint32_t hw_voice_upper_mask = 0xffff0000u;
inline constexpr std::uint32_t voice_link_back_delta = 0xffffffb4u; // -0x4C
inline constexpr std::uint16_t deferred_stop_flag_mask = 0x8000u;
inline constexpr std::uint16_t clear_deferred_stop_mask = 0x7fffu;
inline constexpr std::uint8_t inactive_list_sentinel = 0xffu;
inline constexpr std::uint32_t dpc_irq_flag_bit = 0x40u;
inline constexpr std::uint32_t frame_bytes = 0x1cu;
inline constexpr std::uint32_t ret_pop_bytes = 4u;

struct FrontendVoice {
    std::uint8_t reserved0[0x8];
    std::uint32_t ctx_ptr;
    std::uint16_t subvoice_ids[4]; // +0xC (also +0xA + cnt*2 for tail)
    std::uint8_t reserved1[0x38];
    std::uint32_t list_next;       // +0x4C
    std::uint32_t list_prev;       // +0x50
    std::uint32_t dpc_node_next;   // +0x54
    std::uint32_t dpc_node_prev;   // +0x58
    std::uint8_t reserved2[0x8];
    std::uint8_t subvoice_count;   // +0x64
    std::uint8_t list_index;       // +0x65
    std::uint8_t reserved3[0x2];
    std::uint32_t cb_ctx_ptr;      // +0x68
};
static_assert(offsetof(FrontendVoice, ctx_ptr) == 0x8u);
static_assert(offsetof(FrontendVoice, subvoice_ids) == 0xcu);
static_assert(offsetof(FrontendVoice, list_next) == 0x4cu);
static_assert(offsetof(FrontendVoice, list_prev) == 0x50u);
static_assert(offsetof(FrontendVoice, dpc_node_next) == 0x54u);
static_assert(offsetof(FrontendVoice, dpc_node_prev) == 0x58u);
static_assert(offsetof(FrontendVoice, subvoice_count) == 0x64u);
static_assert(offsetof(FrontendVoice, list_index) == 0x65u);
static_assert(offsetof(FrontendVoice, cb_ctx_ptr) == 0x68u);

struct FrontendCtx {
    std::uint8_t reserved0[0x488];
    std::uint32_t list_heads[6]; // +0x488 (8 bytes per list: next/prev)
    std::uint32_t dpc_list_head; // +0x4A0
    std::uint32_t dpc_list_tail; // +0x4A4
    std::uint8_t reserved1[0x10];
    std::uint32_t pending_irqs;  // +0x4B8
    std::uint8_t reserved2[0xc];
    std::uint32_t dpc_object;    // +0x4C8
};
static_assert(offsetof(FrontendCtx, list_heads) == 0x488u);
static_assert(offsetof(FrontendCtx, dpc_list_head) == 0x4a0u);
static_assert(offsetof(FrontendCtx, dpc_list_tail) == 0x4a4u);
static_assert(offsetof(FrontendCtx, pending_irqs) == 0x4b8u);
static_assert(offsetof(FrontendCtx, dpc_object) == 0x4c8u);

namespace sound_frontend_voice_retire {

enum class Access : unsigned {
    list_index_init_read,
    head_reg_off_read,
    mmio_head_val_read,
    local_head_val_write,
    cur_reg_off_read,
    tail_reg_off_read,
    mmio_cur_val_read,
    mmio_tail_val_read,
    local_tail_val_write,
    voice_ctx_init_read,
    voice_list_prev_read,
    local_cur_val_write,
    prev_subcnt_read,
    prev_tail_id_read,
    voice_list_next_read,
    local_next_voice_write,
    next_first_id_read,
    hw_table_prev_read,
    hw_prev_link_read,
    hw_prev_link_write,
    local_head_update_write,
    mmio_head_update_write,
    voice_subcnt_loop_check_read,
    local_iter_init_write,
    local_hit_cur_init_write,
    local_hit_tail_init_write,
    subvoice_id_cmp_read,
    local_cur_cmp_read,
    local_hit_cur_set_write,
    local_tail_cmp_read,
    local_hit_tail_set_write,
    subvoice_id_self_read,
    hw_table_self_read,
    hw_self_link_read,
    hw_self_link_write,
    voice_subcnt_loop_cmp_read,
    local_iter_cmp_read,
    local_hit_cur_check_read,
    local_next_voice_cur_read,
    hw_table_cur_read,
    hw_cur_link_read,
    local_head_cur_reload_read,
    list_index_cur_write_read,
    cur_reg_off_write_read,
    mmio_cur_val_write,
    local_hit_tail_check_read,
    local_next_voice_tail_read,
    local_head_tail_reload_read,
    list_index_tail_write_read,
    tail_reg_off_write_read,
    mmio_tail_val_write,
    voice_flags12_read,
    voice_list_index_clear_write,
    voice_cb_ctx_read,
    arg_queue_dpc_read,
    cb_ctx_done_write,
    voice_ctx_dpc_read,
    dpc_node_next_write,
    dpc_list_tail_read,
    dpc_node_prev_write,
    dpc_tail_next_write,
    dpc_node_next_reload_read,
    dpc_head_prev_write,
    voice_ctx_irq_read,
    voice_ctx_dpc_obj_read,
    dpc_fn_ptr_read,
};

enum class Outcome : unsigned {
    deferred_stop_cleared,
    completed_no_dpc,
    completed_queued_dpc,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint32_t voice = frame.prologue(frame_bytes);
    const std::uint8_t lidx = memory.load8(list_index_init_read, voice + offsetof(FrontendVoice, list_index));
    const std::uint32_t tbl_off = frame.compute_list_tbl_off(lidx);
    const std::uint32_t head_reg = memory.load32(head_reg_off_read, list_head_reg_table_global + tbl_off);
    frame.push_edi();
    const std::uint32_t head_val = memory.load32(mmio_head_val_read, mmio_base_addr + head_reg);
    memory.store32(local_head_val_write, frame.ebp_off(-0x4), head_val);
    const std::uint32_t cur_reg = memory.load32(cur_reg_off_read, list_cur_reg_table_global + tbl_off);
    const std::uint32_t tail_reg = memory.load32(tail_reg_off_read, list_tail_reg_table_global + tbl_off);
    const std::uint32_t cur_val = memory.load32(mmio_cur_val_read, mmio_base_addr + cur_reg);
    const std::uint32_t tail_val = memory.load32(mmio_tail_val_read, mmio_base_addr + tail_reg);
    memory.store32(local_tail_val_write, frame.ebp_off(-0x1c), tail_val);
    const std::uint32_t ctx = memory.load32(voice_ctx_init_read, voice + offsetof(FrontendVoice, ctx_ptr));
    const std::uint32_t list_sentinel = frame.compute_list_sentinel(ctx, offsetof(FrontendCtx, list_heads));
    const std::uint32_t prev_node = memory.load32(voice_list_prev_read, voice + offsetof(FrontendVoice, list_prev));
    const bool prev_is_sentinel = frame.cmp_prev_sentinel(list_sentinel, prev_node);
    memory.store32(local_cur_val_write, frame.ebp_off(-0x18), cur_val);

    std::uint32_t prev_voice = 0u;
    std::uint32_t prev_tail_id = invalid_hw_id;
    if (prev_is_sentinel) {
        frame.set_prev_sentinel_regs(invalid_hw_id);
    } else {
        prev_voice = frame.set_prev_voice(prev_node + voice_link_back_delta);
        const std::uint8_t psc = memory.load8(prev_subcnt_read, prev_voice + offsetof(FrontendVoice, subvoice_count));
        const std::uint16_t ptid = memory.load16(prev_tail_id_read, prev_voice + 0xau + std::uint32_t(psc) * 2u);
        prev_tail_id = frame.set_prev_tail_id(ptid);
    }

    frame.push_ebx();
    const std::uint32_t next_node = memory.load32(voice_list_next_read, voice + offsetof(FrontendVoice, list_next));
    std::uint32_t next_first_id = invalid_hw_id;
    if (frame.cmp_next_sentinel(list_sentinel, next_node)) {
        frame.rmw_zero_next_voice_local();
        next_first_id = frame.set_ebx_invalid(invalid_hw_id);
    } else {
        const std::uint32_t next_voice = frame.add_next_voice_delta(next_node, voice_link_back_delta);
        memory.store32(local_next_voice_write, frame.ebp_off(-0xc), next_voice);
        const std::uint16_t nfid = memory.load16(next_first_id_read, next_voice + offsetof(FrontendVoice, subvoice_ids));
        next_first_id = frame.set_ebx_next_id(nfid);
    }

    if (frame.is_prev_voice_nonzero()) {
        const std::uint32_t hwtbl = memory.load32(hw_table_prev_read, hw_voice_table_global);
        const std::uint32_t link_addr = frame.compute_hw_link_addr_eax(prev_tail_id, hwtbl, hw_voice_stride_shift, hw_voice_link_offset);
        const std::uint32_t cur_word = memory.load32(hw_prev_link_read, link_addr);
        const std::uint32_t new_word = frame.patch_hw_link_ebx(cur_word, hw_voice_upper_mask);
        memory.store32(hw_prev_link_write, link_addr, new_word);
    } else {
        memory.store32(local_head_update_write, frame.ebp_off(-0x4), next_first_id);
        memory.store32(mmio_head_update_write, mmio_base_addr + head_reg, next_first_id);
    }

    frame.zero_eax();
    const std::uint8_t sc_init = memory.load8(voice_subcnt_loop_check_read, voice + offsetof(FrontendVoice, subvoice_count));
    const bool has_subvoices = frame.cmp_subcnt_gt_zero(sc_init);
    memory.store32(local_iter_init_write, frame.ebp_off(-0x8), 0u);
    memory.store32(local_hit_cur_init_write, frame.ebp_off(-0x10), 0u);
    memory.store32(local_hit_tail_init_write, frame.ebp_off(-0x14), 0u);

    if (has_subvoices) {
        frame.init_subvoice_ptr(voice + offsetof(FrontendVoice, subvoice_ids));
        do {
            const std::uint16_t sv_id = memory.load16(subvoice_id_cmp_read, frame.edx_val());
            const std::uint32_t cur_local = memory.load32(local_cur_cmp_read, frame.ebp_off(-0x18));
            if (frame.cmp_local_eq_subvoice(cur_local, sv_id)) {
                memory.store32(local_hit_cur_set_write, frame.ebp_off(-0x10), 1u);
            }
            const std::uint32_t tail_local = memory.load32(local_tail_cmp_read, frame.ebp_off(-0x1c));
            if (frame.cmp_local_eq_eax(tail_local)) {
                memory.store32(local_hit_tail_set_write, frame.ebp_off(-0x14), 1u);
            }
            const std::uint16_t sv_id2 = memory.load16(subvoice_id_self_read, frame.edx_val());
            const std::uint32_t hwtbl2 = memory.load32(hw_table_self_read, hw_voice_table_global);
            const std::uint32_t self_link_addr = frame.compute_hw_self_link(sv_id2, hwtbl2, hw_voice_stride_shift, hw_voice_link_offset);
            const std::uint32_t self_word = memory.load32(hw_self_link_read, self_link_addr);
            const std::uint32_t patched_self = frame.patch_hw_link_edi(self_word, hw_voice_upper_mask);
            frame.rmw_inc_iter_local();
            memory.store32(hw_self_link_write, self_link_addr, patched_self);
            const std::uint8_t sc_lim = memory.load8(voice_subcnt_loop_cmp_read, voice + offsetof(FrontendVoice, subvoice_count));
            frame.advance_subvoice_ptr(sc_lim);
            const std::uint32_t iter_v = memory.load32(local_iter_cmp_read, frame.ebp_off(-0x8));
            if (!frame.more_subvoices(iter_v)) break;
        } while (true);

        frame.zero_eax();
        const std::uint32_t hit_cur = memory.load32(local_hit_cur_check_read, frame.ebp_off(-0x10));
        if (frame.cmp_nonzero_eax(hit_cur)) {
            const std::uint32_t nv_cur = memory.load32(local_next_voice_cur_read, frame.ebp_off(-0xc));
            bool reload_head = false;
            if (!frame.cmp_nonzero_eax(nv_cur)) {
                frame.set_ecx_invalid(invalid_hw_id);
                reload_head = true;
            } else {
                const std::uint32_t hwtbl3 = memory.load32(hw_table_cur_read, hw_voice_table_global);
                const std::uint32_t link_addr3 = frame.prep_cur_next_link(hwtbl3, hw_voice_stride_shift, hw_voice_link_offset);
                const std::uint32_t lw3 = memory.load32(hw_cur_link_read, link_addr3);
                reload_head = frame.extract_next_id_is_invalid(lw3, invalid_hw_id);
            }
            if (reload_head) {
                const std::uint32_t h_rel = memory.load32(local_head_cur_reload_read, frame.ebp_off(-0x4));
                frame.set_ebx_val(h_rel);
            }
            const std::uint8_t lidx2 = memory.load8(list_index_cur_write_read, voice + offsetof(FrontendVoice, list_index));
            const std::uint32_t cur_reg2 = memory.load32(cur_reg_off_write_read, list_cur_reg_table_global + frame.triple_eax(lidx2) * 4u);
            memory.store32(mmio_cur_val_write, mmio_base_addr + cur_reg2, frame.ecx_val());
            const std::uint8_t lidx3 = memory.load8(list_index_tail_write_read, voice + offsetof(FrontendVoice, list_index));
            const std::uint32_t tail_reg2 = memory.load32(tail_reg_off_write_read, list_tail_reg_table_global + frame.triple_eax(lidx3) * 4u);
            memory.store32(mmio_tail_val_write, mmio_base_addr + tail_reg2, frame.ebx_val());
        } else {
            const std::uint32_t hit_tail = memory.load32(local_hit_tail_check_read, frame.ebp_off(-0x14));
            if (frame.cmp_nonzero_eax(hit_tail)) {
                const std::uint32_t nv_tail = memory.load32(local_next_voice_tail_read, frame.ebp_off(-0xc));
                if (frame.is_zero_dword(nv_tail)) {
                    const std::uint32_t h_rel2 = memory.load32(local_head_tail_reload_read, frame.ebp_off(-0x4));
                    frame.set_ebx_val(h_rel2);
                }
                const std::uint8_t lidx3 = memory.load8(list_index_tail_write_read, voice + offsetof(FrontendVoice, list_index));
                const std::uint32_t tail_reg2 = memory.load32(tail_reg_off_write_read, list_tail_reg_table_global + frame.triple_eax(lidx3) * 4u);
                memory.store32(mmio_tail_val_write, mmio_base_addr + tail_reg2, frame.ebx_val());
            }
        }
    }

    frame.call_dlist_unlink(voice + offsetof(FrontendVoice, list_next));
    const std::uint32_t flags12_addr = frame.set_ecx_flags12(voice + 0x12u);
    const std::uint16_t flags12 = memory.load16(voice_flags12_read, flags12_addr);
    const bool deferred_stop = frame.test_deferred_stop(flags12, deferred_stop_flag_mask);
    memory.store8(voice_list_index_clear_write, voice + offsetof(FrontendVoice, list_index), inactive_list_sentinel);
    frame.pop_ebx();
    if (deferred_stop) {
        frame.call_clear_deferred_stop(clear_deferred_stop_mask);
        frame.finish(ret_pop_bytes);
        return Outcome::deferred_stop_cleared;
    }

    const std::uint32_t cb_ctx = memory.load32(voice_cb_ctx_read, voice + offsetof(FrontendVoice, cb_ctx_ptr));
    frame.zero_edx();
    const std::uint32_t queue_dpc = memory.load32(arg_queue_dpc_read, frame.ebp_off(8));
    const bool do_dpc = frame.cmp_queue_dpc_nonzero(queue_dpc);
    memory.store8(cb_ctx_done_write, cb_ctx + 0x3fu, 1u);
    if (!do_dpc) {
        frame.finish(ret_pop_bytes);
        return Outcome::completed_no_dpc;
    }

    const std::uint32_t ctx_dpc = memory.load32(voice_ctx_dpc_read, voice + offsetof(FrontendVoice, ctx_ptr));
    const auto [dpc_node, dpc_head] = frame.prep_dpc_append(voice + offsetof(FrontendVoice, dpc_node_next), ctx_dpc, offsetof(FrontendCtx, dpc_list_head));
    memory.store32(dpc_node_next_write, dpc_node, dpc_head);
    const std::uint32_t dpc_tail = memory.load32(dpc_list_tail_read, dpc_head + 4u);
    memory.store32(dpc_node_prev_write, dpc_node + 4u, dpc_tail);
    memory.store32(dpc_tail_next_write, dpc_tail, dpc_node);
    const std::uint32_t dpc_head2 = memory.load32(dpc_node_next_reload_read, dpc_node);
    memory.store32(dpc_head_prev_write, dpc_head2 + 4u, dpc_node);

    const std::uint32_t ctx_irq = memory.load32(voice_ctx_irq_read, voice + offsetof(FrontendVoice, ctx_ptr));
    frame.rmw_or_dpc_irq(ctx_irq + offsetof(FrontendCtx, pending_irqs), dpc_irq_flag_bit);
    const std::uint32_t ctx_obj = memory.load32(voice_ctx_dpc_obj_read, voice + offsetof(FrontendVoice, ctx_ptr));
    frame.push_dpc_queue_args(ctx_obj, offsetof(FrontendCtx, dpc_object));
    const std::uint32_t dpc_fn = memory.load32(dpc_fn_ptr_read, dpc_queue_fn_ptr_global);
    frame.call_dpc_queue(dpc_fn);
    frame.finish(ret_pop_bytes);
    return Outcome::completed_queued_dpc;
}

} // namespace sound_frontend_voice_retire
} // namespace halo2::native_sound_frontend_voice_retire
