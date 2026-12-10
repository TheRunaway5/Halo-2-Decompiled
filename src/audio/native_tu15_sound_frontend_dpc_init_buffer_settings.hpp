#pragma once
// Boundary adapter for DirectSound buffer descriptor voice setup, 386FD1
// (native_tu15_sound_frontend_dpc_init_buffer_settings_systems.hpp).
// ABI: thiscall (ECX = voice, [ESP+4] = desc) -> HRESULT, RET 4.
#include "audio/native_tu15_sound_frontend_dpc_init_buffer_settings_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_frontend_dpc_init_buffer_settings_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_frontend_dpc_init_buffer_settings;
using Access = logic::sound_frontend_dpc_init_buffer_settings::Access;
using Outcome = logic::sound_frontend_dpc_init_buffer_settings::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_FRONTEND_DPC_INIT_BUFFER_SETTINGS"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_FRONTEND_DPC_INIT_BUFFER_SETTINGS"); return v; }
enum Branch : unsigned { init_failed, initialized_no_buffer, initialized_with_buffer, branch_count };
static_assert(unsigned(Outcome::initialized_with_buffer) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound frontend DPC init buffer settings"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x386fd2u, 0x386fd6u, 0x386fe8u, 0x386febu, 0x386ffbu, 0x387006u, 0x387009u, 0x387016u, 0x387020u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::desc_bytes_r) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp() const { return this->gp[Register::esp]; }
    std::uint32_t voice_ptr() const { return this->gp[edi]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::arg_desc_r || a == Access::desc_bytes_r) this->gp[esi] = v;
        else if (a == Access::desc_flags_r) this->gp[eax] = v;
        else if (a == Access::desc_fmt_r || a == Access::desc_flags_post_r || a == Access::desc_input_bin_r) this->gp[ecx] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void push_esi() { this->push(0x386fd1u, this->gp[esi]); }
    bool test_submix_and_save_edi(std::uint32_t flags) {
        this->flags.logic(flags & 0x182000u, 4);
        this->push(0x386fdeu, this->gp[edi]);
        this->gp[edi] = this->gp[ecx];
        this->gp[ecx] = logic::kDefaultSubmixFormatAddr;
        return this->flags.zf;
    }
    std::uint32_t call_init_voice(std::uint32_t mixbins, std::uint32_t fmt, std::uint32_t flags, std::uint32_t voice) {
        this->push(0x386febu, mixbins);
        this->push(0x386feeu, fmt);
        this->push(0x386fefu, flags);
        this->gp[ecx] = voice;
        this->call_routed(route, 0x386ff2u, 0x386ff7u, logic::kInitVoiceSettingsTarget);
        return this->gp[eax];
    }
    bool hresult_failed(std::uint32_t hr) {
        this->flags.logic(hr & hr, 4);
        return this->flags.sf != this->flags.of;
    }
    bool test_mask32(std::uint32_t v, std::uint32_t mask) {
        this->flags.logic(v & mask, 4);
        return this->flags.zf;
    }
    bool test_high_byte_mask(std::uint32_t v, std::uint32_t mask) {
        this->flags.logic(((v >> 8u) & 0xffu) & (mask & 0xffu), 1);
        return this->flags.zf;
    }
    bool test_zero32(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return this->flags.zf;
    }
    void call_set_buffer_data(std::uint32_t bytes, std::uint32_t voice) {
        this->push(0x387027u, bytes);
        this->push(0x387028u, 0u);
        this->gp[ecx] = voice;
        this->call_routed(route, 0x38702cu, 0x387031u, logic::kSetBufferDataTarget);
    }
    void finish() {
        this->gp[edi] = this->pop(0x387031u);
        this->gp[esi] = this->pop(0x387032u);
        this->ret(0x387033u, 4u);
        this->publish(0x387033u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_frontend_dpc_init_buffer_settings::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x386fd1u, 0x387033u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_sound_frontend_dpc_init_buffer_settings_detail
