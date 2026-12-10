#pragma once
// Boundary adapter for sound DMA descriptor allocator, 38E71C
// (native_tu15_sound_dma_descriptor_alloc_systems.hpp).
// ABI: [ESP+4]=desc_ptr, [ESP+8]=align, [ESP+12]=protect (RET 12); returns HRESULT in EAX.
// HALO2_REFERENCE_SOUND_DMA_DESCRIPTOR_ALLOC=1 restores the translated body.
// HALO2_VERIFY_SOUND_DMA_DESCRIPTOR_ALLOC=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_dma_descriptor_alloc_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_dma_descriptor_alloc_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_dma_descriptor_alloc;
using Access = logic::sound_dma_descriptor_alloc::Access;
using Outcome = logic::sound_dma_descriptor_alloc::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_DMA_DESCRIPTOR_ALLOC"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_DMA_DESCRIPTOR_ALLOC"); return v; }
enum Branch : unsigned {
    alloc_failed,
    allocated_mapped,
    branch_count
};
static_assert(unsigned(Outcome::allocated_mapped) == Branch::allocated_mapped);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound DMA descriptor alloc"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x38e71eu, 0x38e724u, 0x38e728u, 0x38e72cu, 0x38e746u, 0x38e74bu, 0x38e751u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::desc_phys_write) + 1u);

template<class State, class Dispatch, class AllocChild> struct Adapter : Port<State> {
    Dispatch &dispatch;
    AllocChild &alloc_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d, AllocChild &ac)
        : Port<State>(s, c, t, {}), dispatch(d), alloc_child(ac) {}

    std::uint32_t instruction(Access a, std::uint32_t) { return sites[unsigned(a)]; }
    std::uint32_t esp_offset(std::uint32_t off) const { return this->gp[esp] + off; }

    void push_esi_edi() {
        this->push(0x38e71cu, this->gp[esi]);
        this->push(0x38e71du, this->gp[edi]);
    }

    void push_zero_fill() { this->push(0x38e722u, logic::zero_fill_arg); }
    void push_protect(std::uint32_t v) { this->push(0x38e724u, v); }
    void push_align(std::uint32_t v) { this->push(0x38e728u, v); }
    void push_size(std::uint32_t v) { this->push(0x38e72cu, v); }

    std::uint32_t call_dma_alloc(std::uint32_t &live_desc) {
        this->call(0x38e72fu, 0x38e734u, logic::dma_alloc_target, alloc_child);
        live_desc = this->gp[edi];
        return this->gp[eax];
    }

    bool eval_hresult(std::uint32_t virt) {
        auto &gp = this->gp;
        gp[esi] = virt;
        gp[esi] = this->flags.minus(0u, gp[esi], 4);
        gp[esi] = this->flags.borrow(gp[esi], gp[esi], 4);
        gp[esi] = this->flags.logic(gp[esi] & logic::hresult_mask, 4);
        gp[esi] = this->flags.plus(gp[esi], logic::hresult_out_of_memory, 4);
        return !this->flags.sf;
    }

    void push_virt_addr(std::uint32_t virt) { this->push(0x38e74au, virt); }

    std::uint32_t call_mm_phys(std::uint32_t target, std::uint32_t &live_desc) {
        auto child = [&](State &v) { dispatch(v, target, 0x38e74bu, false); };
        this->call(0x38e74bu, 0x38e751u, target, child);
        live_desc = this->gp[edi];
        return this->gp[eax];
    }

    void epilogue() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0x38e754u);
        gp[eax] = gp[esi];
        gp[esi] = this->pop(0x38e757u);
        this->ret(0x38e758u, logic::stack_cleanup_bytes);
        this->publish(0x38e758u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::desc_ptr_arg) this->gp[edi] = v;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_dma_descriptor_alloc::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Dispatch, class AllocChild>
bool bridge(State &s, Reference reference, Dispatch dispatch, AllocChild alloc_child) {
    return run_owner(s, 0x38e71cu, 0x38e758u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Dispatch, AllocChild>(v, c, t, dispatch, alloc_child);
        });
}
} // namespace halo2::native_sound_dma_descriptor_alloc_detail
