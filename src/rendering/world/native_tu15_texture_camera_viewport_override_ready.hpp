#pragma once
// Boundary adapter for texture camera viewport override ready (14CD8D).
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "rendering/world/native_tu15_texture_camera_viewport_override_ready_systems.hpp"
#include <atomic>
#include <cstdint>

namespace halo2::native_texture_camera_viewport_override_ready_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_texture_camera_viewport_override_ready;
using Access = logic::Access;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_TEXTURE_CAMERA_VIEWPORT_OVERRIDE_READY"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_TEXTURE_CAMERA_VIEWPORT_OVERRIDE_READY"); return v; }

enum Branch : unsigned { blocked_by_screen, cooldown_active, override_ready, branch_count };

inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Texture camera viewport override ready"}; return v; }

inline constexpr std::uint32_t sites[]{ 0x14cd96u, 0x14cd9bu };
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::last_event_time_read) + 1u);

template<class State, class BlockChild>
struct Adapter : Port<State> {
    BlockChild &block_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, BlockChild &bc)
        : Port<State>(s, c, t, {}), block_child(bc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, unsigned, std::uint32_t v) {
        if (a == Access::current_time_read) this->gp[Register::eax] = v;
    }

    bool call_screen_blocks() {
        this->call(0x14cd8du, 0x14cd92u, logic::screen_blocks_target, block_child);
        this->flags.logic((this->gp[Register::eax] & 0xffu) & (this->gp[Register::eax] & 0xffu), 1);
        return !this->flags.zf;
    }
    bool cooldown_elapsed(std::uint32_t now, std::uint32_t prev) {
        this->gp[Register::eax] = this->flags.minus(now, prev, 4);
        this->flags.minus(this->gp[Register::eax], logic::cooldown_ms, 4);
        return !this->flags.cf;
    }
    void return_true() {
        auto &gp = this->gp;
        gp[Register::eax] = this->flags.logic(gp[Register::eax] ^ gp[Register::eax], 4);
        gp[Register::eax] = this->flags.increment(gp[Register::eax], 4, false);
        this->ret(0x14cdabu, 0u);
        this->publish(0x14cdabu);
    }
    void return_false() {
        auto &gp = this->gp;
        gp[Register::eax] = this->flags.logic(gp[Register::eax] ^ gp[Register::eax], 4);
        this->ret(0x14cdaeu, 0u);
        this->publish(0x14cdaeu);
    }
    void mark_blocked_by_screen() { this->reached(Branch::blocked_by_screen); }
    void mark_cooldown_active() { this->reached(Branch::cooldown_active); }
    void mark_override_ready() { this->reached(Branch::override_ready); }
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

template<class State, class Reference, class BlockChild>
bool bridge(State &s, Reference reference, BlockChild block_child) {
    return run_owner(s, 0x14cd8du, 0x14cdaeu, reference_mode(), verify_mode(), coverage(), summary(), reference,
                     [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, BlockChild>(v, c, t, block_child); });
}

} // namespace halo2::native_texture_camera_viewport_override_ready_detail
