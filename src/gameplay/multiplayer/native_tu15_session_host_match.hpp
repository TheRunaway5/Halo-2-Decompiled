#pragma once
// Boundary adapter for session host peer identity matcher, 878C0
// (native_tu15_session_host_match_systems.hpp).
// ABI: EAX = peer_id_ptr, ECX = session_ctx_ptr (RET 0); returns bool in AL.
// HALO2_REFERENCE_SESSION_HOST_MATCH=1 restores the translated body.
// HALO2_VERIFY_SESSION_HOST_MATCH=1 records the native run and replays the
// unmodified translated body against it.
#include "gameplay/multiplayer/native_tu15_session_host_match_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_session_host_match_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_session_host_match;
using Access = logic::session_host_match::Access;
using Outcome = logic::session_host_match::Outcome;
using Kept = logic::session_host_match::Kept;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SESSION_HOST_MATCH"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SESSION_HOST_MATCH"); return v; }
enum Branch : unsigned {
    null_session,
    peer_not_found,
    state_too_low,
    state_too_high,
    host_mismatch,
    host_matched,
    branch_count
};
static_assert(unsigned(Outcome::host_matched) == Branch::host_matched);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Session host match"}; return v; }

inline void set_low_word(std::uint32_t &reg, std::uint32_t v) {
    reg = (reg & 0xffff0000u) | (v & 0xffffu);
}

inline constexpr std::uint32_t sites[]{
    0x878c6u, 0x878dcu, 0x878ecu, 0x878fcu, 0x878feu,
    0x87902u, 0x87911u, 0x87916u, 0x87916u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::cmps_host_word) + 1u);

template<class State, class Dispatch> struct Adapter : Port<State> {
    Dispatch &dispatch;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d)
        : Port<State>(s, c, t, {}), dispatch(d) {}

    std::uint32_t instruction(Access a, std::uint32_t) { return sites[unsigned(a)]; }

    void open_frame() {
        auto &gp = this->gp;
        gp[esp] = this->flags.minus(gp[esp], logic::stack_frame_bytes, 4);
        this->push(0x878c3u, gp[ebx]);
        this->push(0x878c4u, gp[esi]);
        this->push(0x878c5u, gp[edi]);
    }

    bool init_bl_and_test_session(std::uint32_t session, std::uint32_t peer_id_ptr) {
        auto &gp = this->gp;
        set_low_byte(gp[ebx], this->flags.logic(0u, 1));
        this->flags.logic(session & session, 4);
        gp[esi] = peer_id_ptr;
        return !this->flags.zf;
    }

    std::uint32_t call_peer_lookup(Kept &kept) {
        this->push(0x878d1u, kept.peer_id_ptr);
        auto child = [&](State &v) { dispatch(v, logic::peer_lookup_target, 0x878d2u, false); };
        this->call(0x878d2u, 0x878d7u, logic::peer_lookup_target, child);
        kept = {this->gp[esi], this->gp[edi]};
        return this->gp[eax];
    }

    bool is_invalid_peer(std::uint32_t idx) {
        this->flags.minus(idx, logic::invalid_peer_index, 4);
        return this->flags.zf != 0;
    }

    bool is_state_le_min(std::uint32_t st) {
        this->flags.minus(st, logic::min_active_state_exclusive, 4);
        return this->flags.zf || (this->flags.sf != this->flags.of);
    }

    bool is_state_gt_max(std::uint32_t st) {
        this->flags.minus(st, logic::max_active_state_inclusive, 4);
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }

    std::uint32_t compute_host_id_ptr(std::uint32_t session, std::uint32_t host_idx) {
        auto &gp = this->gp;
        gp[eax] = this->flags.product(host_idx, logic::peer_entry_stride);
        gp[eax] = session + gp[eax] + offsetof(logic::SessionLayout, peers_table);
        gp[eax] = this->flags.plus(gp[eax], logic::peer_entry_id_offset, 4);
        return gp[eax];
    }

    std::uint32_t local_id_addr() const { return this->gp[esp] + 0xcu; }

    void prepare_cmpsw(std::uint32_t local_buf) {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(0u, 4);
        gp[ecx] = logic::peer_id_words;
        gp[edi] = local_buf;
    }

    std::uint32_t cmps_step() const {
        return (this->s.other_flags & 0x400u) ? 0xfffffffeu : 2u;
    }

    bool step_cmpsw(std::uint32_t pw, std::uint32_t hw) {
        auto &gp = this->gp;
        this->flags.minus(pw & 0xffffu, hw & 0xffffu, 2);
        const std::uint32_t delta = cmps_step();
        gp[esi] += delta;
        gp[edi] += delta;
        --gp[ecx];
        return this->flags.zf != 0;
    }

    bool set_al_one_and_matched() {
        set_low_byte(this->gp[eax], 1u);
        return this->flags.zf != 0;
    }

    void return_false() {
        set_low_byte(this->gp[eax], this->gp[ebx] & 0xffu);
        close_frame();
    }

    void return_true() { close_frame(); }

    void close_frame() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0x8791fu);
        gp[esi] = this->pop(0x87920u);
        gp[ebx] = this->pop(0x87921u);
        gp[esp] = this->flags.plus(gp[esp], logic::stack_frame_bytes, 4);
        this->ret(0x87925u, 0u);
        this->publish(0x87925u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        using enum Access;
        switch (a) {
        case session_ptr_read:
            gp[edi] = v;
            break;
        case session_state_read:
        case host_peer_index_read:
            gp[eax] = v;
            break;
        case host_id_lo_read:
            gp[ecx] = v;
            break;
        case host_id_hi_read:
            set_low_word(gp[edx], v);
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::session_host_match::check(memory, *this, this->gp[eax], this->gp[ecx]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Dispatch>
bool bridge(State &s, Reference reference, Dispatch dispatch) {
    return run_owner(s, 0x878c0u, 0x87925u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Dispatch>(v, c, t, dispatch); });
}
} // namespace halo2::native_session_host_match_detail
