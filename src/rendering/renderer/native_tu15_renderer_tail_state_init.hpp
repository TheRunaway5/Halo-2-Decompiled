#pragma once
// Boundary adapter for renderer tail state block allocation and init, 20E90
// (native_tu15_renderer_tail_state_init_systems.hpp).
// ABI: void(void) (RET 0); calls direct run_166a80.
// HALO2_REFERENCE_RENDERER_TAIL_STATE_INIT=1 restores the translated body.
// HALO2_VERIFY_RENDERER_TAIL_STATE_INIT=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "rendering/renderer/native_tu15_renderer_tail_state_init_systems.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_renderer_tail_state_init_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_renderer_tail_state_init;
using Access = logic::renderer_tail_state_init::Access;
using Outcome = logic::renderer_tail_state_init::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_RENDERER_TAIL_STATE_INIT"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_RENDERER_TAIL_STATE_INIT"); return v; }
enum Branch : unsigned { initialized, branch_count };
static_assert(unsigned(Outcome::initialized) == Branch::initialized);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Renderer tail state init"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x20e91u, 0x20e96u, 0x20ea4u, 0x20eb7u, 0x20ec4u, 0x20ecfu, 0x20ed5u, 0x20ed7u,
    0x20edau, 0x20edfu, 0x20ee4u, 0x20ee9u, 0x20eeeu, 0x20ef3u, 0x20ef7u, 0x20efau,
    0x20effu, 0x20f04u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::flag_1a_write) + 1u);

template<class State, class CrcChild> struct Adapter : Port<State> {
    CrcChild &crc_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, CrcChild &cc)
        : Port<State>(s, c, t, {}), crc_child(cc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    void push_local_slot() { this->push(0x20e90u, this->gp[ecx]); }
    void push_esi() { this->push(0x20e9cu, this->gp[esi]); }

    std::uint32_t compute_block(std::uint32_t offset, std::uint32_t base) {
        this->gp[esi] = offset + base;
        return this->gp[esi];
    }

    std::uint32_t advance_offset(std::uint32_t offset) {
        this->gp[eax] = this->flags.plus(offset, logic::block_size_bytes, 4);
        return this->gp[eax];
    }

    void push_edi() { this->push(0x20ea3u, this->gp[edi]); }

    void prepare_crc_call() {
        this->push(0x20ea9u, logic::bump_crc_global);
        this->gp[edi] = logic::crc_input_len;
        this->gp[eax] = this->gp[esp] + 0xcu;
    }

    std::uint32_t local_size_addr() const { return this->gp[esp] + 0xcu; }

    void call_crc32() {
        this->call(0x20ebfu, 0x20ec4u, logic::crc32_update_target, crc_child);
    }

    void clear_al_pop_edi() {
        set_low_byte(this->gp[eax], this->flags.logic((this->gp[eax] & 0xffu) ^ (this->gp[eax] & 0xffu), 1));
        this->gp[edi] = this->pop(0x20eceu);
    }

    void finish() {
        this->gp[esi] = this->pop(0x20f07u);
        this->gp[ecx] = this->pop(0x20f08u);
        this->ret(0x20f09u, 0u);
        this->publish(0x20f09u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::bump_offset_read) this->gp[eax] = v;
        else if (a == Access::bump_base_read) this->gp[ecx] = v;
        else if (a == Access::default_scalar_read) this->s.xmm[0] = _mm_set_ss(std::bit_cast<float>(v));
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::renderer_tail_state_init::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class CrcChild>
bool bridge(State &s, Reference reference, CrcChild crc_child) {
    return run_owner(s, 0x20e90u, 0x20f09u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, CrcChild>(v, c, t, crc_child);
        });
}
} // namespace halo2::native_renderer_tail_state_init_detail
