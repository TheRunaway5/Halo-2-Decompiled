#pragma once
// Boundary adapter for texture camera reset state (255C0).
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "rendering/world/native_tu15_texture_camera_reset_state_systems.hpp"
#include <atomic>
#include <cstdint>

namespace halo2::native_texture_camera_reset_state_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_texture_camera_reset_state;
using Access = logic::Access;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_TEXTURE_CAMERA_RESET_STATE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_TEXTURE_CAMERA_RESET_STATE"); return v; }

enum Branch : unsigned { df_forward, df_reverse, branch_count };

inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Texture camera reset state"}; return v; }

inline constexpr std::uint32_t sites[]{ 0x255cfu, 0x255d9u };
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::active_flag_write) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    void save_edi_and_zero_state() {
        auto &gp = this->gp;
        this->push(0x255c0u, gp[Register::edi]);
        gp[Register::eax] = this->flags.logic(gp[Register::eax] ^ gp[Register::eax], 4);
        gp[Register::ecx] = logic::state_dwords;
        gp[Register::edi] = logic::state_addr;
        const bool rev = (this->s.other_flags & 1024u) != 0u;
        this->reached(rev ? Branch::df_reverse : Branch::df_forward);
        const std::uint32_t delta = rev ? 4294967292u : 4u;
        while (gp[Register::ecx]) {
            this->store(0x255cdu, gp[Register::edi], 4, gp[Register::eax]);
            gp[Register::edi] += delta;
            --gp[Register::ecx];
        }
    }
    void restore_and_return() {
        this->gp[Register::edi] = this->pop(0x255deu);
        this->ret(0x255dfu, 0u);
        this->publish(0x255dfu);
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

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x255c0u, 0x255dfu, reference_mode(), verify_mode(), coverage(), summary(), reference,
                     [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}

} // namespace halo2::native_texture_camera_reset_state_detail
