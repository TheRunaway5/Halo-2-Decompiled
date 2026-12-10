#pragma once
// Boundary adapter for renderer exposure/bloom state allocation and init, 1FB90
// (native_tu15_renderer_bloom_state_init_systems.hpp).
// ABI: void(void) (RET 0); calls direct run_166a80.
// HALO2_REFERENCE_RENDERER_BLOOM_STATE_INIT=1 restores the translated body.
// HALO2_VERIFY_RENDERER_BLOOM_STATE_INIT=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "rendering/renderer/native_tu15_renderer_bloom_state_init_systems.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_renderer_bloom_state_init_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_renderer_bloom_state_init;
using Access = logic::renderer_bloom_state_init::Access;
using Outcome = logic::renderer_bloom_state_init::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_RENDERER_BLOOM_STATE_INIT"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_RENDERER_BLOOM_STATE_INIT"); return v; }
enum Branch : unsigned { null_block, initialized_forward, initialized_backward, branch_count };
static_assert(unsigned(Outcome::initialized_backward) == Branch::initialized_backward);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Renderer bloom state init"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x1fb91u, 0x1fb96u, 0x1fba6u, 0x1fbb9u, 0x1fbc8u, 0x1fbd0u,
    0x1fbe1u, 0x1fbe3u, 0x1fbebu, 0x1fbf3u, 0x1fbfbu, 0x1fc03u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::scale_3f8_write) + 1u);

template<class State, class CrcChild> struct Adapter : Port<State> {
    CrcChild &crc_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, CrcChild &cc)
        : Port<State>(s, c, t, {}), crc_child(cc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    void push_local_slot() { this->push(0x1fb90u, this->gp[ecx]); }
    void push_esi() { this->push(0x1fb9cu, this->gp[esi]); }

    std::uint32_t compute_block(std::uint32_t offset, std::uint32_t base) {
        this->gp[esi] = offset + base;
        return this->gp[esi];
    }

    std::uint32_t advance_offset(std::uint32_t offset) {
        this->gp[eax] = this->flags.plus(offset, logic::block_size_bytes, 4);
        return this->gp[eax];
    }

    void push_edi() { this->push(0x1fba5u, this->gp[edi]); }

    void prepare_crc_call() {
        this->push(0x1fbabu, logic::bump_crc_global);
        this->gp[edi] = logic::crc_input_len;
        this->gp[eax] = this->gp[esp] + 0xcu;
    }

    std::uint32_t local_size_addr() const { return this->gp[esp] + 0xcu; }

    void call_crc32() {
        this->call(0x1fbc1u, 0x1fbc6u, logic::crc32_update_target, crc_child);
    }

    bool test_block_nonnull(std::uint32_t block) {
        this->flags.logic(block & block, 4);
        return !this->flags.zf;
    }

    bool direction_backward() const { return (this->s.other_flags & 1024u) != 0u; }

    std::uint32_t begin_block_zero(std::uint32_t block) {
        auto &gp = this->gp;
        gp[ecx] = logic::block_size_dwords;
        gp[eax] = this->flags.logic(gp[eax] ^ gp[eax], 4);
        gp[edi] = block;
        return block;
    }

    void step_stosd(std::uint32_t next_edi, std::uint32_t next_ecx) {
        this->gp[edi] = next_edi;
        this->gp[ecx] = next_ecx;
    }

    void finish() {
        this->gp[edi] = this->pop(0x1fc0bu);
        this->gp[esi] = this->pop(0x1fc0cu);
        this->gp[ecx] = this->pop(0x1fc0du);
        this->ret(0x1fc0eu, 0u);
        this->publish(0x1fc0eu);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::bump_offset_read) this->gp[eax] = v;
        else if (a == Access::bump_base_read) this->gp[ecx] = v;
        else if (a == Access::unit_one_read) this->s.xmm[0] = _mm_set_ss(std::bit_cast<float>(v));
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::renderer_bloom_state_init::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class CrcChild>
bool bridge(State &s, Reference reference, CrcChild crc_child) {
    return run_owner(s, 0x1fb90u, 0x1fc0eu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, CrcChild>(v, c, t, crc_child);
        });
}
} // namespace halo2::native_renderer_bloom_state_init_detail
