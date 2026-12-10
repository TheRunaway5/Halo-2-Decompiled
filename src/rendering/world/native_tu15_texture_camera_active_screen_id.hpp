#pragma once
// Boundary adapter for texture camera active screen ID (14AA8C).
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "rendering/world/native_tu15_texture_camera_active_screen_id_systems.hpp"
#include <atomic>
#include <cstdint>

namespace halo2::native_texture_camera_active_screen_id_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_texture_camera_active_screen_id;
using Access = logic::Access;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_TEXTURE_CAMERA_ACTIVE_SCREEN_ID"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_TEXTURE_CAMERA_ACTIVE_SCREEN_ID"); return v; }

enum Branch : unsigned { root_null, screen_null, screen_found, branch_count };

inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Texture camera active screen ID"}; return v; }

inline constexpr std::uint32_t sites[]{ 0x14aa8cu, 0x14aaa3u };
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::screen_id_read) + 1u);

template<class State, class TopChild>
struct Adapter : Port<State> {
    TopChild &top_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, TopChild &tc)
        : Port<State>(s, c, t, {}), top_child(tc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, unsigned, std::uint32_t v) {
        if (a == Access::root_ptr_read) this->gp[Register::edx] = v;
        else if (a == Access::screen_id_read) this->gp[Register::esi] = v;
    }

    void save_esi_init_none() {
        auto &gp = this->gp;
        this->push(0x14aa92u, gp[Register::esi]);
        gp[Register::esi] = this->flags.logic(gp[Register::esi] | 0xffffffffu, 4);
    }
    bool ptr_nonzero(std::uint32_t p) {
        this->flags.logic(p & p, 4);
        return !this->flags.zf;
    }
    std::uint32_t call_find_top_screen() {
        this->call(0x14aa9au, 0x14aa9fu, logic::find_top_screen_target, top_child);
        return this->gp[Register::eax];
    }
    void return_esi() {
        auto &gp = this->gp;
        gp[Register::eax] = gp[Register::esi];
        gp[Register::esi] = this->pop(0x14aaa8u);
        this->ret(0x14aaa9u, 0u);
        this->publish(0x14aaa9u);
    }
    void mark_root_null() { this->reached(Branch::root_null); }
    void mark_screen_null() { this->reached(Branch::screen_null); }
    void mark_screen_found() { this->reached(Branch::screen_found); }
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

template<class State, class Reference, class TopChild>
bool bridge(State &s, Reference reference, TopChild top_child) {
    return run_owner(s, 0x14aa8cu, 0x14aaa9u, reference_mode(), verify_mode(), coverage(), summary(), reference,
                     [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, TopChild>(v, c, t, top_child); });
}

} // namespace halo2::native_texture_camera_active_screen_id_detail
