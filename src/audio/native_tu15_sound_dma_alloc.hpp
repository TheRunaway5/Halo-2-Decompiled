#pragma once
// Boundary adapter for sound DMA contiguous buffer allocator, 3879CB
// (native_tu15_sound_dma_alloc_systems.hpp).
// ABI: [ESP+4]=size, [ESP+8]=align, [ESP+12]=protect, [ESP+16]=zero_fill (RET 16).
// HALO2_REFERENCE_SOUND_DMA_ALLOC=1 restores the translated body.
// HALO2_VERIFY_SOUND_DMA_ALLOC=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_dma_alloc_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_dma_alloc_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_dma_alloc;
using Access = logic::sound_dma_alloc::Access;
using Outcome = logic::sound_dma_alloc::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_DMA_ALLOC"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_DMA_ALLOC"); return v; }
enum Branch : unsigned {
    alloc_failed,
    allocated_no_zero,
    allocated_zeroed,
    branch_count
};
static_assert(unsigned(Outcome::allocated_zeroed) == Branch::allocated_zeroed);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound DMA alloc"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x3879ccu, 0x3879d0u, 0x3879d8u, 0x3879dcu, 0x3879e9u,
    0x3879efu, 0x3879f5u, 0x3879f5u, 0x3879f7u, 0x387a0au,
    0x387a11u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::zero_byte_write) + 1u);

template<class State, class Dispatch> struct Adapter : Port<State> {
    Dispatch &dispatch;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d)
        : Port<State>(s, c, t, {}), dispatch(d) {}

    std::uint32_t instruction(Access a, std::uint32_t) { return sites[unsigned(a)]; }
    std::uint32_t esp_offset(std::uint32_t off) const { return this->gp[esp] + off; }

    void push_esi() { this->push(0x3879cbu, this->gp[esi]); }
    void push_protect(std::uint32_t v) { this->push(0x3879ccu, v); }

    void push_align_bounds(std::uint32_t align) {
        this->push(0x3879d0u, align);
        this->push(0x3879d4u, logic::max_physical_addr_arg);
        this->push(0x3879d6u, logic::min_physical_addr_arg);
    }

    void push_size(std::uint32_t sz) { this->push(0x3879d8u, sz); }

    std::uint32_t call_mm_alloc(std::uint32_t target) {
        auto child = [&](State &v) { dispatch(v, target, 0x3879dcu, false); };
        this->call(0x3879dcu, 0x3879e2u, target, child);
        this->gp[esi] = this->gp[eax];
        return this->gp[esi];
    }

    bool test_ptr_nonzero(std::uint32_t ptr) {
        this->flags.logic(ptr & ptr, 4);
        return !this->flags.zf;
    }

    void push_query_ptr(std::uint32_t ptr) { this->push(0x3879e8u, ptr); }

    std::uint32_t call_mm_size(std::uint32_t target, std::uint32_t &live_ptr) {
        auto child = [&](State &v) { dispatch(v, target, 0x3879e9u, false); };
        this->call(0x3879e9u, 0x3879efu, target, child);
        live_ptr = this->gp[esi];
        return this->gp[eax];
    }

    std::uint32_t add_counter(std::uint32_t prev, std::uint32_t sz) {
        return this->flags.plus(prev, sz, 4);
    }

    bool test_zero_flag(std::uint32_t flag_val) {
        this->flags.minus(flag_val, 0u, 4);
        return !this->flags.zf;
    }

    std::uint32_t begin_zero_fill(std::uint32_t sz, std::uint32_t ptr, std::uint32_t &dwords) {
        auto &gp = this->gp;
        gp[ecx] = sz;
        gp[edx] = sz;
        this->push(0x387a02u, gp[edi]);
        gp[ecx] = this->flags.right(gp[ecx], 2u, 4, false);
        gp[eax] = this->flags.logic(0u, 4);
        gp[edi] = ptr;
        dwords = gp[ecx];
        return gp[edi];
    }

    std::uint32_t dword_step() const { return (this->s.other_flags & 0x400u) ? 0xfffffffcu : 4u; }
    std::uint32_t byte_step() const { return (this->s.other_flags & 0x400u) ? 0xffffffffu : 1u; }

    void step_rep_dword(std::uint32_t next_edi) {
        this->gp[edi] = next_edi;
        --this->gp[ecx];
    }

    std::uint32_t begin_tail_bytes(std::uint32_t sz) {
        this->gp[ecx] = sz;
        this->gp[ecx] = this->flags.logic(this->gp[ecx] & 3u, 4);
        return this->gp[ecx];
    }

    void step_rep_byte(std::uint32_t next_edi) {
        this->gp[edi] = next_edi;
        --this->gp[ecx];
    }

    void pop_edi() { this->gp[edi] = this->pop(0x387a13u); }

    void epilogue(std::uint32_t ret_ptr) {
        this->gp[eax] = ret_ptr;
        this->gp[esi] = this->pop(0x387a16u);
        this->ret(0x387a17u, logic::stack_cleanup_bytes);
        this->publish(0x387a17u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::counter_ptr_read) this->gp[edx] = v;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_dma_alloc::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Dispatch>
bool bridge(State &s, Reference reference, Dispatch dispatch) {
    return run_owner(s, 0x3879cbu, 0x387a17u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Dispatch>(v, c, t, dispatch); });
}
} // namespace halo2::native_sound_dma_alloc_detail
