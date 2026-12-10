#pragma once
// Native TU1.5 sound codec AC97 interrupt service routine (38F24B).
// Reads AC97 Global Status MMIO (0xFEC00130 & 0x51). If active, polls up to 2
// channels against mask table 0x390BA0, checks each channel's AC97 SR word at
// 0xFEC00106 + offset_table[0x390B94 + hw_id*4] for BCIS (0x08), either invokes
// run_38f1f4 immediately (when codec->flags & 1) or increments pending count
// (+0x38/+0x3A) and queues the codec DPC (+0x1C via IAT 0x41B7C4), acks channel
// SR and Global Status (clearing bit 0), and returns the handled bitmask.
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_codec_isr {

inline constexpr std::uint32_t ac97_global_status_mmio = 0xfec00130u;
inline constexpr std::uint32_t ac97_channel_sr_base = 0xfec00106u;
inline constexpr std::uint32_t channel_mmio_offset_table = 0x390b94u;
inline constexpr std::uint32_t channel_irq_mask_table = 0x390ba0u;
inline constexpr std::uint32_t ke_insert_queue_dpc_iat_global = 0x41b7c4u;
inline constexpr std::uint32_t channel_complete_target = 0x38f1f4u;

inline constexpr std::uint32_t global_irq_mask = 0x51u;
inline constexpr std::uint32_t global_status_ack_mask = 0xfffffffeu;
inline constexpr std::uint32_t handled_flag_bit = 0x80000000u;
inline constexpr std::uint32_t channel_count = 2u;
inline constexpr std::uint32_t frame_local_bytes = 0x14u;
inline constexpr std::uint8_t sr_bcis_bit = 0x08u;
inline constexpr std::uint8_t immediate_mode_bit = 0x01u;
inline constexpr std::uint8_t dpc_channel_bits_mask = 0x03u;

struct CodecControllerLayout {
    std::uint32_t channels[2];     // +0x00..+0x07
    std::uint8_t mode_flags;       // +0x08
    std::byte pad_09[0x13u];
    std::byte dpc_object[0x1cu];   // +0x1C
    std::uint8_t pending_count_0;  // +0x38
    std::byte pad_39[1];
    std::uint8_t pending_count_1;  // +0x3A
};
static_assert(offsetof(CodecControllerLayout, channels) == 0x00u);
static_assert(offsetof(CodecControllerLayout, mode_flags) == 0x08u);
static_assert(offsetof(CodecControllerLayout, dpc_object) == 0x1cu);
static_assert(offsetof(CodecControllerLayout, pending_count_0) == 0x38u);
static_assert(offsetof(CodecControllerLayout, pending_count_1) == 0x3au);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct sound_codec_isr {
    enum class Access : unsigned {
        global_status_read,
        local_status_write,
        local_idx_clear_read,
        local_idx_clear_write,
        local_delta_init_write,
        local_delta_sub_read,
        local_delta_sub_write,
        local_result_init_write,
        local_delta_read,
        mask_table_entry_read,
        channel_ptr_read,
        hw_id_read,
        mmio_offset_read,
        channel_sr_read,
        local_sr_write,
        local_idx_shift_read,
        local_result_or_read,
        local_result_or_write,
        mode_flags_channel_read,
        pending_count_inc_read,
        pending_count_inc_write,
        local_status_reload_loop,
        ack_channel_ptr_read,
        ack_hw_id_read,
        ack_mmio_offset_read,
        ack_local_sr_read,
        ack_channel_sr_write,
        local_idx_inc_read,
        local_idx_inc_write,
        local_idx_cmp_read,
        mode_flags_dpc_read,
        local_result_dpc_read,
        ke_insert_dpc_iat_read,
        local_status_reload_dpc,
        global_status_ack_write,
        local_result_zero_read,
        local_result_zero_write,
        local_result_return_read,
    };

    enum class Outcome : unsigned {
        no_global_interrupt,
        handled_immediate_channel,
        handled_deferred_dpc,
        handled_no_bcis,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame, std::uint32_t codec_ptr) {
        using enum Access;

        frame.prologue(codec_ptr);
        const std::uint32_t raw_status = memory.load32(global_status_read, ac97_global_status_mmio);
        const std::uint32_t status = frame.mask_global_status(raw_status);
        memory.store32(local_status_write, frame.local_status_addr(), status);
        if (status == 0u) {
            const std::uint32_t old_res = memory.load32(local_result_zero_read, frame.local_result_addr());
            const std::uint32_t zero_res = frame.zero_result(old_res);
            memory.store32(local_result_zero_write, frame.local_result_addr(), zero_res);
            (void)memory.load32(local_result_return_read, frame.local_result_addr());
            frame.finish();
            return Outcome::no_global_interrupt;
        }

        const std::uint32_t old_idx = memory.load32(local_idx_clear_read, frame.local_idx_addr());
        const std::uint32_t zero_idx = frame.zero_result(old_idx);
        memory.store32(local_idx_clear_write, frame.local_idx_addr(), zero_idx);
        frame.push_ebx();
        memory.store32(local_delta_init_write, frame.local_delta_addr(), channel_irq_mask_table);
        const std::uint32_t cur_delta = memory.load32(local_delta_sub_read, frame.local_delta_addr());
        const std::uint32_t adj_delta = frame.sub_codec_from_delta(cur_delta, codec_ptr);
        memory.store32(local_delta_sub_write, frame.local_delta_addr(), adj_delta);
        frame.push_edi();
        memory.store32(local_result_init_write, frame.local_result_addr(), handled_flag_bit);

        std::uint32_t chan_slot = frame.init_loop_cursors(codec_ptr);
        std::uint32_t pending_slot = at(codec_ptr, offsetof(CodecControllerLayout, pending_count_0));
        std::uint32_t cur_status = status;
        bool ran_immediate = false;

        for (;;) {
            const std::uint32_t delta = memory.load32(local_delta_read, frame.local_delta_addr());
            const std::uint32_t mask_word = memory.load32(mask_table_entry_read, delta + chan_slot);
            if (frame.mask_matches(mask_word, cur_status)) {
                const std::uint32_t ch_ptr = memory.load32(channel_ptr_read, chan_slot);
                if (frame.test_nonnull(ch_ptr)) {
                    const std::uint32_t hw_id = memory.load32(hw_id_read, ch_ptr);
                    const std::uint32_t mmio_off = memory.load32(mmio_offset_read, channel_mmio_offset_table + hw_id * 4u);
                    const std::uint32_t sr_word = memory.load16(channel_sr_read, ac97_channel_sr_base + mmio_off);
                    const bool has_bcis = frame.test_sr_bcis(sr_word);
                    memory.store32(local_sr_write, frame.local_sr_addr(), sr_word & 0xffffu);
                    if (has_bcis) {
                        const std::uint32_t idx = memory.load32(local_idx_shift_read, frame.local_idx_addr());
                        const std::uint32_t bit = frame.channel_bit(idx);
                        const std::uint32_t prev_res = memory.load32(local_result_or_read, frame.local_result_addr());
                        const std::uint32_t next_res = frame.or_result(prev_res, bit);
                        memory.store32(local_result_or_write, frame.local_result_addr(), next_res);

                        const std::uint32_t mode = memory.load8(
                            mode_flags_channel_read, at(codec_ptr, offsetof(CodecControllerLayout, mode_flags)));
                        if (frame.is_immediate_mode(mode)) {
                            frame.call_channel_complete(ch_ptr);
                            ran_immediate = true;
                        } else {
                            const std::uint32_t old_pend = memory.load8(pending_count_inc_read, pending_slot);
                            const std::uint32_t next_pend = frame.inc_pending_byte(old_pend);
                            memory.store8(pending_count_inc_write, pending_slot, next_pend & 0xffu);
                        }
                        cur_status = memory.load32(local_status_reload_loop, frame.local_status_addr());
                    }

                    const std::uint32_t ack_ch = memory.load32(ack_channel_ptr_read, chan_slot);
                    const std::uint32_t ack_id = memory.load32(ack_hw_id_read, ack_ch);
                    const std::uint32_t ack_off = memory.load32(ack_mmio_offset_read, channel_mmio_offset_table + ack_id * 4u);
                    const std::uint32_t ack_sr = memory.load16(ack_local_sr_read, frame.local_sr_addr());
                    memory.store16(ack_channel_sr_write, ac97_channel_sr_base + ack_off, ack_sr & 0xffffu);
                }
            }

            const std::uint32_t idx_before = memory.load32(local_idx_inc_read, frame.local_idx_addr());
            const std::uint32_t idx_after = frame.inc_loop_index(idx_before);
            memory.store32(local_idx_inc_write, frame.local_idx_addr(), idx_after);
            frame.advance_loop_cursors(chan_slot, pending_slot);
            const std::uint32_t idx_check = memory.load32(local_idx_cmp_read, frame.local_idx_addr());
            if (!frame.more_channels(idx_check)) {
                break;
            }
        }

        const std::uint32_t dpc_mode = memory.load8(
            mode_flags_dpc_read, at(codec_ptr, offsetof(CodecControllerLayout, mode_flags)));
        const bool is_imm = frame.test_mode_and_pop_loop_regs(dpc_mode);
        bool queued_dpc = false;
        if (!is_imm) {
            const std::uint32_t res_lo = memory.load8(local_result_dpc_read, frame.local_result_addr());
            if (frame.has_dpc_channel_bits(res_lo)) {
                frame.prepare_dpc_args(codec_ptr);
                const std::uint32_t target = memory.load32(ke_insert_dpc_iat_read, ke_insert_queue_dpc_iat_global);
                frame.call_insert_dpc(target);
                cur_status = memory.load32(local_status_reload_dpc, frame.local_status_addr());
                queued_dpc = true;
            }
        }

        const std::uint32_t ack_status = frame.mask_global_ack(cur_status);
        memory.store32(global_status_ack_write, ac97_global_status_mmio, ack_status);
        (void)memory.load32(local_result_return_read, frame.local_result_addr());
        frame.finish();

        if (ran_immediate) return Outcome::handled_immediate_channel;
        if (queued_dpc) return Outcome::handled_deferred_dpc;
        return Outcome::handled_no_bcis;
    }
};

} // namespace halo2::native_sound_codec_isr
