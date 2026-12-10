#pragma once
// Boundary adapter for texture camera screen blocks viewport (14CD61).
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "rendering/world/native_tu15_texture_camera_screen_blocks_viewport_systems.hpp"
#include <atomic>
#include <cstdint>

namespace halo2::native_texture_camera_screen_blocks_viewport_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_texture_camera_screen_blocks_viewport;
using Access = logic::Access;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_TEXTURE_CAMERA_SCREEN_BLOCKS_VIEWPORT"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_TEXTURE_CAMERA_SCREEN_BLOCKS_VIEWPORT"); return v; }

enum Branch : unsigned { ui_inactive, not_main_menu, screen_6, screen_9, screen_other, branch_count };

inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Texture camera screen blocks viewport"}; return v; }

inline constexpr std::uint32_t sites[]{ 0x14cd6du, 0x14cd72u };
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::game_mode_read) + 1u);

template<class State, class ScreenChild, class Dispatch>
struct Adapter : Port<State> {
    ScreenChild &screen_child;
    Dispatch &dispatch;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, ScreenChild &sc, Dispatch &d)
        : Port<State>(s, c, t, {}), screen_child(sc), dispatch(d) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, unsigned, std::uint32_t v) {
        if (a == Access::game_globals_ptr_read) this->gp[Register::eax] = v;
    }

    void prologue() {
        auto &gp = this->gp;
        this->push(0x14cd61u, gp[Register::ebx]);
        set_low_byte(gp[Register::ebx], this->flags.logic((gp[Register::ebx] & 0xffu) ^ (gp[Register::ebx] & 0xffu), 1));
    }
    bool call_ui_active() {
        this->call(0x14cd64u, 0x14cd69u, logic::ui_active_target,
                   [&](State &v) { dispatch(v, logic::ui_active_target, 0x14cd64u, false); });
        this->flags.logic((this->gp[Register::eax] & 0xffu) & (this->gp[Register::eax] & 0xffu), 1);
        return !this->flags.zf;
    }
    bool mode_is_main_menu(std::uint32_t mode) {
        this->flags.minus(mode, logic::main_menu_mode, 4);
        return this->flags.zf;
    }
    std::uint32_t call_active_screen_id() {
        this->call(0x14cd78u, 0x14cd7du, logic::active_screen_id_target, screen_child);
        return this->gp[Register::eax];
    }
    bool screen_eq(std::uint32_t sid, std::uint32_t target) {
        this->flags.minus(sid, target, 4);
        return this->flags.zf;
    }
    void set_blocked() { set_low_byte(this->gp[Register::ebx], 1u); }
    void epilogue_and_return() {
        auto &gp = this->gp;
        set_low_byte(gp[Register::eax], gp[Register::ebx]);
        gp[Register::ebx] = this->pop(0x14cd8bu);
        this->ret(0x14cd8cu, 0u);
        this->publish(0x14cd8cu);
    }
    void mark_ui_inactive() { this->reached(Branch::ui_inactive); }
    void mark_not_main_menu() { this->reached(Branch::not_main_menu); }
    void mark_screen_6() { this->reached(Branch::screen_6); }
    void mark_screen_9() { this->reached(Branch::screen_9); }
    void mark_screen_other() { this->reached(Branch::screen_other); }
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

template<class State, class Reference, class ScreenChild, class Dispatch>
bool bridge(State &s, Reference reference, ScreenChild screen_child, Dispatch dispatch) {
    return run_owner(s, 0x14cd61u, 0x14cd8cu, reference_mode(), verify_mode(), coverage(), summary(), reference,
                     [&](State &v, std::uint32_t *c, Trace<State> *t) {
                         return Adapter<State, ScreenChild, Dispatch>(v, c, t, screen_child, dispatch);
                     });
}

} // namespace halo2::native_texture_camera_screen_blocks_viewport_detail
