#pragma once
// Boundary adapter for sound channel chunk readiness check, 128970
// (native_tu15_sound_channel_chunk_ready_systems.hpp).
// ABI: stdcall(sound_channel_ptr) -> EAX = ready_bool (RET 4).
// Calls direct run_21f260 and conditionally run_1293f0.
// HALO2_REFERENCE_SOUND_CHANNEL_CHUNK_READY=1 restores the translated body.
// HALO2_VERIFY_SOUND_CHANNEL_CHUNK_READY=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_channel_chunk_ready_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_channel_chunk_ready_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_channel_chunk_ready;
using Access = logic::sound_channel_chunk_ready::Access;
using Outcome = logic::sound_channel_chunk_ready::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_CHANNEL_CHUNK_READY"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_CHANNEL_CHUNK_READY"); return v; }
enum Branch : unsigned { unpinned_not_ready, pinned_not_ready, pinned_ready, branch_count };
static_assert(unsigned(Outcome::pinned_ready) == Branch::pinned_ready);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound channel chunk ready"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x128970u, 0x128978u, 0x12897cu, 0x128989u, 0x12898du, 0x128991u, 0x12899au,
    0x1289a1u, 0x1289a7u, 0x1289acu, 0x1289b5u, 0x1289b8u, 0x1289beu, 0x1289c3u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::chunk_off_read) + 1u);

template<class State, class ReadyChild, class PinChild> struct Adapter : Port<State> {
    ReadyChild &ready_child;
    PinChild &pin_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, ReadyChild &rc, PinChild &pc)
        : Port<State>(s, c, t, {}), ready_child(rc), pin_child(pc) {}

    std::uint32_t instruction(Access a, std::uint32_t) { return sites[unsigned(a)]; }

    void push_ebx_esi() {
        this->push(0x128976u, this->gp[ebx]);
        this->push(0x128977u, this->gp[esi]);
    }

    std::uint32_t channel_arg_addr() const { return this->gp[esp] + 0xcu; }

    std::uint32_t compute_tag_offset(std::uint32_t datum) {
        auto &gp = this->gp;
        gp[eax] = datum;
        gp[eax] = this->flags.logic(gp[eax] & 0xffffu, 4);
        gp[eax] = this->flags.shift(gp[eax], 4u, 4);
        return gp[eax];
    }

    std::uint32_t add_eax(std::uint32_t a, std::uint32_t b) {
        this->gp[eax] = this->flags.plus(a, b, 4);
        return this->gp[eax];
    }

    void push_edi() { this->push(0x1289a0u, this->gp[edi]); }

    std::uint32_t mul3_eax(std::uint32_t v) {
        this->gp[eax] = v + v * 2u;
        return this->gp[eax];
    }

    std::uint32_t shl4_eax(std::uint32_t v) {
        this->gp[eax] = this->flags.shift(v, 4u, 4);
        return this->gp[eax];
    }

    std::uint32_t call_ensure_ready(std::uint32_t chunk_ptr, std::uint32_t tag_datum) {
        this->push(0x1289cfu, logic::load_request_flags);
        this->gp[eax] = chunk_ptr;
        this->push(0x1289d4u, chunk_ptr);
        this->push(0x1289d5u, tag_datum);
        this->call(0x1289d6u, 0x1289dbu, logic::ensure_ready_target, ready_child);
        this->gp[ebx] = this->gp[eax];
        return this->gp[ebx];
    }

    bool test_should_pin(std::uint32_t status) {
        this->flags.logic((status & 0xffu) & logic::status_pin_mask, 1);
        return !this->flags.zf;
    }

    void call_pin_channel(std::uint32_t channel) {
        this->gp[eax] = channel;
        this->call(0x1289e4u, 0x1289e9u, logic::pin_channel_target, pin_child);
    }

    std::uint32_t finish(std::uint32_t status) {
        auto &gp = this->gp;
        gp[eax] = status;
        gp[edi] = this->pop(0x1289ebu);
        gp[eax] = this->flags.right(gp[eax], logic::status_ready_shift, 4, false);
        gp[esi] = this->pop(0x1289eeu);
        gp[eax] = this->flags.logic(gp[eax] & logic::status_ready_mask, 4);
        gp[ebx] = this->pop(0x1289f2u);
        this->ret(0x1289f3u, 4u);
        this->publish(0x1289f3u);
        return gp[eax];
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        using enum Access;
        switch (a) {
        case tag_instances_ptr:
        case sound_gestalt_ptr:
        case chunks_data_read:
            gp[edx] = v;
            break;
        case channel_arg_read:
            gp[esi] = v;
            break;
        case sound_tag_datum_read:
            gp[ecx] = v;
            break;
        case sound_tag_def_read:
            gp[eax] = v;
            break;
        case base_pitch_range_read:
        case base_perm_read:
        case base_chunk_read:
            gp[eax] = logic::widen16(v);
            break;
        case pitch_range_off_read:
            gp[edx] = logic::widen8(v);
            break;
        case pitch_ranges_data_read:
        case perms_data_read:
            gp[edi] = v;
            break;
        case perm_off_read:
            gp[edi] = logic::widen8(v);
            break;
        case chunk_off_read:
            gp[edi] = logic::widen16(v);
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_channel_chunk_ready::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class ReadyChild, class PinChild>
bool bridge(State &s, Reference reference, ReadyChild ready_child, PinChild pin_child) {
    return run_owner(s, 0x128970u, 0x1289f3u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, ReadyChild, PinChild>(v, c, t, ready_child, pin_child);
        });
}
} // namespace halo2::native_sound_channel_chunk_ready_detail
