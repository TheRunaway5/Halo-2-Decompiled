#pragma once
// Boundary adapter for MCPX APU AC97 output pipeline init, 38E484
// (native_tu15_sound_ac97_pipeline_init_systems.hpp).
// ABI: thiscall ECX = ApuController* -> EAX = HRESULT (RET 0).
// Calls run_38f45f, and 0x38EEF1 / 0x38F104 / 0x38EF59 / 0x38EE84 (direct or dispatched by unit).
// HALO2_REFERENCE_SOUND_AC97_PIPELINE_INIT=1 restores the translated body.
// HALO2_VERIFY_SOUND_AC97_PIPELINE_INIT=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_ac97_pipeline_init_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_ac97_pipeline_init_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_ac97_pipeline_init;
using Access = logic::sound_ac97_pipeline_init::Access;
using Outcome = logic::sound_ac97_pipeline_init::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_AC97_PIPELINE_INIT"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_AC97_PIPELINE_INIT"); return v; }
enum Branch : unsigned {
    failed_device_init,
    failed_analog_create,
    failed_analog_start,
    failed_digital_create,
    failed_digital_start,
    initialized_pcm_digital,
    initialized_ac3_digital,
    branch_count,
};
static_assert(unsigned(Outcome::initialized_ac3_digital) == Branch::initialized_ac3_digital);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound AC97 pipeline init"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x38e486u, 0x38e4b9u, 0x38e4c9u, 0x38e4e9u, 0x38e4fau, 0x38e501u, 0x38e52eu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::digital_chan_read_3) + 1u);

template<class State, class InitDev, class CreateCh, class StartCh, class AttachBuf, class SetMode>
struct Adapter : Port<State> {
    InitDev &init_dev;
    CreateCh &create_ch;
    StartCh &start_ch;
    AttachBuf &attach_buf;
    SetMode &set_mode;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, InitDev &id, CreateCh &cc, StartCh &sc, AttachBuf &ab, SetMode &sm)
        : Port<State>(s, c, t, {}), init_dev(id), create_ch(cc), start_ch(sc), attach_buf(ab), set_mode(sm) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    void prologue_push_ebx_ebp() {
        this->push(0x38e484u, this->gp[ebx]);
        this->push(0x38e485u, this->gp[ebp]);
    }

    std::uint32_t save_regs_and_init_device(std::uint32_t apu_this) {
        auto &gp = this->gp;
        this->push(0x38e48cu, gp[esi]);
        gp[ebx] = apu_this;
        this->push(0x38e48fu, gp[edi]);
        gp[esi] = apu_this + logic::ac97_device_offset;
        this->push(0x38e493u, 1u);
        gp[ecx] = gp[esi];
        this->call(0x38e497u, 0x38e49cu, logic::ac97_device_init_target, init_dev);
        gp[edi] = gp[eax];
        return gp[esi];
    }

    bool hresult_ok_test() {
        this->flags.logic(this->gp[edi] & this->gp[edi], 4);
        return this->flags.sf == this->flags.of;
    }

    bool call_create_analog_channel(std::uint32_t ac97_dev) {
        auto &gp = this->gp;
        this->push(0x38e4a6u, 0u);
        this->push(0x38e4a8u, 0u);
        gp[ecx] = ac97_dev;
        this->call(0x38e4acu, 0x38e4b1u, logic::channel_create_target, [&](State &st) { create_ch(st, 0x38e4acu); });
        gp[edi] = gp[eax];
        gp[eax] = this->flags.logic(gp[eax] ^ gp[eax], 4);
        this->flags.minus(gp[edi], gp[eax], 4);
        return this->flags.sf == this->flags.of;
    }

    bool call_start_analog_channel(std::uint32_t) {
        auto &gp = this->gp;
        this->push(0x38e4bbu, gp[eax]);
        this->push(0x38e4bcu, gp[eax]);
        this->push(0x38e4bdu, gp[eax]);
        this->call(0x38e4beu, 0x38e4c3u, logic::channel_start_target, [&](State &st) { start_ch(st, 0x38e4beu); });
        gp[edi] = gp[eax];
        this->flags.logic(gp[edi] & gp[edi], 4);
        return this->flags.sf == this->flags.of;
    }

    void call_attach_analog_buf(std::uint32_t, std::uint32_t dma_base) {
        this->push(0x38e4cbu, logic::pcm_buffer_bytes);
        this->push(0x38e4d0u, dma_base);
        this->call(0x38e4d1u, 0x38e4d6u, logic::channel_attach_buf_target, [&](State &st) { attach_buf(st, 0x38e4d1u); });
    }

    bool call_create_digital_channel(std::uint32_t ac97_dev) {
        auto &gp = this->gp;
        this->push(0x38e4d6u, 0u);
        this->push(0x38e4d8u, 1u);
        gp[ecx] = ac97_dev;
        this->call(0x38e4dcu, 0x38e4e1u, logic::channel_create_target, [&](State &st) { create_ch(st, 0x38e4dcu); });
        gp[edi] = gp[eax];
        gp[esi] = this->flags.logic(gp[esi] ^ gp[esi], 4);
        this->flags.minus(gp[edi], gp[esi], 4);
        return this->flags.sf == this->flags.of;
    }

    bool call_start_digital_channel(std::uint32_t) {
        auto &gp = this->gp;
        this->push(0x38e4ecu, gp[esi]);
        this->push(0x38e4edu, gp[esi]);
        this->push(0x38e4eeu, gp[esi]);
        this->call(0x38e4efu, 0x38e4f4u, logic::channel_start_target, [&](State &st) { start_ch(st, 0x38e4efu); });
        gp[edi] = gp[eax];
        this->flags.minus(gp[edi], gp[esi], 4);
        return this->flags.sf == this->flags.of;
    }

    bool test_ac3_enabled(std::uint32_t b) {
        this->flags.logic((b & 0xffu) & 1u, 1);
        return !this->flags.zf;
    }

    void call_attach_digital_ac3(std::uint32_t, std::uint32_t dma_base) {
        this->push(0x38e506u, logic::ac3_buffer_bytes);
        this->gp[ebp] = this->flags.plus(dma_base, logic::pcm_buffer_bytes, 4);
        this->push(0x38e511u, this->gp[ebp]);
        this->call(0x38e512u, 0x38e517u, logic::channel_attach_buf_target, [&](State &st) { attach_buf(st, 0x38e512u); });
        this->push(0x38e517u, logic::digital_mode_ac3);
    }

    void call_attach_digital_pcm(std::uint32_t, std::uint32_t dma_base) {
        this->push(0x38e51eu, logic::pcm_buffer_bytes);
        this->push(0x38e523u, dma_base);
        this->call(0x38e524u, 0x38e529u, logic::channel_attach_buf_target, [&](State &st) { attach_buf(st, 0x38e524u); });
        this->push(0x38e529u, logic::digital_mode_pcm);
    }

    void call_set_digital_mode(std::uint32_t) {
        this->call(0x38e531u, 0x38e536u, logic::channel_set_mode_target, [&](State &st) { set_mode(st, 0x38e531u); });
    }

    void finish() {
        auto &gp = this->gp;
        gp[eax] = gp[edi];
        gp[edi] = this->pop(0x38e538u);
        gp[esi] = this->pop(0x38e539u);
        gp[ebp] = this->pop(0x38e53au);
        gp[ebx] = this->pop(0x38e53bu);
        this->ret(0x38e53cu, 0u);
        this->publish(0x38e53cu);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::dma_base_read) this->gp[ebp] = v;
        else if (a != Access::ac3_flag_read) this->gp[ecx] = v;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_ac97_pipeline_init::run(memory, *this, this->gp[ecx]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class InitDev, class CreateCh, class StartCh, class AttachBuf, class SetMode>
bool bridge(State &s, Reference reference, InitDev init_dev, CreateCh create_ch,
            StartCh start_ch, AttachBuf attach_buf, SetMode set_mode) {
    return run_owner(s, 0x38e484u, 0x38e53cu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, InitDev, CreateCh, StartCh, AttachBuf, SetMode>(
                v, c, t, init_dev, create_ch, start_ch, attach_buf, set_mode);
        });
}
} // namespace halo2::native_sound_ac97_pipeline_init_detail
