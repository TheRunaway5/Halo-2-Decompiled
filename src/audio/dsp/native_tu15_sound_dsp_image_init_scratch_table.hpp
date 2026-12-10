#pragma once
// Boundary adapter for sound DSP image init scratch table (38DD0C).
#include "audio/dsp/native_tu15_sound_dsp_image_init_scratch_table_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <atomic>
#include <cstdint>

namespace halo2::native_sound_dsp_image_init_scratch_table_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_sound_dsp_image_init_scratch_table;
using Access = logic::Access;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_DSP_IMAGE_INIT_SCRATCH_TABLE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_DSP_IMAGE_INIT_SCRATCH_TABLE"); return v; }

enum Branch : unsigned { df_forward, df_reverse, branch_count };

inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound DSP image init scratch table"}; return v; }

inline constexpr std::uint32_t sites[]{ 0x38dd0cu, 0x38dd10u, 0x38dd10u, 0x38dd14u };
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::kind_write) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, unsigned, std::uint32_t v) {
        if (a == Access::arg_kind_read) this->gp[Register::eax] = v;
    }

    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[Register::esp] + off; }
    std::uint32_t current_ecx() const { return this->gp[Register::ecx]; }
    std::uint32_t and_zero(std::uint32_t v) { return this->flags.logic(v & 0u, 4); }
    void push_edi() { this->push(0x38dd13u, this->gp[Register::edi]); }
    void zero_four_dwords_and_return(std::uint32_t self) {
        auto &gp = this->gp;
        gp[Register::eax] = this->flags.logic(gp[Register::eax] ^ gp[Register::eax], 4);
        gp[Register::edi] = self + 0x14u;
        const bool rev = (this->s.other_flags & 1024u) != 0u;
        this->reached(rev ? Branch::df_reverse : Branch::df_forward);
        const std::uint32_t delta = rev ? 4294967292u : 4u;
        for (const std::uint32_t pc : {0x38dd1cu, 0x38dd1du, 0x38dd1eu, 0x38dd1fu}) {
            this->store(pc, gp[Register::edi], 4, gp[Register::eax]);
            gp[Register::edi] += delta;
        }
        gp[Register::eax] = gp[Register::ecx];
        gp[Register::edi] = this->pop(0x38dd22u);
        this->ret(0x38dd23u, 4u);
        this->publish(0x38dd23u);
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
    return run_owner(s, 0x38dd0cu, 0x38dd23u, reference_mode(), verify_mode(), coverage(), summary(), reference,
                     [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}

} // namespace halo2::native_sound_dsp_image_init_scratch_table_detail
