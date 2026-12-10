#pragma once
// Boundary adapter for object looping sound stop, 117560
// (native_tu15_object_looping_sound_stop_systems.hpp).
// ABI: EAX = object_handle -> void (RET 0).
// HALO2_REFERENCE_OBJECT_LOOPING_SOUND_STOP=1 restores the translated body.
// HALO2_VERIFY_OBJECT_LOOPING_SOUND_STOP=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/objects/native_tu15_object_looping_sound_stop_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>

namespace halo2::native_object_looping_sound_stop_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_object_looping_sound_stop;
using Access = logic::object_looping_sound_stop::Access;
using Outcome = logic::object_looping_sound_stop::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_OBJECT_LOOPING_SOUND_STOP"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_OBJECT_LOOPING_SOUND_STOP"); return v; }
enum Branch : unsigned { no_active_sound, stopped_active_sound, branch_count };
static_assert(unsigned(Outcome::stopped_active_sound) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Object looping sound stop"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x117560u, // table_ptr_read
    0x117566u, // table_data_read
    0x117574u, // header_object_read
    0x117579u, // sound_block_offset_read
    0x117583u, // sound_datum_read
    0x117591u, // active_flags_clear_write
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::active_flags_clear_write) + 1u);

template<class State, class Detach> struct Adapter : Port<State> {
    Detach detach;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Detach d)
        : Port<State>(s, c, t, {}), detach(d) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t object_handle() const { return this->gp[eax]; }
    std::uint32_t sound_block() const { return this->gp[esi]; }

    std::uint32_t compute_entry_index_x3(std::uint32_t handle) {
        std::uint32_t idx = this->flags.logic(handle & logic::handle_index_mask, 4);
        idx = idx + idx * 2u;
        this->gp[ecx] = idx;
        return idx;
    }

    void push_esi() { this->push(0x117578u, this->gp[esi]); }

    std::uint32_t resolve_sound_block(std::uint32_t object_ptr, std::uint16_t raw_off) {
        const std::uint32_t sext = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(raw_off)));
        this->gp[esi] = this->flags.plus(sext, object_ptr, 4);
        return this->gp[esi];
    }

    void push_edi() { this->push(0x117582u, this->gp[edi]); }

    bool is_invalid_datum(std::uint32_t datum) {
        this->flags.minus(datum, logic::invalid_datum, 4);
        return this->flags.zf;
    }

    void call_detach(std::uint32_t target) {
        this->call(0x11758bu, 0x117590u, target, detach);
    }

    void pop_edi() { this->gp[edi] = this->pop(0x117590u); }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == table_ptr_read || a == table_data_read) this->gp[edx] = value;
        else if (a == header_object_read) this->gp[ecx] = value;
        else if (a == sound_block_offset_read)
            this->gp[esi] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(value))));
        else if (a == sound_datum_read) this->gp[edi] = value;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void finish() {
        this->gp[esi] = this->pop(0x117597u);
        this->ret(0x117598u, 0u);
        this->publish(0x117598u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::object_looping_sound_stop::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Detach>
bool bridge(State &s, Reference reference, Detach detach) {
    return run_owner(s, 0x117560u, 0x117598u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Detach>(v, c, t, detach);
        });
}
} // namespace halo2::native_object_looping_sound_stop_detail
