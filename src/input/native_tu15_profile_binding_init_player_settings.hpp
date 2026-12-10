#pragma once
// Boundary adapter for player profile settings initializer, 1AA360
// (native_tu15_profile_binding_init_player_settings_systems.hpp).
// ABI: edx=settings* -> void, RET 0.
// HALO2_REFERENCE_PROFILE_BINDING_INIT_PLAYER_SETTINGS=1 restores the translated body.
// HALO2_VERIFY_PROFILE_BINDING_INIT_PLAYER_SETTINGS=1 records and replays against reference.
#include "input/native_tu15_profile_binding_init_player_settings_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "input/native_tu15_profile_binding_port.hpp"

namespace halo2::native_profile_binding_init_player_settings_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_profile_binding_init_player_settings;
using Access = logic::profile_binding_init_player_settings::Access;
using Outcome = logic::profile_binding_init_player_settings::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_PROFILE_BINDING_INIT_PLAYER_SETTINGS"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_PROFILE_BINDING_INIT_PLAYER_SETTINGS"); return v; }
enum Branch : unsigned { initialized, branch_count };
static_assert(unsigned(Outcome::initialized) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Profile binding init player settings"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x1aa36au, 0x1aa36eu, 0x1aa374u, 0x1aa37au, 0x1aa380u,
    0x1aa386u, 0x1aa38cu, 0x1aa392u, 0x1aa392u, 0x1aa396u,
    0x1aa39du, 0x1aa3a3u, 0x1aa3a9u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::field_101_write) + 1u);

template<class State, bool PublishInstructions = false>
struct Adapter : native_profile_binding_detail::Port<State, PublishInstructions> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t)
        : native_profile_binding_detail::Port<State, PublishInstructions>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t edx_val() const { return this->gp[edx]; }
    bool df_set() const { return (this->s.other_flags & 0x400u) != 0u; }

    std::uint32_t setup_stosd(std::uint32_t dst, std::uint32_t dwords) {
        this->at(0x1aa360u);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->push(0x1aa362u, this->gp[edi]);
        this->at(0x1aa363u);
        this->gp[ecx] = dwords;
        this->at(0x1aa368u);
        this->gp[edi] = dst;
        return this->gp[edi];
    }
    std::uint32_t step_stosd(std::uint32_t dst, std::uint32_t step) {
        this->gp[edi] = dst + step;
        --this->gp[ecx];
        return this->gp[edi];
    }
    void set_cl_ten() {
        this->at(0x1aa36cu);
        this->gp[ecx] = (this->gp[ecx] & ~0xffu) | 0xau;
    }
    void store(std::uint32_t pc, std::uint32_t address, unsigned width, std::uint32_t value) {
        if (pc == 0x1aa392u)
            this->store_after_read(pc, address, width, value);
        else
            native_profile_binding_detail::Port<State, PublishInstructions>::store(pc, address, width, value);
    }
    std::uint32_t or32(std::uint32_t a, std::uint32_t b) { return this->flags.logic(a | b, 4); }
    void finish() {
        this->gp[edi] = this->pop(0x1aa3afu);
        this->ret(0x1aa3b0u, 0u);
        this->publish(0x1aa3b0u);
    }

    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::profile_binding_init_player_settings::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State>
void run_native(State &s) {
    Adapter<State, true> owner(s, nullptr, nullptr);
    owner.run();
}

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x1aa360u, 0x1aa3b0u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State>(v, c, t);
        });
}
} // namespace halo2::native_profile_binding_init_player_settings_detail
