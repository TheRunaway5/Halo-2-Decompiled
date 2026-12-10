#pragma once
// Boundary adapter for sound APU PIO storage initializer, 38E0CE
// (native_tu15_sound_apu_pio_storage_init_systems.hpp).
// ABI: void -> EAX = 0 (RET 0). Emits APU PIO register writes via PioWrite.
// HALO2_REFERENCE_SOUND_APU_PIO_STORAGE_INIT=1 restores the translated body.
// HALO2_VERIFY_SOUND_APU_PIO_STORAGE_INIT=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_apu_pio_storage_init_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_apu_pio_storage_init_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_apu_pio_storage_init;
using Access = logic::sound_apu_pio_storage_init::Access;
using Outcome = logic::sound_apu_pio_storage_init::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_APU_PIO_STORAGE_INIT"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_APU_PIO_STORAGE_INIT"); return v; }
enum Branch : unsigned { initialized, branch_count };
static_assert(unsigned(Outcome::initialized) == Branch::initialized);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound APU PIO storage init"}; return v; }

template<class State, class PioWrite> struct Adapter : Port<State> {
    PioWrite pio_sink;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, PioWrite p)
        : Port<State>(s, c, t, {}), pio_sink(p) {}

    std::uint32_t instruction(Access a, std::uint32_t) const {
        switch (a) {
        case Access::fifo_status_read: return 0x38e0ceu;
        case Access::voice_table_ptr_read: return 0x38e0e0u;
        case Access::voice_index_write: return 0x38e0eeu;
        case Access::dma_gp_base_read: return 0x38e0ffu;
        case Access::dma_ep_base_read: return 0x38e109u;
        case Access::dma_ep_end_read: return 0x38e113u;
        case Access::dma_gp_scratch_read: return 0x38e11du;
        case Access::dma_gp_end_read: return 0x38e127u;
        case Access::dma_vp_base_read: return 0x38e131u;
        case Access::dma_fifo_read: return 0x38e163u;
        case Access::mixbin_ptr_read: return 0x38e16du;
        case Access::mixbin_slot3_read: return 0x38e172u;
        case Access::mixbin_slot2_read: return 0x38e175u;
        case Access::mixbin_slot1_read: return 0x38e184u;
        case Access::mixbin_slot0_read: return 0x38e187u;
        }
        return 0x38e0ceu;
    }

    bool fifo_is_ready(std::uint32_t status, std::uint32_t mask, std::uint32_t min_val) {
        this->gp[eax] = this->flags.logic(status & mask, 4);
        this->flags.minus(this->gp[eax], min_val, 4);
        return !this->flags.cf;
    }

    void init_voice_loop() {
        this->gp[ecx] = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->push(0x38e0dfu, this->gp[esi]);
    }

    std::uint32_t mask_voice_index(std::uint32_t idx) {
        this->gp[edx] = this->flags.logic(idx & 0xffffu, 4);
        return this->gp[edx];
    }

    bool advance_voice_loop(std::uint32_t &byte_off, std::uint32_t &idx,
                            std::uint32_t stride, std::uint32_t limit_bytes) {
        this->gp[eax] = this->flags.plus(this->gp[eax], stride, 4);
        this->gp[ecx] = this->flags.increment(this->gp[ecx], 4, false);
        byte_off = this->gp[eax];
        idx = this->gp[ecx];
        this->flags.minus(this->gp[eax], limit_bytes, 4);
        return this->flags.cf;
    }

    void set_eax_const(std::uint32_t val) { this->gp[eax] = val; }

    void pio_write(std::uint32_t pc, std::uint32_t addr, std::uint32_t val) {
        this->at(pc);
        pio_sink(this->s, pc, addr, val);
        if (this->trace) this->trace->events.push_back({1, pc, addr, 4u, val});
    }

    void pack_hi_pair(std::uint32_t s3, std::uint32_t s2, std::uint32_t mask) {
        this->push(0x38e178u, mask);
        this->gp[ecx] = this->pop(0x38e17au);
        this->gp[edx] = this->flags.logic(s3 & this->gp[ecx], 4);
        this->gp[edx] = this->flags.shift(this->gp[edx], 8u, 4);
        this->gp[esi] = this->flags.logic(s2 & this->gp[ecx], 4);
        this->gp[edx] = this->flags.logic(this->gp[edx] | this->gp[esi], 4);
    }

    std::uint32_t pack_lo_pair(std::uint32_t s1, std::uint32_t s0) {
        this->gp[edx] = this->flags.shift(this->gp[edx], 8u, 4);
        this->gp[esi] = this->flags.logic(s1 & this->gp[ecx], 4);
        this->gp[edx] = this->flags.logic(this->gp[edx] | this->gp[esi], 4);
        this->gp[eax] = this->flags.logic(s0 & this->gp[ecx], 4);
        this->gp[edx] = this->flags.shift(this->gp[edx], 8u, 4);
        this->gp[edx] = this->flags.logic(this->gp[edx] | this->gp[eax], 4);
        return this->gp[edx];
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        switch (a) {
        case Access::fifo_status_read:
        case Access::dma_gp_base_read:
        case Access::dma_ep_base_read:
        case Access::dma_ep_end_read:
        case Access::dma_gp_scratch_read:
        case Access::dma_gp_end_read:
        case Access::dma_vp_base_read:
        case Access::dma_fifo_read:
        case Access::mixbin_ptr_read:
        case Access::mixbin_slot0_read:
            this->gp[eax] = value; break;
        case Access::voice_table_ptr_read:
        case Access::mixbin_slot2_read:
        case Access::mixbin_slot1_read:
            this->gp[esi] = value; break;
        case Access::mixbin_slot3_read:
            this->gp[edx] = value; break;
        default: break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void finish() {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->gp[esi] = this->pop(0x38e19fu);
        this->ret(0x38e1a0u, 0u);
        this->publish(0x38e1a0u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_apu_pio_storage_init::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class PioWrite>
bool bridge(State &s, Reference reference, PioWrite pio_write) {
    return run_owner(s, 0x38e0ceu, 0x38e1a0u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, PioWrite>(v, c, t, pio_write);
        });
}
} // namespace halo2::native_sound_apu_pio_storage_init_detail
