#pragma once
// Boundary adapter for AC97 channel DMA start, 38F0AA
// (native_tu15_sound_ac97_start_channel_dma_systems.hpp).
// ABI: thiscall(ecx=channel, initial_byte_offset) -> void, direct children 38EFEA/38EEB5,
// write-only cold_start_action at 38F0F3 (empty preimage), RET 4.
// HALO2_REFERENCE_SOUND_AC97_START_CHANNEL_DMA=1 restores translated body.
// HALO2_VERIFY_SOUND_AC97_START_CHANNEL_DMA=1 verifies against reference.
#include "audio/native_tu15_sound_ac97_start_channel_dma_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_ac97_start_channel_dma_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_ac97_start_channel_dma;
using Access = logic::sound_ac97_start_channel_dma::Access;
using Outcome = logic::sound_ac97_start_channel_dma::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_AC97_START_CHANNEL_DMA"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_AC97_START_CHANNEL_DMA"); return v; }
enum Branch : unsigned {
    running_no_offset, halted_no_offset, running_with_offset, halted_with_offset, branch_count,
};
static_assert(unsigned(Outcome::halted_with_offset) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound AC97 start channel DMA"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x38f0afu, 0x38f0afu,
    0x38f0beu, 0x38f0c0u, 0x38f0c7u,
    0x38f0d7u, 0x38f0ddu,
    0x38f0e7u, 0x38f0e9u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::off2_r) + 1u);

template<class State, class Route, class CReset, class CAdjust>
struct Adapter : Port<State> {
    Route &route;
    CReset &c_reset;
    CAdjust &c_adjust;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r, CReset &cr, CAdjust &ca)
        : Port<State>(s, c, t, {}), route(r), c_reset(cr), c_adjust(ca) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::type1_r: case Access::off1_r: case Access::type2_r: case Access::off2_r:
            this->gp[eax] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t prolog_frame() {
        this->push(0x38f0aau, this->gp[Register::ebp]);
        this->gp[Register::ebp] = this->gp[esp];
        this->push(0x38f0adu, this->gp[ecx]);
        this->push(0x38f0aeu, this->gp[ecx]);
        return this->gp[Register::ebp];
    }
    std::uint32_t zero_with_and(std::uint32_t v) { return this->flags.logic(v & 0u, 4); }
    std::uint32_t prolog_lock() {
        this->push(0x38f0b3u, this->gp[esi]);
        this->gp[esi] = this->gp[ecx];
        this->gp[ecx] = this->gp[Register::ebp] - 8u;
        this->call_routed(route, 0x38f0b9u, 0x38f0beu, logic::kLockAcquireTarget);
        return this->gp[esi];
    }
    bool test_halted(std::uint8_t sr) {
        this->flags.logic(std::uint32_t(sr) & 1u, 1);
        return !this->flags.zf;
    }
    void call_reset_dma(std::uint32_t ch) {
        this->gp[ecx] = ch;
        this->call(0x38f0d2u, 0x38f0d7u, logic::kResetDmaTarget, c_reset);
    }
    bool check_has_offset(std::uint32_t off_arg) {
        this->flags.minus(off_arg, 0xffffffffu, 4);
        return !this->flags.zf;
    }
    void call_adjust_len(std::uint32_t ch, std::uint32_t arg_val) {
        this->push(0x38f0ddu, arg_val);
        this->gp[ecx] = ch;
        this->call(0x38f0e2u, 0x38f0e7u, logic::kAdjustLenTarget, c_adjust);
    }
    void prep_unlock() { this->gp[ecx] = this->gp[Register::ebp] - 8u; }
    void cold_start_cr(std::uint32_t address, std::uint8_t value) {
        this->at(0x38f0f3u);
        SourcePhysicsContactRecordStore row{0x38f0f3u, address, {}, std::vector<std::byte>(1)};
        row.written[0] = std::byte(value);
        this->s.memory.write(address, row.written);
        if (this->s.observe) this->s.observe(row);
        if (this->trace) this->trace->events.push_back({1u, 0x38f0f3u, address, 1u, value});
    }
    void unlock_and_return() {
        this->call_routed(route, 0x38f0fau, 0x38f0ffu, logic::kLockReleaseTarget);
        this->gp[esi] = this->pop(0x38f0ffu);
        this->gp[esp] = this->gp[Register::ebp];
        this->gp[Register::ebp] = this->pop(0x38f100u);
        this->ret(0x38f101u, 4u);
        this->publish(0x38f101u);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::sound_ac97_start_channel_dma::run(memory, *this)));
    }
};

template<class State, class Reference, class Route, class CReset, class CAdjust>
bool bridge(State &s, Reference reference, Route route, CReset c_reset, CAdjust c_adjust) {
    return run_owner(s, 0x38f0aau, 0x38f101u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route, CReset, CAdjust>(v, c, t, route, c_reset, c_adjust);
        });
}
} // namespace halo2::native_sound_ac97_start_channel_dma_detail
