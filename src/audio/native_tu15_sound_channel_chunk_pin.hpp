#pragma once
// Boundary adapter for sound channel chunk pin helper, 1293F0
// (native_tu15_sound_channel_chunk_pin_systems.hpp).
// ABI: EAX = sound_channel_ptr (RET 0); calls direct run_21f260.
// HALO2_REFERENCE_SOUND_CHANNEL_CHUNK_PIN=1 restores the translated body.
// HALO2_VERIFY_SOUND_CHANNEL_CHUNK_PIN=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_channel_chunk_pin_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_channel_chunk_pin_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_channel_chunk_pin;
using Access = logic::sound_channel_chunk_pin::Access;
using Outcome = logic::sound_channel_chunk_pin::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_CHANNEL_CHUNK_PIN"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_CHANNEL_CHUNK_PIN"); return v; }
enum Branch : unsigned { already_pinned, pinned_chunk, branch_count };
static_assert(unsigned(Outcome::pinned_chunk) == Branch::pinned_chunk);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound channel chunk pin"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x1293f0u, 0x1293fau, 0x1293fau, 0x1293feu, 0x129401u, 0x129410u,
    0x129414u, 0x129418u, 0x129421u, 0x129428u, 0x12942eu, 0x129433u,
    0x12943au, 0x129443u, 0x129446u, 0x12944cu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::base_chunk_read) + 1u);

template<class State, class PinChild> struct Adapter : Port<State> {
    PinChild &pin_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, PinChild &pc)
        : Port<State>(s, c, t, {}), pin_child(pc) {}

    std::uint32_t instruction(Access a, std::uint32_t) { return sites[unsigned(a)]; }

    bool test_bit1_set(std::uint32_t fl) {
        const std::uint32_t cl = this->flags.right(fl & 0xffu, 1u, 1, false);
        set_low_byte(this->gp[ecx], cl);
        this->flags.logic(cl & 1u, 1);
        return !this->flags.zf;
    }

    std::uint32_t or_bit1(std::uint32_t fl) {
        return this->flags.logic((fl & 0xffu) | logic::channel_pinned_bit, 1);
    }

    std::uint32_t compute_tag_offset(std::uint32_t datum) {
        auto &gp = this->gp;
        gp[edx] = this->flags.logic(datum & 0xffffu, 4);
        gp[edx] = this->flags.shift(gp[edx], 4u, 4);
        return gp[edx];
    }

    std::uint32_t add_ecx(std::uint32_t a, std::uint32_t b) {
        this->gp[ecx] = this->flags.plus(a, b, 4);
        return this->gp[ecx];
    }

    void push_esi() { this->push(0x129427u, this->gp[esi]); }

    std::uint32_t mul3_ecx(std::uint32_t v) {
        this->gp[ecx] = v + v * 2u;
        return this->gp[ecx];
    }

    std::uint32_t shl4_ecx(std::uint32_t v) {
        this->gp[ecx] = this->flags.shift(v, 4u, 4);
        return this->gp[ecx];
    }

    void call_pin_chunk(std::uint32_t chunk_ptr) {
        this->push(0x129456u, logic::pin_request_flags);
        this->gp[eax] = chunk_ptr;
        this->push(0x12945bu, chunk_ptr);
        this->push(0x12945cu, logic::invalid_datum);
        this->call(0x12945eu, 0x129463u, logic::chunk_readiness_target, pin_child);
        this->gp[esi] = this->pop(0x129463u);
        return_only();
    }

    void return_only() {
        this->ret(0x129464u, 0u);
        this->publish(0x129464u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        using enum Access;
        switch (a) {
        case channel_flags_read:
            set_low_byte(gp[ecx], v);
            break;
        case sound_tag_datum_read:
        case sound_tag_def_read:
        case sound_gestalt_ptr:
        case chunks_data_read:
            gp[edx] = v;
            break;
        case tag_instances_ptr:
            gp[ecx] = v;
            break;
        case base_pitch_range_read:
        case base_perm_read:
        case base_chunk_read:
            gp[ecx] = logic::widen16(v);
            break;
        case pitch_range_off_read:
            gp[edx] = logic::widen8(v);
            break;
        case pitch_ranges_data_read:
        case perms_data_read:
            gp[esi] = v;
            break;
        case perm_off_read:
            gp[esi] = logic::widen8(v);
            break;
        case chunk_off_read:
            gp[eax] = logic::widen16(v);
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_channel_chunk_pin::run(memory, *this, this->gp[eax]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class PinChild>
bool bridge(State &s, Reference reference, PinChild pin_child) {
    return run_owner(s, 0x1293f0u, 0x129464u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, PinChild>(v, c, t, pin_child); });
}
} // namespace halo2::native_sound_channel_chunk_pin_detail
