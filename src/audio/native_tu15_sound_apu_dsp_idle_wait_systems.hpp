#pragma once
// Native TU1.5 MCPX APU DSP idle/pause synchronization (38EB16).
// Acquires IRQL lock (run_383d70). When pause == 0, polls FIFO status
// 0xFE820010 until >= 4 and writes 1 to 0xFE82010C. When pause != 0, verifies
// VP (0xFE801100 & 0xE0 == 0) and GP (0xFE802000 & 0x18 != 0), polls FIFO
// 0xFE820010 >= 4, writes 0 to 0xFE82010C, and waits on the ISR event object
// at [0x3913A0] (via 0x38A9C4, 0x3894E7, and sleep [0x41B7B8]) up to 0x29B
// iterations (or sleeps 0x29B directly when [0x3913A0] == 0). Releases IRQL
// lock (run_383d92) and returns status (0/1) in EAX (RET 4).
#include <cstdint>

namespace halo2::native_sound_apu_dsp_idle_wait {

inline constexpr std::uint32_t apu_vp_status_mmio = 0xfe801100u;
inline constexpr std::uint32_t apu_gp_status_mmio = 0xfe802000u;
inline constexpr std::uint32_t apu_fifo_status_mmio = 0xfe820010u;
inline constexpr std::uint32_t apu_dsp_ctrl_mmio = 0xfe82010cu;
inline constexpr std::uint32_t apu_dsp_irq_mmio = 0xfe820104u;
inline constexpr std::uint32_t apu_isr_event_global = 0x3913a0u;
inline constexpr std::uint32_t sleep_fn_ptr_global = 0x41b7b8u;

inline constexpr std::uint32_t irql_raise_target = 0x383d70u;
inline constexpr std::uint32_t irql_lower_target = 0x383d92u;
inline constexpr std::uint32_t event_toggle_target = 0x38a9c4u;
inline constexpr std::uint32_t event_poll_target = 0x3894e7u;

inline constexpr std::uint32_t max_wait_iterations = 0x29bu;
inline constexpr std::uint32_t vp_busy_mask = 0xe0u;
inline constexpr std::uint32_t gp_running_mask = 0x18u;
inline constexpr std::uint32_t fifo_align_mask = 0xfffffffcu;
inline constexpr std::uint32_t fifo_ready_threshold = 4u;
inline constexpr std::uint32_t stack_frame_bytes = 0x10u;
inline constexpr std::uint32_t stack_cleanup_bytes = 4u;

struct sound_apu_dsp_idle_wait {
    enum class Access : unsigned {
        local_ev_obj_zero_write,
        local_ev_flag_zero_write,
        local_lock_flag_zero_write,
        arg_pause_read,
        vp_status_read,
        arg_status_zero_write,
        gp_status_read,
        arg_status_one_write,
        pause_fifo_read,
        pause_dsp_ctrl_write,
        isr_event_read,
        local_ev_obj_write,
        local_ev_flag_write,
        dsp_irq_trigger_write,
        loop_sleep_fn_read,
        nosync_sleep_fn_read,
        resume_fifo_read,
        resume_dsp_ctrl_write,
        ret_status_read,
    };

    enum class Outcome : unsigned {
        resumed,
        vp_busy_abort,
        gp_inactive_abort,
        paused_no_isr_event,
        paused_event_signaled,
        paused_event_timeout,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        frame.prologue_begin();
        memory.store32(local_ev_obj_zero_write, frame.ebp_off(0xfffffff8u), 0u);
        memory.store32(local_ev_flag_zero_write, frame.ebp_off(0xfffffffcu), 0u);
        memory.store32(local_lock_flag_zero_write, frame.ebp_off(0xfffffff4u), 0u);
        frame.call_irql_raise();

        const std::uint32_t pause_arg = memory.load32(arg_pause_read, frame.ebp_off(8u));
        Outcome outcome = Outcome::resumed;

        if (frame.is_zero_esi(pause_arg)) {
            for (;;) {
                const std::uint32_t fifo = memory.load32(resume_fifo_read, apu_fifo_status_mmio);
                if (frame.is_fifo_ready(fifo)) break;
            }
            memory.store32(resume_dsp_ctrl_write, apu_dsp_ctrl_mmio, 1u);
            outcome = Outcome::resumed;
        } else {
            const std::uint32_t vp_byte = memory.load8(vp_status_read, apu_vp_status_mmio);
            const bool vp_busy = frame.test_vp_busy(vp_byte);
            memory.store32(arg_status_zero_write, frame.ebp_off(8u), 0u);
            if (vp_busy) {
                outcome = Outcome::vp_busy_abort;
            } else {
                const std::uint32_t gp_reg = memory.load32(gp_status_read, apu_gp_status_mmio);
                if (!frame.test_gp_running(gp_reg)) {
                    outcome = Outcome::gp_inactive_abort;
                } else {
                    const std::uint32_t one = frame.set_edi_one();
                    memory.store32(arg_status_one_write, frame.ebp_off(8u), one);
                    for (;;) {
                        const std::uint32_t fifo = memory.load32(pause_fifo_read, apu_fifo_status_mmio);
                        if (frame.is_fifo_ready(fifo)) break;
                    }
                    memory.store32(pause_dsp_ctrl_write, apu_dsp_ctrl_mmio, 0u);
                    const std::uint32_t isr_ev = memory.load32(isr_event_read, apu_isr_event_global);
                    if (frame.is_zero_esi(isr_ev)) {
                        frame.push_timeout_for_sleep();
                        const std::uint32_t sleep_fn = memory.load32(nosync_sleep_fn_read, sleep_fn_ptr_global);
                        frame.dispatch_nosync_sleep(sleep_fn);
                        outcome = Outcome::paused_no_isr_event;
                    } else {
                        frame.set_ecx_local_event();
                        memory.store32(local_ev_obj_write, frame.ebp_off(0xfffffff8u), isr_ev);
                        memory.store32(local_ev_flag_write, frame.ebp_off(0xfffffffcu), one);
                        frame.dispatch_event_arm();
                        memory.store32(dsp_irq_trigger_write, apu_dsp_irq_mmio, 2u);
                        bool timed_out = false;
                        for (;;) {
                            if (frame.dispatch_event_poll()) {
                                break;
                            }
                            frame.push_one_for_sleep();
                            const std::uint32_t sleep_fn = memory.load32(loop_sleep_fn_read, sleep_fn_ptr_global);
                            frame.dispatch_loop_sleep(sleep_fn);
                            if (frame.decrement_wait_budget_exhausted()) {
                                timed_out = true;
                                break;
                            }
                        }
                        frame.dispatch_event_disarm();
                        outcome = timed_out ? Outcome::paused_event_timeout : Outcome::paused_event_signaled;
                    }
                }
            }
        }

        frame.call_irql_lower();
        (void)memory.load32(ret_status_read, frame.ebp_off(8u));
        frame.finish();
        return outcome;
    }
};

} // namespace halo2::native_sound_apu_dsp_idle_wait
