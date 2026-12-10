#pragma once
// Boundary adapter for DirectSound core settings 3D pair copy/reset, 3841F0
// (native_tu15_sound_sdk_set_3d_pair_systems.hpp).
// ABI: thiscall (ECX = settings, [ESP+4] = pair_or_null) -> void, RET 4.
#include "audio/native_tu15_sound_sdk_set_3d_pair_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_sdk_set_3d_pair_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_sdk_set_3d_pair;
using Access = logic::sound_sdk_set_3d_pair::Access;
using Outcome = logic::sound_sdk_set_3d_pair::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_SDK_SET_3D_PAIR"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_SDK_SET_3D_PAIR"); return v; }
enum Branch : unsigned { copied_pair, filled_invalid, branch_count };
static_assert(unsigned(Outcome::filled_invalid) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound SDK set 3D pair"}; return v; }

inline constexpr std::uint32_t sites[]{0x3841f0u, 0x3841f8u, 0x3841fau, 0x3841fdu, 0x384200u};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::dst_second_w) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t)
        : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp() const { return this->gp[Register::esp]; }
    std::uint32_t obj_ptr() const { return this->gp[ecx]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::arg_src_r || a == Access::src_second_r) this->gp[eax] = v;
        else if (a == Access::src_first_r) this->gp[edx] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    bool test_zero32(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return this->flags.zf;
    }
    void fill_invalid_pair(std::uint32_t dst) {
        this->push(0x384205u, this->gp[edi]);
        this->gp[eax] = this->flags.logic(this->gp[eax] | 0xffffffffu, 4);
        this->gp[edi] = dst;
        const std::uint32_t delta = (this->s.other_flags & 1024u) ? 4294967292u : 4u;
        this->store(0x38420cu, this->gp[edi], 4, this->gp[eax]);
        this->gp[edi] += delta;
        this->store(0x38420du, this->gp[edi], 4, this->gp[eax]);
        this->gp[edi] += delta;
        this->gp[edi] = this->pop(0x38420eu);
    }
    void finish() {
        this->ret(0x38420fu, 4u);
        this->publish(0x38420fu);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_sdk_set_3d_pair::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x3841f0u, 0x38420fu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_sound_sdk_set_3d_pair_detail
