#pragma once
// Boundary adapter for sound chunk ensure-ready helper, 21F260
// (native_tu15_sound_chunk_ensure_ready_systems.hpp).
// ABI: stdcall(sound_tag_datum, chunk_ptr, request_flags) -> EAX = status_mask (RET 12).
// Calls 0x21F420 (load chunk) and 0x2DBF74 (spin yield) via per-unit child callbacks.
// HALO2_REFERENCE_SOUND_CHUNK_ENSURE_READY=1 restores the translated body.
// HALO2_VERIFY_SOUND_CHUNK_ENSURE_READY=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_chunk_ensure_ready_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_chunk_ensure_ready_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_chunk_ensure_ready;
using Access = logic::sound_chunk_ensure_ready::Access;
using Outcome = logic::sound_chunk_ensure_ready::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_CHUNK_ENSURE_READY"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_CHUNK_ENSURE_READY"); return v; }
enum Branch : unsigned {
    missing_no_load,
    missing_after_load,
    pending_unpinned,
    pending_pinned,
    ready_already_used,
    ready_marked_used,
    loaded_then_ready,
    wait_already_ready,
    wait_ready_on_recheck,
    wait_spun_ready,
    branch_count,
};
static_assert(unsigned(Outcome::wait_spun_ready) == Branch::wait_spun_ready);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound chunk ensure ready"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x21f263u, 0x21f26au, 0x21f26eu, 0x21f283u, 0x21f287u, 0x21f28bu, 0x21f291u,
    0x21f2a8u, 0x21f2acu, 0x21f2b0u, 0x21f2b4u, 0x21f2c4u, 0x21f2cau, 0x21f2cdu,
    0x21f2d0u, 0x21f2d3u, 0x21f2d7u, 0x21f2dau, 0x21f2dfu, 0x21f2f2u, 0x21f2f9u,
    0x21f305u, 0x21f30cu, 0x21f310u, 0x21f317u, 0x21f31eu, 0x21f322u, 0x21f32au,
    0x21f332u, 0x21f332u, 0x21f33du,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::final_cache_datum_check) + 1u);

template<class State, class LoadChild, class SpinChild> struct Adapter : Port<State> {
    LoadChild &load_child;
    SpinChild &spin_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, LoadChild &lc, SpinChild &sc)
        : Port<State>(s, c, t, {}), load_child(lc), spin_child(sc) {}

    std::uint32_t instruction(Access a, std::uint32_t) { return sites[unsigned(a)]; }

    void enter_frame() {
        this->gp[esp] = this->flags.minus(this->gp[esp], 8u, 4);
    }

    std::uint32_t req_flags_addr_pre_push() const { return this->gp[esp] + 0x14u; }

    void push_callee_saved() {
        this->push(0x21f267u, this->gp[ebx]);
        this->push(0x21f268u, this->gp[esi]);
        this->push(0x21f269u, this->gp[edi]);
    }

    std::uint32_t local_pin_addr() const { return this->gp[esp] + 0x0fu; }
    std::uint32_t local_result_addr() const { return this->gp[esp] + 0x10u; }
    std::uint32_t tag_datum_arg_addr() const { return this->gp[esp] + 0x18u; }
    std::uint32_t chunk_arg_addr() const { return this->gp[esp] + 0x1cu; }
    std::uint32_t local_wait_addr() const { return this->gp[esp] + 0x20u; }

    bool decode_flags_and_cmp(std::uint32_t req_flags, std::uint32_t init_datum,
                              std::uint8_t &wait_req, std::uint8_t &pin_req) {
        auto &gp = this->gp;
        gp[ebx] = req_flags;
        gp[ebx] = this->flags.right(gp[ebx], 2u, 4, false);
        set_low_byte(gp[ecx], req_flags & 0xffu);
        gp[edx] = this->flags.logic(gp[edx] ^ gp[edx], 4);
        set_low_byte(gp[ecx], this->flags.logic((gp[ecx] & 0xffu) & 1u, 1));
        set_low_byte(gp[ebx], this->flags.logic((gp[ebx] & 0xffu) & 1u, 1));
        this->flags.minus(init_datum, logic::invalid_datum, 4);
        wait_req = static_cast<std::uint8_t>(gp[ecx] & 0xffu);
        pin_req = static_cast<std::uint8_t>(gp[ebx] & 0xffu);
        return this->flags.zf;
    }

    bool cmp_invalid_datum(std::uint32_t datum) {
        this->flags.minus(datum, logic::invalid_datum, 4);
        return this->flags.zf;
    }

    bool test_load_flag(std::uint32_t req_flags) {
        this->gp[eax] = this->flags.right(req_flags, 1u, 4, false);
        this->flags.logic((this->gp[eax] & 0xffu) & 1u, 1);
        return !this->flags.zf;
    }

    void call_load_chunk(std::uint32_t tag_datum, std::uint32_t chunk) {
        this->push(0x21f2a0u, tag_datum);
        this->gp[ebx] = chunk;
        this->call(0x21f2a3u, 0x21f2a8u, logic::load_chunk_target, load_child);
    }

    std::uint32_t compute_lru_triple(std::uint32_t datum) {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(datum & 0xffffu, 4);
        gp[esi] = gp[eax] + gp[eax] * 2u;
        return gp[esi];
    }

    void push_ebp() { this->push(0x21f2c9u, this->gp[ebp]); }

    std::uint32_t compute_entry_ptr(std::uint32_t datum, std::uint32_t entries_data) {
        auto &gp = this->gp;
        gp[esi] = this->flags.logic(datum & 0xffffu, 4);
        gp[esi] = this->flags.shift(gp[esi], 4u, 4);
        gp[esi] = this->flags.plus(gp[esi], entries_data, 4);
        return gp[esi];
    }

    bool test_wait_and_pop_ebp(std::uint8_t wait_req) {
        this->flags.logic(wait_req & wait_req, 1);
        this->gp[ebp] = this->pop(0x21f2efu);
        return !this->flags.zf;
    }

    bool test_byte_nonzero(std::uint8_t v) {
        this->flags.logic(v & v, 1);
        return !this->flags.zf;
    }

    void call_spin_yield() {
        this->call(0x21f300u, 0x21f305u, logic::spin_yield_target, spin_child);
    }

    std::uint32_t inc_byte(std::uint32_t cur) {
        return this->flags.increment(cur & 0xffu, 1, false);
    }

    std::uint32_t or_pinned(std::uint32_t result) {
        this->gp[edx] = this->flags.logic(result | logic::status_pinned_bit, 4);
        return this->gp[edx];
    }

    template<class Mem>
    void finish_after_body(Mem &memory, std::uint32_t chunk, std::uint32_t result) {
        auto &gp = this->gp;
        this->flags.logic((result & 0xffu) & static_cast<std::uint8_t>(logic::status_ready_bit), 1);
        bool set_pending = false;
        if (this->flags.zf) {
            const std::uint32_t cur_datum = memory.load32(
                Access::final_cache_datum_check,
                logic::at(chunk, offsetof(logic::SoundChunkLayout, cache_datum)));
            this->flags.minus(cur_datum, logic::invalid_datum, 4);
            set_pending = !this->flags.zf;
        }

        if (set_pending) {
            gp[edi] = this->pop(0x21f343u);
            gp[edx] = this->flags.logic(result | logic::status_pending_bit, 4);
            gp[esi] = this->pop(0x21f347u);
            gp[eax] = gp[edx];
            gp[ebx] = this->pop(0x21f34au);
            gp[esp] = this->flags.plus(gp[esp], 8u, 4);
            this->ret(0x21f34eu, 12u);
            this->publish(0x21f34eu);
        } else {
            gp[edi] = this->pop(0x21f351u);
            gp[edx] = this->flags.logic(result & logic::status_clear_pending_mask, 4);
            gp[esi] = this->pop(0x21f355u);
            gp[eax] = gp[edx];
            gp[ebx] = this->pop(0x21f358u);
            gp[esp] = this->flags.plus(gp[esp], 8u, 4);
            this->ret(0x21f35cu, 12u);
            this->publish(0x21f35cu);
        }
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        using enum Access;
        switch (a) {
        case request_flags_arg:
        case cache_datum_check:
        case cache_manager_ptr:
        case current_stamp_read:
        case cache_entries_ptr:
            gp[eax] = v;
            break;
        case chunk_ptr_arg:
            gp[edi] = v;
            break;
        case initial_cache_datum:
        case tag_datum_arg:
        case cache_datum_for_entry:
            gp[esi] = v;
            break;
        case local_wait_reload:
            set_low_byte(gp[ecx], v);
            break;
        case local_pin_reload:
            set_low_byte(gp[ebx], v);
            break;
        case local_result_reload_after_load:
        case local_result_reload_after_spin:
        case local_result_ready_reload:
            gp[edx] = v;
            break;
        case lru_array_ptr:
        case lru_data_ptr:
        case cache_entries_data_ptr:
            gp[ebp] = v;
            break;
        case wait_ready_first:
        case wait_ready_recheck:
        case wait_ready_after_spin:
        case ready_check:
        case was_used_read:
            set_low_byte(gp[eax], v);
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_chunk_ensure_ready::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class LoadChild, class SpinChild>
bool bridge(State &s, Reference reference, LoadChild load_child, SpinChild spin_child) {
    return run_owner(s, 0x21f260u, 0x21f35cu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, LoadChild, SpinChild>(v, c, t, load_child, spin_child);
        });
}
} // namespace halo2::native_sound_chunk_ensure_ready_detail
