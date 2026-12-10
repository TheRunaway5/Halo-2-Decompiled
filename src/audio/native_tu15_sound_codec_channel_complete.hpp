#pragma once
// Boundary adapter for sound codec DMA channel buffer-complete handler, 38F1F4
// (native_tu15_sound_codec_channel_complete_systems.hpp).
// ABI: thiscall ECX = CodecChannelLayout* (RET 0); dispatches 0x38EDF4, 0x38F05C, and callback.
// HALO2_REFERENCE_SOUND_CODEC_CHANNEL_COMPLETE=1 restores the translated body.
// HALO2_VERIFY_SOUND_CODEC_CHANNEL_COMPLETE=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_codec_channel_complete_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_codec_channel_complete_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_codec_channel_complete;
using Access = logic::sound_codec_channel_complete::Access;
using Outcome = logic::sound_codec_channel_complete::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_CODEC_CHANNEL_COMPLETE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_CODEC_CHANNEL_COMPLETE"); return v; }
enum Branch : unsigned {
    inactive_channel,
    stopped_with_callback,
    stopped_no_callback,
    decremented_advanced,
    looping_with_callback,
    looping_no_callback,
    branch_count,
};
static_assert(unsigned(Outcome::looping_no_callback) == Branch::looping_no_callback);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound codec channel complete"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x38f1f8u, 0x38f201u, 0x38f205u, 0x38f20bu, 0x38f215u, 0x38f215u,
    0x38f218u, 0x38f233u, 0x38f23au,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::callback_ctx_read) + 1u);

template<class State, class Dispatch> struct Adapter : Port<State> {
    Dispatch &dispatch_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &dc)
        : Port<State>(s, c, t, {}), dispatch_child(dc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    void prologue(std::uint32_t channel_ptr) {
        this->push(0x38f1f4u, this->gp[ebx]);
        this->push(0x38f1f5u, this->gp[esi]);
        this->gp[esi] = channel_ptr;
    }

    bool has_active_buffers(std::uint32_t active_cnt) {
        this->gp[ebx] = this->flags.logic(this->gp[ebx] ^ this->gp[ebx], 4);
        this->flags.minus(active_cnt & 0xffu, this->gp[ebx] & 0xffu, 1);
        return !this->flags.zf;
    }

    void push_edi() { this->push(0x38f204u, this->gp[edi]); }

    std::uint32_t zero_extend_index(std::uint32_t cur_idx) {
        this->gp[edx] = cur_idx & 0xffu;
        return this->gp[edx];
    }

    std::uint32_t mask_prd_length(std::uint32_t prd_word) {
        this->gp[edx] = this->flags.logic(prd_word & logic::prd_length_mask, 4);
        return this->gp[edx];
    }

    std::uint32_t add_completed_bytes(std::uint32_t old_bytes, std::uint32_t seg_len) {
        return this->flags.plus(old_bytes, seg_len, 4);
    }

    bool test_oneshot_and_push_zero(std::uint32_t ch_flags) {
        this->flags.logic((ch_flags & 0xffu) & logic::flag_oneshot_bit, 1);
        this->gp[edi] = this->pop(0x38f21cu);
        this->push(0x38f21du, this->gp[ebx]);
        return !this->flags.zf;
    }

    bool count_at_stop_threshold(std::uint32_t active_cnt) {
        this->flags.minus(active_cnt & 0xffu, logic::stop_threshold_count, 1);
        return this->flags.cf || this->flags.zf;
    }

    void decrement_active_count() {
        set_low_byte(this->gp[ecx], this->flags.increment(this->gp[ecx] & 0xffu, 1, true));
    }

    void call_stop_channel(std::uint32_t channel_ptr) {
        this->gp[ecx] = channel_ptr;
        this->push(0x38f244u, 0x38f249u);
        this->enter(logic::stop_channel_target, [&](State &st) {
            dispatch_child(st, logic::stop_channel_target, 0x38f244u, false);
        });
    }

    void call_advance_descriptor(std::uint32_t channel_ptr) {
        auto &gp = this->gp;
        set_low_byte(gp[eax], this->flags.increment(gp[eax] & 0xffu, 1, false));
        this->push(0x38f229u, gp[ebx]);
        this->push(0x38f22au, gp[ecx]);
        gp[ecx] = channel_ptr;
        this->push(0x38f22du, gp[eax]);
        this->push(0x38f22eu, 0x38f233u);
        this->enter(logic::advance_descriptor_target, [&](State &st) {
            dispatch_child(st, logic::advance_descriptor_target, 0x38f22eu, false);
        });
    }

    bool has_callback(std::uint32_t cb_fn) {
        this->flags.minus(cb_fn, this->gp[ebx], 4);
        return !this->flags.zf;
    }

    void call_callback(std::uint32_t cb_fn, std::uint32_t cb_ctx) {
        this->push(0x38f23au, cb_ctx);
        this->push(0x38f23du, 0x38f23fu);
        this->enter(cb_fn, [&](State &st) {
            dispatch_child(st, cb_fn, 0x38f23du, false);
        });
    }

    void finish() {
        this->gp[esi] = this->pop(0x38f23fu);
        this->gp[ebx] = this->pop(0x38f240u);
        this->ret(0x38f241u, 0u);
        this->publish(0x38f241u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        using enum Access;
        switch (a) {
        case active_count_read:
            set_low_byte(gp[ecx], v);
            break;
        case current_index_read:
            set_low_byte(gp[eax], v);
            break;
        case prd_table_read:
            gp[edi] = v;
            break;
        case prd_length_read:
            gp[edx] = v;
            break;
        case callback_fn_read:
            gp[eax] = v;
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_codec_channel_complete::run(memory, *this, this->gp[ecx]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Dispatch>
bool bridge(State &s, Reference reference, Dispatch dispatch_child) {
    return run_owner(s, 0x38f1f4u, 0x38f241u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Dispatch>(v, c, t, dispatch_child);
        });
}
} // namespace halo2::native_sound_codec_channel_complete_detail
