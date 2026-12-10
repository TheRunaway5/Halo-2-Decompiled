#pragma once
// Native TU1.5 sound frontend hardware ISR service (3892D0).
// Pure logic: reads IRQ status MMIO 0xFE801000; if bit 0 is set, acknowledges
// it, ORs into ctx->pending_irqs (+0x4B8), conditionally runs notify poll
// (bit 4 -> 3891B3), DMA service (bit 3 -> 388A1D), and queues DPC (bit 6 ->
// indirect [0x41B7C4]), then re-reads 0xFE801000 and returns bit 0.
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_frontend_isr_service {

inline constexpr std::uint32_t mmio_irq_status_addr = 0xfe801000u;
inline constexpr std::uint32_t dpc_queue_fn_ptr_global = 0x41b7c4u;
inline constexpr std::uint32_t dma_service_target = 0x388a1du;
inline constexpr std::uint32_t irq_active_bit = 0x1u;
inline constexpr std::uint8_t irq_notify_bit = 0x10u;
inline constexpr std::uint8_t irq_dma_bit = 0x8u;
inline constexpr std::uint8_t irq_dpc_bit = 0x40u;

struct FrontendCtx {
    std::uint8_t reserved0[0x4b8];
    std::uint32_t pending_irqs;
    std::uint8_t reserved1[0xc];
    std::uint32_t dpc_object;
};
static_assert(offsetof(FrontendCtx, pending_irqs) == 0x4b8u);
static_assert(offsetof(FrontendCtx, dpc_object) == 0x4c8u);

namespace sound_frontend_isr_service {

enum class Access : unsigned {
    mmio_irq_read,
    mmio_irq_ack_write,
    dpc_fn_ptr_read,
    mmio_irq_reread,
};

enum class Outcome : unsigned {
    irq_inactive,
    irq_ack_only,
    irq_dispatched,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    frame.push_ebx();
    const std::uint32_t irq = memory.load32(mmio_irq_read, mmio_irq_status_addr);
    if (!frame.save_regs_and_is_active(irq, irq_active_bit)) {
        frame.finish();
        return Outcome::irq_inactive;
    }
    memory.store32(mmio_irq_ack_write, mmio_irq_status_addr, irq);
    frame.rmw_or_pending_irqs(offsetof(FrontendCtx, pending_irqs), irq);
    bool any_task = false;
    if (frame.test_irq_bit(irq, irq_notify_bit)) {
        any_task = true;
        frame.call_poll_notify();
    }
    if (frame.test_irq_bit(irq, irq_dma_bit)) {
        any_task = true;
        frame.call_dma_service(dma_service_target);
    }
    if (frame.test_irq_bit(irq, irq_dpc_bit)) {
        any_task = true;
        frame.push_dpc_args(offsetof(FrontendCtx, dpc_object));
        const std::uint32_t dpc_fn = memory.load32(dpc_fn_ptr_read, dpc_queue_fn_ptr_global);
        frame.call_dpc_queue(dpc_fn);
    }
    (void)memory.load32(mmio_irq_reread, mmio_irq_status_addr);
    frame.finish();
    return any_task ? Outcome::irq_dispatched : Outcome::irq_ack_only;
}

} // namespace sound_frontend_isr_service
} // namespace halo2::native_sound_frontend_isr_service
