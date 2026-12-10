#pragma once
// Boundary adapter for texture camera script detach (2ACC70).
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "rendering/world/native_tu15_texture_camera_script_detach_systems.hpp"
#include <atomic>
#include <cstdint>

namespace halo2::native_texture_camera_script_detach_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_texture_camera_script_detach;
using Access = logic::Access;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_TEXTURE_CAMERA_SCRIPT_DETACH"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_TEXTURE_CAMERA_SCRIPT_DETACH"); return v; }

enum Branch : unsigned { df_forward, df_reverse, branch_count };

inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Texture camera script detach"}; return v; }

inline constexpr std::uint32_t sites[]{ 0x2acc7fu, 0x2acc83u, 0x2acc8du };
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::active_flag_write) + 1u);

template<class State, class Dispatch>
struct Adapter : Port<State> {
    Dispatch &dispatch;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d)
        : Port<State>(s, c, t, {}), dispatch(d) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, unsigned, std::uint32_t v) {
        if (a == Access::thread_id_read) this->gp[Register::ecx] = v;
    }

    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[Register::esp] + off; }
    void save_edi_and_zero_state() {
        auto &gp = this->gp;
        this->push(0x2acc70u, gp[Register::edi]);
        gp[Register::eax] = this->flags.logic(gp[Register::eax] ^ gp[Register::eax], 4);
        gp[Register::ecx] = logic::state_dwords;
        gp[Register::edi] = logic::state_addr;
        const bool rev = (this->s.other_flags & 1024u) != 0u;
        this->reached(rev ? Branch::df_reverse : Branch::df_forward);
        const std::uint32_t delta = rev ? 4294967292u : 4u;
        while (gp[Register::ecx]) {
            this->store(0x2acc7du, gp[Register::edi], 4, gp[Register::eax]);
            gp[Register::edi] += delta;
            --gp[Register::ecx];
        }
    }
    void call_hs_return_and_exit() {
        this->call(0x2acc92u, 0x2acc97u, logic::hs_return_target,
                   [&](State &v) { dispatch(v, logic::hs_return_target, 0x2acc92u, false); });
        this->gp[Register::edi] = this->pop(0x2acc97u);
        this->ret(0x2acc98u, 12u);
        this->publish(0x2acc98u);
    }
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

template<class State, class Reference, class Dispatch>
bool bridge(State &s, Reference reference, Dispatch dispatch) {
    return run_owner(s, 0x2acc70u, 0x2acc98u, reference_mode(), verify_mode(), coverage(), summary(), reference,
                     [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Dispatch>(v, c, t, dispatch); });
}

} // namespace halo2::native_texture_camera_script_detach_detail
