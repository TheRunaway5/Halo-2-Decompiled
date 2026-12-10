#pragma once
// Boundary adapter for unit speech lipsync dispatcher, 18F810
// (native_tu15_unit_speech_lipsync_dispatch_systems.hpp).
// ABI: [ESP+4] = unit_handle, [ESP+8] = sound_tag_datum,
//      [ESP+0xC] = perm_entry_ptr, [ESP+0x10] = playback_time -> RET 16.
// HALO2_REFERENCE_UNIT_SPEECH_LIPSYNC_DISPATCH=1 restores the translated body.
// HALO2_VERIFY_UNIT_SPEECH_LIPSYNC_DISPATCH=1 records the native run and replays
// the unmodified translated body against it.
#include "campaign/ai/native_tu15_unit_speech_lipsync_dispatch_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>

namespace halo2::native_unit_speech_lipsync_dispatch_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_unit_speech_lipsync_dispatch;
using Access = logic::unit_speech_lipsync_dispatch::Access;
using Outcome = logic::unit_speech_lipsync_dispatch::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_UNIT_SPEECH_LIPSYNC_DISPATCH"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_UNIT_SPEECH_LIPSYNC_DISPATCH"); return v; }
enum Branch : unsigned {
    empty_chunk,
    lipsync_disabled,
    not_unit_type,
    dispatched_lipsync,
    branch_count,
};
static_assert(unsigned(Outcome::dispatched_lipsync) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Unit speech lipsync dispatch"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x18f810u, // tag_instances_read
    0x18f81bu, // arg_sound_datum_read
    0x18f829u, // sound_def_read
    0x18f82du, // extra_info_idx_read
    0x18f831u, // sound_gestalt_read
    0x18f83au, // extra_infos_ptr_read
    0x18f83fu, // extra_info_block_read
    0x18f843u, // arg_perm_entry_read
    0x18f847u, // perm_chunk_idx_read
    0x18f84bu, // chunks_ptr_read
    0x18f851u, // chunk_size_read
    0x18f85bu, // lipsync_globals_read
    0x18f861u, // lipsync_enabled_read
    0x18f868u, // arg_unit_handle_check_read
    0x18f877u, // arg_playback_time_read
    0x18f87bu, // data_base_ptr_read
    0x18f87eu, // chunk_offset_read
    0x18f887u, // arg_unit_handle_call_read
    0x18f88eu, // local_desc_ptr_write
    0x18f892u, // local_desc_size_write
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::local_desc_size_write) + 1u);

template<class State, class Route, class ApplyLipsync> struct Adapter : Port<State> {
    Route &route;
    ApplyLipsync &apply_lipsync;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r, ApplyLipsync &al)
        : Port<State>(s, c, t, {}), route(r), apply_lipsync(al) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t d) const { return this->gp[esp] + d; }

    void open_frame_and_save_ebx_ebp() {
        this->gp[esp] = this->flags.minus(this->gp[esp], logic::stack_frame_bytes, 4);
        this->push(0x18f819u, this->gp[ebx]);
        this->push(0x18f81au, this->gp[ebp]);
    }

    std::uint32_t compute_tag_offset(std::uint32_t datum, std::uint32_t mask, std::uint32_t shift) {
        std::uint32_t idx = this->flags.logic(datum & mask, 4);
        idx = this->flags.shift(idx, shift, 4);
        this->gp[eax] = idx;
        return idx;
    }

    std::uint32_t scale_extra_info_index(std::uint16_t idx16, std::uint32_t stride) {
        const std::uint32_t idx = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(idx16)));
        this->gp[eax] = this->flags.product(idx, stride);
        return this->gp[eax];
    }

    void push_esi_edi() {
        this->push(0x18f83du, this->gp[esi]);
        this->push(0x18f83eu, this->gp[edi]);
    }

    std::uint32_t shift_chunk_index(std::uint8_t idx8, std::uint32_t shift) {
        const std::uint32_t idx = std::uint32_t(std::int32_t(std::bit_cast<std::int8_t>(idx8)));
        this->gp[esi] = this->flags.shift(idx, shift, 4);
        return this->gp[esi];
    }

    std::uint32_t finish_chunk_ptr_and_test_size(std::uint32_t chunks, std::uint32_t chunk_off, std::uint32_t size) {
        this->gp[esi] = this->flags.plus(chunk_off, chunks, 4);
        this->flags.logic(size & size, 4);
        return this->gp[esi];
    }

    bool is_positive_dword() const { return !this->flags.zf && (this->flags.sf == this->flags.of); }

    bool is_byte_nonzero(std::uint8_t b) {
        this->flags.logic(b & b, 1);
        return !this->flags.zf;
    }

    bool check_object_is_unit(std::uint32_t unit_h, std::uint32_t mask, std::uint32_t target) {
        this->gp[eax] = unit_h;
        this->push(0x18f86cu, mask);
        this->call_routed(route, 0x18f86eu, 0x18f873u, target);
        this->flags.logic(this->gp[eax] & this->gp[eax], 4);
        return !this->flags.zf;
    }

    void push_playback_and_desc_ptr(std::uint32_t playback_time) {
        this->push(0x18f881u, playback_time);
        this->gp[ecx] = this->gp[esp] + 0x14u;
        this->push(0x18f886u, this->gp[ecx]);
    }

    std::uint32_t sum_data_ptr_and_push_datum(std::uint32_t data_base, std::uint32_t data_off, std::uint32_t sound_datum) {
        this->gp[edx] = this->flags.plus(data_base, data_off, 4);
        this->push(0x18f88du, sound_datum);
        return this->gp[edx];
    }

    void call_apply_lipsync(std::uint32_t unit_h) {
        this->gp[ecx] = unit_h;
        this->call(0x18f896u, 0x18f89bu, 0x110b60u, apply_lipsync);
    }

    void finish() {
        this->gp[edi] = this->pop(0x18f89bu);
        this->gp[esi] = this->pop(0x18f89cu);
        this->gp[ebp] = this->pop(0x18f89du);
        this->gp[ebx] = this->pop(0x18f89eu);
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::stack_frame_bytes, 4);
        this->ret(0x18f8a2u, logic::ret_pop_bytes);
        this->publish(0x18f8a2u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == tag_instances_read || a == sound_gestalt_read || a == chunks_ptr_read ||
            a == lipsync_globals_read || a == arg_unit_handle_call_read)
            this->gp[ecx] = value;
        else if (a == arg_sound_datum_read) this->gp[ebp] = value;
        else if (a == sound_def_read || a == extra_infos_ptr_read || a == data_base_ptr_read) this->gp[edx] = value;
        else if (a == extra_info_idx_read)
            this->gp[eax] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(value))));
        else if (a == extra_info_block_read || a == chunk_offset_read) this->gp[edi] = value;
        else if (a == arg_perm_entry_read || a == arg_unit_handle_check_read || a == arg_playback_time_read)
            this->gp[eax] = value;
        else if (a == perm_chunk_idx_read)
            this->gp[esi] = std::uint32_t(std::int32_t(std::bit_cast<std::int8_t>(std::uint8_t(value))));
        else if (a == chunk_size_read) this->gp[ebx] = value;
        else if (a == lipsync_enabled_read) this->gp[eax] = (this->gp[eax] & ~0xffu) | (value & 0xffu);
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::unit_speech_lipsync_dispatch::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route, class ApplyLipsync>
bool bridge(State &s, Reference reference, Route route, ApplyLipsync apply_lipsync) {
    return run_owner(s, 0x18f810u, 0x18f8a2u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route, ApplyLipsync>(v, c, t, route, apply_lipsync); });
}
} // namespace halo2::native_unit_speech_lipsync_dispatch_detail
