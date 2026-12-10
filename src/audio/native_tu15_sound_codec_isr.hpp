#pragma once
// Boundary adapter for sound codec AC97 interrupt service routine, 38F24B
// (native_tu15_sound_codec_isr_systems.hpp).
// ABI: thiscall ECX = CodecControllerLayout* -> EAX = handled bitmask (RET 0).
// Calls direct run_38f1f4 and indirect KeInsertQueueDpc (IAT 0x41B7C4).
// HALO2_REFERENCE_SOUND_CODEC_ISR=1 restores the translated body.
// HALO2_VERIFY_SOUND_CODEC_ISR=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_codec_isr_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_codec_isr_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_codec_isr;
using Access = logic::sound_codec_isr::Access;
using Outcome = logic::sound_codec_isr::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_CODEC_ISR"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_CODEC_ISR"); return v; }
enum Branch : unsigned {
    no_global_interrupt,
    handled_immediate_channel,
    handled_deferred_dpc,
    handled_no_bcis,
    branch_count,
};
static_assert(unsigned(Outcome::handled_no_bcis) == Branch::handled_no_bcis);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound codec ISR"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x38f254u, 0x38f25du, 0x38f266u, 0x38f266u, 0x38f26bu, 0x38f272u,
    0x38f272u, 0x38f276u, 0x38f282u, 0x38f285u, 0x38f28au, 0x38f290u,
    0x38f292u, 0x38f299u, 0x38f2a3u, 0x38f2a8u, 0x38f2b0u, 0x38f2b0u,
    0x38f2b3u, 0x38f2c2u, 0x38f2c2u, 0x38f2c4u, 0x38f2c7u, 0x38f2c9u,
    0x38f2cbu, 0x38f2d2u, 0x38f2d6u, 0x38f2ddu, 0x38f2ddu, 0x38f2e5u,
    0x38f2ebu, 0x38f2f3u, 0x38f301u, 0x38f307u, 0x38f30du, 0x38f315u,
    0x38f315u, 0x38f319u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::local_result_return_read) + 1u);

template<class State, class ChannelChild, class Dispatch> struct Adapter : Port<State> {
    ChannelChild &channel_child;
    Dispatch &dispatch_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, ChannelChild &cc, Dispatch &dc)
        : Port<State>(s, c, t, {}), channel_child(cc), dispatch_child(dc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    void prologue(std::uint32_t codec_ptr) {
        auto &gp = this->gp;
        this->push(0x38f24bu, gp[ebp]);
        gp[ebp] = gp[esp];
        gp[esp] = this->flags.minus(gp[esp], logic::frame_local_bytes, 4);
        this->push(0x38f251u, gp[esi]);
        gp[esi] = codec_ptr;
    }

    std::uint32_t local_sr_addr() const { return this->gp[ebp] + 0xffffffecu; }
    std::uint32_t local_status_addr() const { return this->gp[ebp] + 0xfffffff0u; }
    std::uint32_t local_delta_addr() const { return this->gp[ebp] + 0xfffffff4u; }
    std::uint32_t local_idx_addr() const { return this->gp[ebp] + 0xfffffff8u; }
    std::uint32_t local_result_addr() const { return this->gp[ebp] + 0xfffffffcu; }

    std::uint32_t mask_global_status(std::uint32_t raw) {
        this->gp[ecx] = this->flags.logic(raw & logic::global_irq_mask, 4);
        return this->gp[ecx];
    }

    std::uint32_t zero_result(std::uint32_t old_val) { return this->flags.logic(old_val & 0u, 4); }
    void push_ebx() { this->push(0x38f26au, this->gp[ebx]); }
    void push_edi() { this->push(0x38f275u, this->gp[edi]); }

    std::uint32_t sub_codec_from_delta(std::uint32_t cur_delta, std::uint32_t codec_ptr) {
        return this->flags.minus(cur_delta, codec_ptr, 4);
    }

    std::uint32_t init_loop_cursors(std::uint32_t codec_ptr) {
        this->gp[edi] = codec_ptr;
        this->gp[ebx] = codec_ptr + offsetof(logic::CodecControllerLayout, pending_count_0);
        return codec_ptr;
    }

    bool mask_matches(std::uint32_t mask_word, std::uint32_t cur_status) {
        this->flags.logic(mask_word & cur_status, 4);
        return !this->flags.zf;
    }

    bool test_nonnull(std::uint32_t ptr) {
        this->flags.logic(ptr & ptr, 4);
        return !this->flags.zf;
    }

    bool test_sr_bcis(std::uint32_t sr_word) {
        this->flags.logic((sr_word & 0xffu) & logic::sr_bcis_bit, 1);
        return !this->flags.zf;
    }

    std::uint32_t channel_bit(std::uint32_t idx) {
        auto &gp = this->gp;
        gp[edx] = this->flags.logic(gp[edx] ^ gp[edx], 4);
        gp[edx] = this->flags.increment(gp[edx], 4, false);
        gp[edx] = this->flags.shift(gp[edx], idx & 0xffu, 4);
        return gp[edx];
    }

    std::uint32_t or_result(std::uint32_t prev_res, std::uint32_t bit) {
        return this->flags.logic(prev_res | bit, 4);
    }

    bool is_immediate_mode(std::uint32_t mode) {
        this->flags.logic((mode & 0xffu) & logic::immediate_mode_bit, 1);
        return !this->flags.zf;
    }

    void call_channel_complete(std::uint32_t ch_ptr) {
        this->gp[ecx] = ch_ptr;
        this->call(0x38f2bbu, 0x38f2c0u, logic::channel_complete_target, channel_child);
    }

    std::uint32_t inc_pending_byte(std::uint32_t old_val) {
        return this->flags.increment(old_val & 0xffu, 1, false);
    }

    std::uint32_t inc_loop_index(std::uint32_t old_idx) {
        return this->flags.increment(old_idx, 4, false);
    }

    void advance_loop_cursors(std::uint32_t &chan_slot, std::uint32_t &pending_slot) {
        auto &gp = this->gp;
        gp[ebx] = this->flags.increment(gp[ebx], 4, false);
        gp[ebx] = this->flags.increment(gp[ebx], 4, false);
        pending_slot = gp[ebx];
        gp[edi] = this->flags.plus(gp[edi], 4u, 4);
        chan_slot = gp[edi];
    }

    bool more_channels(std::uint32_t idx_val) {
        this->flags.minus(idx_val, logic::channel_count, 4);
        return this->flags.cf;
    }

    bool test_mode_and_pop_loop_regs(std::uint32_t mode) {
        this->flags.logic((mode & 0xffu) & logic::immediate_mode_bit, 1);
        this->gp[edi] = this->pop(0x38f2efu);
        this->gp[ebx] = this->pop(0x38f2f0u);
        return !this->flags.zf;
    }

    bool has_dpc_channel_bits(std::uint32_t res_lo) {
        this->flags.logic((res_lo & 0xffu) & logic::dpc_channel_bits_mask, 1);
        return !this->flags.zf;
    }

    void prepare_dpc_args(std::uint32_t codec_ptr) {
        this->push(0x38f2f9u, 0u);
        this->push(0x38f2fbu, 0u);
        this->gp[esi] = this->flags.plus(codec_ptr, offsetof(logic::CodecControllerLayout, dpc_object), 4);
        this->push(0x38f300u, this->gp[esi]);
    }

    void call_insert_dpc(std::uint32_t target) {
        this->push(0x38f301u, 0x38f307u);
        this->enter(target, [&](State &st) { dispatch_child(st, target, 0x38f301u, false); });
    }

    std::uint32_t mask_global_ack(std::uint32_t cur_status) {
        this->gp[ecx] = this->flags.logic(cur_status & logic::global_status_ack_mask, 4);
        return this->gp[ecx];
    }

    void finish() {
        auto &gp = this->gp;
        gp[esi] = this->pop(0x38f31cu);
        gp[esp] = gp[ebp];
        gp[ebp] = this->pop(0x38f31du);
        this->ret(0x38f31eu, 0u);
        this->publish(0x38f31eu);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        using enum Access;
        switch (a) {
        case global_status_read:
        case local_idx_shift_read:
        case local_status_reload_loop:
        case local_status_reload_dpc:
            gp[ecx] = v;
            break;
        case local_delta_read:
        case channel_ptr_read:
        case ack_channel_ptr_read:
        case ack_hw_id_read:
        case ack_mmio_offset_read:
        case local_result_return_read:
            gp[eax] = v;
            break;
        case hw_id_read:
        case mmio_offset_read:
            gp[edx] = v;
            break;
        case channel_sr_read:
            gp[edx] = v & 0xffffu;
            break;
        case ack_local_sr_read:
            gp[edx] = (gp[edx] & 0xffff0000u) | (v & 0xffffu);
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_codec_isr::run(memory, *this, this->gp[ecx]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class ChannelChild, class Dispatch>
bool bridge(State &s, Reference reference, ChannelChild channel_child, Dispatch dispatch_child) {
    return run_owner(s, 0x38f24bu, 0x38f31eu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, ChannelChild, Dispatch>(v, c, t, channel_child, dispatch_child);
        });
}
} // namespace halo2::native_sound_codec_isr_detail
