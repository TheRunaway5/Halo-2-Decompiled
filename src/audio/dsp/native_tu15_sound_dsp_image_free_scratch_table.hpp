#pragma once
// Boundary adapter for sound DSP image free scratch table (38DD26).
#include "audio/dsp/native_tu15_sound_dsp_image_free_scratch_table_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <atomic>
#include <cstdint>

namespace halo2::native_sound_dsp_image_free_scratch_table_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_sound_dsp_image_free_scratch_table;
using Access = logic::Access;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_DSP_IMAGE_FREE_SCRATCH_TABLE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_DSP_IMAGE_FREE_SCRATCH_TABLE"); return v; }

enum Branch : unsigned { va_null, size_zero, unlocked_va_cleared, unlocked_and_freed, branch_count };

inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound DSP image free scratch table"}; return v; }

inline constexpr std::uint32_t sites[]{ 0x38dd29u, 0x38dd30u, 0x38dd3bu, 0x38dd41u, 0x38dd4eu, 0x38dd4eu };
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::va_zero_write) + 1u);

template<class State, class FreeChild, class Dispatch>
struct Adapter : Port<State> {
    FreeChild &free_child;
    Dispatch &dispatch;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, FreeChild &fc, Dispatch &d)
        : Port<State>(s, c, t, {}), free_child(fc), dispatch(d) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, unsigned, std::uint32_t v) {
        if (a == Access::va_read) this->gp[Register::ecx] = v;
        else if (a == Access::size_read || a == Access::va_reload) this->gp[Register::eax] = v;
    }

    std::uint32_t prologue() {
        auto &gp = this->gp;
        this->push(0x38dd26u, gp[Register::esi]);
        gp[Register::esi] = gp[Register::ecx];
        return gp[Register::esi];
    }
    bool ptr_nonzero(std::uint32_t p) { this->flags.logic(p & p, 4); return !this->flags.zf; }
    void push_unlock_args(std::uint32_t sz, std::uint32_t va) {
        this->push(0x38dd37u, 1u);
        this->push(0x38dd39u, sz);
        this->push(0x38dd3au, va);
    }
    void call_unlock(std::uint32_t fn) {
        this->call(0x38dd3bu, 0x38dd41u, fn, [&](State &v) { dispatch(v, fn, 0x38dd3bu, false); });
    }
    void call_free_pool(std::uint32_t va) {
        this->push(0x38dd48u, va);
        this->call(0x38dd49u, 0x38dd4eu, logic::free_pool_target, free_child);
    }
    std::uint32_t and_zero(std::uint32_t v) { return this->flags.logic(v & 0u, 4); }
    void epilogue_and_return() {
        this->gp[Register::esi] = this->pop(0x38dd52u);
        this->ret(0x38dd53u, 0u);
        this->publish(0x38dd53u);
    }
    void mark_va_null() { this->reached(Branch::va_null); }
    void mark_size_zero() { this->reached(Branch::size_zero); }
    void mark_unlocked_va_cleared() { this->reached(Branch::unlocked_va_cleared); }
    void mark_unlocked_and_freed() { this->reached(Branch::unlocked_and_freed); }
    using Port<State>::read;
    template<unsigned N, class A>
    std::uint32_t read(A a, std::uint32_t addr) {
        const auto v = Port<State>::read(this->instruction(a, addr), addr, N);
        if constexpr (requires(Adapter &self) { self.loaded(a, addr, N, v); }) this->loaded(a, addr, N, v);
        return v;
    }
    template<unsigned N, class A>
    void write(A a, std::uint32_t addr, std::uint32_t val) {
        Port<State>::store(this->instruction(a, addr), addr, N, val);
    }
    void run() {
        logic::Runtime::run(*this);
    }
};

template<class State, class Reference, class FreeChild, class Dispatch>
bool bridge(State &s, Reference reference, FreeChild free_child, Dispatch dispatch) {
    return run_owner(s, 0x38dd26u, 0x38dd53u, reference_mode(), verify_mode(), coverage(), summary(), reference,
                     [&](State &v, std::uint32_t *c, Trace<State> *t) {
                         return Adapter<State, FreeChild, Dispatch>(v, c, t, free_child, dispatch);
                     });
}

} // namespace halo2::native_sound_dsp_image_free_scratch_table_detail
