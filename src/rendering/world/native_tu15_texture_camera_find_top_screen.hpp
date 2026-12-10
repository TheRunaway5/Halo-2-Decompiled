#pragma once
// Boundary adapter for texture camera find top screen (23590B).
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "rendering/world/native_tu15_texture_camera_find_top_screen_systems.hpp"
#include <atomic>
#include <cstdint>

namespace halo2::native_texture_camera_find_top_screen_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_texture_camera_find_top_screen;
using Access = logic::Access;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_TEXTURE_CAMERA_FIND_TOP_SCREEN"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_TEXTURE_CAMERA_FIND_TOP_SCREEN"); return v; }

enum Branch : unsigned { walk_single, walk_multi, root_active, root_inactive, branch_count };

inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Texture camera find top screen"}; return v; }

inline constexpr std::uint32_t sites[]{ 0x23590bu, 0x235912u, 0x235923u };
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::root_state_read) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, unsigned, std::uint32_t v) {
        if (a == Access::first_next_read) this->gp[Register::eax] = v;
        else if (a == Access::loop_next_read) this->gp[Register::ecx] = v;
    }

    std::uint32_t root_screen() const { return this->gp[Register::edx]; }
    bool ptr_nonzero(std::uint32_t p) {
        this->flags.logic(p & p, 4);
        return !this->flags.zf;
    }
    std::uint32_t advance_eax(std::uint32_t nxt) {
        this->gp[Register::eax] = nxt;
        return nxt;
    }
    bool state_is_zero(std::uint32_t st) {
        this->flags.minus(st, 0u, 4);
        return this->flags.zf;
    }
    void set_eax_root(std::uint32_t root) { this->gp[Register::eax] = root; }
    void return_result() {
        this->ret(0x23592bu, 0u);
        this->publish(0x23592bu);
    }
    void mark_walk_single() { this->reached(Branch::walk_single); }
    void mark_walk_multi() { this->reached(Branch::walk_multi); }
    void mark_root_active() { this->reached(Branch::root_active); }
    void mark_root_inactive() { this->reached(Branch::root_inactive); }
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

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x23590bu, 0x23592bu, reference_mode(), verify_mode(), coverage(), summary(), reference,
                     [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}

} // namespace halo2::native_texture_camera_find_top_screen_detail
