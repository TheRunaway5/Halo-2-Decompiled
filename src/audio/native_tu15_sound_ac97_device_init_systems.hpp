#pragma once
// Native TU1.5 AC97 codec device initialization (38F45F).
// Stores flags ([EBP+8]) in [this+8], probes codec readiness (0x38ED2C),
// performs codec soft reset (run_38edad), resets both AC97 DMA channels at
// (0xFEC0010B + [0x390B94 + i*4]), optionally initializes the DPC ([0x41B70C]),
// connects IRQ 6 to ISR 0x38F378 ([0x41B7A8], [0x41B7B4], [0x41B7B0]), writes
// initial mixer registers (reg 1 = 0, reg 0xC = 0x808 via run_38ed90), and
// registers shutdown callback 0x38F443 ([0x41B670]). Returns HRESULT (RET 4).
#include <cstdint>

namespace halo2::native_sound_ac97_device_init {

inline constexpr std::uint32_t dma_channel_offsets_global = 0x390b94u;
inline constexpr std::uint32_t ac97_dma_reset_mmio_base = 0xfec0010bu;
inline constexpr std::uint32_t interrupt_object_global = 0x391208u;

inline constexpr std::uint32_t init_dpc_iat = 0x41b70cu;
inline constexpr std::uint32_t get_irq_vec_iat = 0x41b7a8u;
inline constexpr std::uint32_t init_irq_iat = 0x41b7b4u;
inline constexpr std::uint32_t connect_irq_iat = 0x41b7b0u;
inline constexpr std::uint32_t reg_shutdown_iat = 0x41b670u;

inline constexpr std::uint32_t codec_probe_target = 0x38ed2cu;
inline constexpr std::uint32_t codec_reset_target = 0x38edadu;
inline constexpr std::uint32_t codec_write_target = 0x38ed90u;
inline constexpr std::uint32_t dpc_routine_addr = 0x38f389u;
inline constexpr std::uint32_t isr_routine_addr = 0x38f378u;
inline constexpr std::uint32_t shutdown_routine_addr = 0x38f443u;

inline constexpr std::uint32_t hresult_nodriver = 0x88780078u;
inline constexpr std::uint32_t hresult_e_fail = 0x80004005u;
inline constexpr std::uint32_t stack_cleanup_bytes = 4u;

struct sound_ac97_device_init {
    enum class Access : unsigned {
        arg_flags_read,
        dev_flags_write,
        dma_chan_off_read,
        dev_flags_byte_read,
        dpc_iat_read,
        irq_vec_iat_read,
        arg_irq_val_read,
        init_irq_iat_read,
        connect_irq_iat_read,
        shutdown_cb_write,
        reg_shutdown_iat_read,
    };

    enum class Outcome : unsigned {
        codec_not_present,
        codec_reset_failed,
        interrupt_connect_failed,
        reg1_write_failed,
        reg12_write_failed,
        initialized_with_dpc,
        initialized_no_dpc,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame, std::uint32_t dev_this) {
        using enum Access;

        frame.prologue_begin();
        const std::uint32_t flags = memory.load32(arg_flags_read, frame.ebp_off(8u));
        frame.save_ebx_edi(dev_this);
        memory.store32(dev_flags_write, dev_this + 8u, flags);

        if (!frame.call_codec_probe()) {
            frame.set_nodriver_and_finish_no_esi();
            return Outcome::codec_not_present;
        }
        if (!frame.call_codec_reset(dev_this)) {
            frame.finish_no_esi();
            return Outcome::codec_reset_failed;
        }

        frame.zero_eax();
        for (std::uint32_t off = 0u; off < 8u; off += 4u) {
            const std::uint32_t chan_off = memory.load32(dma_chan_off_read, dma_channel_offsets_global + off);
            frame.step_dma_loop();
            frame.write_dma_reset(ac97_dma_reset_mmio_base + chan_off);
        }

        const std::uint32_t flags_byte = memory.load8(dev_flags_byte_read, dev_this + 8u);
        const bool need_dpc = frame.bit0_clear(flags_byte);
        if (need_dpc) {
            frame.push_dpc_args(dev_this);
            const std::uint32_t fn = memory.load32(dpc_iat_read, init_dpc_iat);
            frame.dispatch_init_dpc(fn);
        }

        frame.push_esi_and_irq_vec_args();
        const std::uint32_t fn_vec = memory.load32(irq_vec_iat_read, get_irq_vec_iat);
        frame.dispatch_get_irq_vec(fn_vec);

        frame.push_init_irq_head();
        const std::uint32_t irq_val = memory.load32(arg_irq_val_read, frame.ebp_off(8u));
        frame.push_init_irq_tail(irq_val, dev_this);
        const std::uint32_t fn_init_irq = memory.load32(init_irq_iat_read, init_irq_iat);
        frame.dispatch_init_irq(fn_init_irq);

        frame.push_connect_irq_arg();
        const std::uint32_t fn_conn = memory.load32(connect_irq_iat_read, connect_irq_iat);
        if (!frame.dispatch_connect_irq_ok(fn_conn)) {
            frame.finish_with_esi();
            return Outcome::interrupt_connect_failed;
        }

        if (!frame.call_write_reg1_ok()) {
            frame.finish_with_esi();
            return Outcome::reg1_write_failed;
        }
        if (!frame.call_write_reg12_ok()) {
            frame.finish_with_esi();
            return Outcome::reg12_write_failed;
        }

        const std::uint32_t shut_slot = frame.push_shutdown_args(dev_this);
        memory.store32(shutdown_cb_write, shut_slot, shutdown_routine_addr);
        const std::uint32_t fn_shut = memory.load32(reg_shutdown_iat_read, reg_shutdown_iat);
        frame.dispatch_reg_shutdown(fn_shut);
        frame.finish_with_esi();
        return need_dpc ? Outcome::initialized_with_dpc : Outcome::initialized_no_dpc;
    }
};

} // namespace halo2::native_sound_ac97_device_init
