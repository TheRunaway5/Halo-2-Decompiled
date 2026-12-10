#pragma once
// Boundary adapter for sound frontend voice completion guard & retire trigger, 388B72
// (native_tu15_sound_frontend_voice_complete_systems.hpp).
// ABI: ECX = frontend_ctx, [ESP+4] = voice_id -> conditionally calls 38AFC1(1), RET 4.
// HALO2_REFERENCE_SOUND_FRONTEND_VOICE_COMPLETE=1 restores the translated body.
// HALO2_VERIFY_SOUND_FRONTEND_VOICE_COMPLETE=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_frontend_voice_complete_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_frontend_voice_complete_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_frontend_voice_complete;
using Access = logic::sound_frontend_voice_complete::Access;
using Outcome = logic::sound_frontend_voice_complete::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_FRONTEND_VOICE_COMPLETE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_FRONTEND_VOICE_COMPLETE"); return v; }
enum Branch : unsigned {
    voice_id_out_of_range,
    ctx_busy,
    hw_voice_active,
    tail_id_mismatch,
    voice_unlinked,
    retire_dispatched,
    branch_count,
};
static_assert(unsigned(Outcome::retire_dispatched) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound frontend voice complete"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x388b72u, 0x388b7du, 0x388b87u, 0x388b92u,
    0x388b9du, 0x388ba4u, 0x388ba8u, 0x388bb4u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::voice_link_next_read) + 1u);

template<class State, class VoiceRetire> struct Adapter : Port<State> {
    VoiceRetire &voice_retire;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, VoiceRetire &vr)
        : Port<State>(s, c, t, {}), voice_retire(vr) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t d) const { return this->gp[esp] + d; }
    std::uint32_t ecx_val() const { return this->gp[ecx]; }

    bool is_voice_in_range(std::uint32_t vid, std::uint32_t limit) {
        this->flags.minus(vid, limit, 4);
        return this->flags.cf;
    }
    bool is_zero(std::uint32_t v) {
        this->flags.minus(v, 0u, 4);
        return this->flags.zf;
    }
    void push_esi() { this->push(0x388b86u, this->gp[esi]); }
    std::uint32_t shift_hw_voice(std::uint32_t vid, std::uint32_t sh) {
        this->gp[edx] = this->flags.shift(vid, sh, 4);
        return this->gp[edx];
    }
    bool test_hw_active_and_pop_esi(std::uint32_t hwflags, std::uint32_t mask) {
        this->flags.logic(hwflags & mask, 4);
        this->gp[esi] = this->pop(0x388b9au);
        return !this->flags.zf;
    }
    bool tail_id_matches(std::uint32_t vid, std::uint16_t tid) {
        this->gp[edx] = std::uint32_t(tid);
        this->flags.minus(vid, this->gp[edx], 4);
        return this->flags.zf;
    }
    std::uint32_t compute_link_addr(std::uint32_t addr) {
        this->gp[eax] = addr;
        return addr;
    }
    bool is_self_linked(std::uint32_t next, std::uint32_t link_addr) {
        this->flags.minus(next, link_addr, 4);
        return this->flags.zf;
    }
    void call_voice_retire(std::uint32_t dpc_flag) {
        this->push(0x388bb8u, dpc_flag);
        this->call(0x388bbau, 0x388bbfu, 0x38afc1u, voice_retire);
    }
    void finish(std::uint32_t pop_bytes) {
        this->ret(0x388bbfu, pop_bytes);
        this->publish(0x388bbfu);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        switch (a) {
        case arg_voice_id_read: this->gp[eax] = v; break;
        case hw_table_ptr_read: this->gp[esi] = v; break;
        case voice_slot_ptr_read: this->gp[ecx] = v; break;
        case voice_subcount_read: this->gp[edx] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_frontend_voice_complete::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class VoiceRetire>
bool bridge(State &s, Reference reference, VoiceRetire voice_retire) {
    return run_owner(s, 0x388b72u, 0x388bbfu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, VoiceRetire>(v, c, t, voice_retire); });
}
} // namespace halo2::native_sound_frontend_voice_complete_detail
