#pragma once
// Boundary adapter for sound codec shutdown and teardown, 38F3D4
// (native_tu15_sound_codec_shutdown_systems.hpp).
// ABI: thiscall ECX = CodecObjectLayout* (RET 0).
// Calls direct run_383d70, run_383d92, channel teardown 0x38F395 (dispatched
// in source_sound_codec_events, direct in source_sound_reset), and 3 kernel IATs.
// HALO2_REFERENCE_SOUND_CODEC_SHUTDOWN=1 restores the translated body.
// HALO2_VERIFY_SOUND_CODEC_SHUTDOWN=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_codec_shutdown_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_codec_shutdown_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_codec_shutdown;
using Access = logic::sound_codec_shutdown::Access;
using Outcome = logic::sound_codec_shutdown::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_CODEC_SHUTDOWN"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_CODEC_SHUTDOWN"); return v; }
enum Branch : unsigned {
    all_inactive,
    disconnected_interrupt_only,
    removed_dpc_only,
    unregistered_shutdown_only,
    full_teardown,
    branch_count,
};
static_assert(unsigned(Outcome::full_teardown) == Branch::full_teardown);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound codec shutdown"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x38f3e2u, 0x38f3eau, 0x38f3f7u, 0x38f3fdu, 0x38f407u, 0x38f40eu,
    0x38f414u, 0x38f414u, 0x38f41au, 0x38f420u, 0x38f426u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::shutdown_reg_clear_write) + 1u);

template<class State, class RaiseChild, class LowerChild, class ChannelChild, class Dispatch>
struct Adapter : Port<State> {
    RaiseChild &raise_child;
    LowerChild &lower_child;
    ChannelChild &channel_child;
    Dispatch &dispatch_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t,
            RaiseChild &rc, LowerChild &lc, ChannelChild &cc, Dispatch &dc)
        : Port<State>(s, c, t, {}), raise_child(rc), lower_child(lc),
          channel_child(cc), dispatch_child(dc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    void prologue(std::uint32_t codec_ptr) {
        auto &gp = this->gp;
        this->push(0x38f3d4u, gp[ebp]);
        gp[ebp] = gp[esp];
        this->push(0x38f3d7u, gp[ecx]);
        this->push(0x38f3d8u, gp[ecx]);
        this->push(0x38f3d9u, gp[ebx]);
        this->push(0x38f3dau, gp[edi]);
        gp[edi] = codec_ptr;
        gp[ebx] = this->flags.logic(gp[ebx] ^ gp[ebx], 4);
        gp[ecx] = gp[ebp] + 0xfffffff8u;
    }

    std::uint32_t local_lock_raised_addr() const { return this->gp[ebp] + 0xfffffffcu; }

    void call_irql_raise() {
        this->call(0x38f3e5u, 0x38f3eau, logic::irql_raise_target, raise_child);
    }

    bool is_nonzero(std::uint32_t v) {
        this->flags.minus(v, this->gp[ebx], 4);
        return !this->flags.zf;
    }

    void push_global_int() { this->push(0x38f3f2u, logic::global_interrupt_obj_global); }

    void call_disconnect_int(std::uint32_t target) {
        this->push(0x38f3f7u, 0x38f3fdu);
        this->enter(target, [&](State &st) { dispatch_child(st, target, 0x38f3f7u, false); });
    }

    void push_esi() { this->push(0x38f403u, this->gp[esi]); }

    std::uint32_t set_esi(std::uint32_t ptr) {
        this->gp[esi] = ptr;
        return ptr;
    }

    bool is_dpc_active(std::uint32_t type_word) {
        this->flags.minus(type_word & 0xffffu, logic::dpc_object_type_id, 2);
        return this->flags.zf;
    }

    void push_esi_arg(std::uint32_t ptr) { this->push(0x38f40du, ptr); }

    void call_remove_dpc(std::uint32_t target) {
        this->push(0x38f40eu, 0x38f414u);
        this->enter(target, [&](State &st) { dispatch_child(st, target, 0x38f40eu, false); });
    }

    void push_shutdown_args(std::uint32_t ptr) {
        this->push(0x38f41eu, this->gp[ebx]);
        this->push(0x38f41fu, ptr);
    }

    void call_unregister_shutdown(std::uint32_t target) {
        this->push(0x38f420u, 0x38f426u);
        this->enter(target, [&](State &st) { dispatch_child(st, target, 0x38f420u, false); });
    }

    void pop_esi() { this->gp[esi] = this->pop(0x38f428u); }

    void call_channel_teardown(std::uint32_t codec_ptr, std::uint32_t idx) {
        this->push(0x38f429u, idx);
        this->gp[ecx] = codec_ptr;
        this->call(0x38f42cu, 0x38f431u, logic::channel_teardown_target, channel_child);
    }

    bool advance_channel(std::uint32_t &idx) {
        this->gp[ebx] = this->flags.increment(this->gp[ebx], 4, false);
        idx = this->gp[ebx];
        this->flags.minus(idx, logic::channel_count, 4);
        return this->flags.cf;
    }

    void call_irql_lower() {
        this->gp[ecx] = this->gp[ebp] + 0xfffffff8u;
        this->call(0x38f43au, 0x38f43fu, logic::irql_lower_target, lower_child);
    }

    void finish() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0x38f43fu);
        gp[ebx] = this->pop(0x38f440u);
        gp[esp] = gp[ebp];
        gp[ebp] = this->pop(0x38f441u);
        this->ret(0x38f442u, 0u);
        this->publish(0x38f442u);
    }

    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_codec_shutdown::run(memory, *this, this->gp[ecx]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class RaiseChild, class LowerChild, class ChannelChild, class Dispatch>
bool bridge(State &s, Reference reference, RaiseChild raise_child, LowerChild lower_child,
            ChannelChild channel_child, Dispatch dispatch_child) {
    return run_owner(s, 0x38f3d4u, 0x38f442u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, RaiseChild, LowerChild, ChannelChild, Dispatch>(
                v, c, t, raise_child, lower_child, channel_child, dispatch_child);
        });
}
} // namespace halo2::native_sound_codec_shutdown_detail
