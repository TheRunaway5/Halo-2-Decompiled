#pragma once
// Boundary adapter for sound APU PIO mixbin-tail initializer, 38E159
// (native_tu15_sound_apu_pio_mixbin_tail_systems.hpp).
// ABI: [ESP] = saved ESI, [ESP+4] = return address -> EAX = 0 (pops ESI, RET 0).
// HALO2_REFERENCE_SOUND_APU_PIO_MIXBIN_TAIL=1 restores the translated body.
// HALO2_VERIFY_SOUND_APU_PIO_MIXBIN_TAIL=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_apu_pio_mixbin_tail_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_apu_pio_mixbin_tail_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_apu_pio_mixbin_tail;
using Access = logic::sound_apu_pio_mixbin_tail::Access;
using Outcome = logic::sound_apu_pio_mixbin_tail::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_APU_PIO_MIXBIN_TAIL"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_APU_PIO_MIXBIN_TAIL"); return v; }
enum Branch : unsigned { configured, branch_count };
static_assert(unsigned(Outcome::configured) == Branch::configured);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound APU PIO mixbin tail"}; return v; }

template<class State, class PioWrite> struct Adapter : Port<State> {
    PioWrite pio_sink;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, PioWrite p)
        : Port<State>(s, c, t, {}), pio_sink(p) {}

    std::uint32_t instruction(Access a, std::uint32_t) const {
        switch (a) {
        case Access::dma_fifo_read: return 0x38e163u;
        case Access::mixbin_ptr_read: return 0x38e16du;
        case Access::mixbin_slot3_read: return 0x38e172u;
        case Access::mixbin_slot2_read: return 0x38e175u;
        case Access::mixbin_slot1_read: return 0x38e184u;
        case Access::mixbin_slot0_read: return 0x38e187u;
        }
        return 0x38e159u;
    }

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
        case Access::dma_fifo_read:
        case Access::mixbin_ptr_read:
        case Access::mixbin_slot0_read:
            this->gp[eax] = value; break;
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
        const auto outcome = logic::sound_apu_pio_mixbin_tail::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class PioWrite>
bool bridge(State &s, Reference reference, PioWrite pio_write) {
    return run_owner(s, 0x38e159u, 0x38e1a0u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, PioWrite>(v, c, t, pio_write);
        });
}
} // namespace halo2::native_sound_apu_pio_mixbin_tail_detail
