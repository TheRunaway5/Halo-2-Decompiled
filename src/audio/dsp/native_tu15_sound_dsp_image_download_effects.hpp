#pragma once
// Boundary adapter for sound DSP image download effects (388576).
#include "audio/dsp/native_tu15_sound_dsp_image_download_effects_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <atomic>
#include <cstdint>

namespace halo2::native_sound_dsp_image_download_effects_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_sound_dsp_image_download_effects;
using Access = logic::Access;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_DSP_IMAGE_DOWNLOAD_EFFECTS"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_DSP_IMAGE_DOWNLOAD_EFFECTS"); return v; }

enum Branch : unsigned { load_failed, succeeded_with_out, succeeded_null_out, branch_count };

inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound DSP image download effects"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x38857fu, 0x388582u, 0x388585u, 0x388588u, 0x38858bu,
    0x38859cu, 0x3885a2u, 0x3885a4u, 0x3885aau, 0x3885adu, 0x3885b3u,
    0x3885b6u, 0x3885bcu, 0x3885bfu, 0x3885c5u,
    0x3885c8u, 0x3885cbu, 0x3885e5u, 0x3885f4u, 0x3885fbu, 0x3885feu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::out_effects_write) + 1u);

template<class State, class WriteChild, class LoadChild>
struct Adapter : Port<State> {
    WriteChild &write_child;
    LoadChild &load_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, WriteChild &wc, LoadChild &lc)
        : Port<State>(s, c, t, {}), write_child(wc), load_child(lc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, unsigned, std::uint32_t v) {
        auto &gp = this->gp;
        switch (a) {
        case Access::arg_image_read: gp[Register::ebx] = v; break;
        case Access::mgr_tbl_read:
        case Access::tbl_bdesc_read:
        case Access::img_800_read:
        case Access::img_804_read:
        case Access::img_808_read:
        case Access::img_80c_read:
        case Access::img_814_read:
        case Access::arg_size_read: gp[Register::eax] = v; break;
        case Access::dsp_base_read: gp[Register::esi] = v; break;
        case Access::mgr_tbl_reload:
        case Access::arg_out_read: gp[Register::ecx] = v; break;
        case Access::local_self_reload: gp[Register::edi] = v; break;
        case Access::mgr_effects_read: gp[Register::edx] = v; break;
        default: break;
        }
    }

    std::uint32_t ebp_off(std::uint32_t off) const { return this->gp[Register::ebp] + off; }
    std::uint32_t prologue() {
        auto &gp = this->gp;
        this->push(0x388576u, gp[Register::ebp]);
        gp[Register::ebp] = gp[Register::esp];
        this->push(0x388579u, gp[Register::ecx]);
        this->push(0x38857au, gp[Register::ebx]);
        this->push(0x38857bu, gp[Register::esi]);
        this->push(0x38857cu, gp[Register::edi]);
        gp[Register::edx] = gp[Register::ecx];
        return gp[Register::edx];
    }
    std::uint32_t zero_dsp_header(std::uint32_t dsp_base) {
        auto &gp = this->gp;
        gp[Register::eax] = this->flags.logic(gp[Register::eax] ^ gp[Register::eax], 4);
        gp[Register::esi] = this->flags.plus(dsp_base, 0x800u, 4);
        this->push(0x388595u, 6u);
        gp[Register::ecx] = this->pop(0x388597u);
        gp[Register::edi] = gp[Register::esi];
        const std::uint32_t delta = (this->s.other_flags & 1024u) ? 4294967292u : 4u;
        while (gp[Register::ecx]) {
            this->store(0x38859au, gp[Register::edi], 4, gp[Register::eax]);
            gp[Register::edi] += delta;
            --gp[Register::ecx];
        }
        return gp[Register::esi];
    }
    void call_write_bytes(std::uint32_t sz, std::uint32_t img) {
        auto &gp = this->gp;
        gp[Register::eax] = this->flags.plus(sz, 0xfffff7e8u, 4);
        this->push(0x3885d3u, gp[Register::eax]);
        gp[Register::eax] = img + 0x818u;
        this->push(0x3885dau, gp[Register::eax]);
        this->push(0x3885dbu, 0x818u);
        this->call(0x3885e0u, 0x3885e5u, logic::write_bytes_target, write_child);
    }
    bool call_load_effects_ok(std::uint32_t self, std::uint32_t img) {
        this->push(0x3885e8u, img);
        this->gp[Register::ecx] = self;
        this->call(0x3885ebu, 0x3885f0u, logic::load_effects_target, load_child);
        this->flags.logic(this->gp[Register::eax] & this->gp[Register::eax], 4);
        return this->flags.sf == this->flags.of;
    }
    bool ptr_nonzero(std::uint32_t p) { this->flags.logic(p & p, 4); return !this->flags.zf; }
    void copy_header_snapshot() {
        auto &gp = this->gp;
        this->push(0x388600u, 6u);
        gp[Register::edi] = this->flags.plus(gp[Register::edi], 0x24u, 4);
        gp[Register::ecx] = this->pop(0x388605u);
        const std::uint32_t delta = (this->s.other_flags & 1024u) ? 4294967292u : 4u;
        while (gp[Register::ecx]) {
            const auto x = this->read(0x388606u, gp[Register::esi], 4);
            this->store(0x388606u, gp[Register::edi], 4, x);
            gp[Register::esi] += delta;
            gp[Register::edi] += delta;
            --gp[Register::ecx];
        }
    }
    void epilogue_and_return() {
        auto &gp = this->gp;
        gp[Register::edi] = this->pop(0x388608u);
        gp[Register::esi] = this->pop(0x388609u);
        gp[Register::ebx] = this->pop(0x38860au);
        gp[Register::esp] = gp[Register::ebp];
        gp[Register::ebp] = this->pop(0x38860bu);
        this->ret(0x38860cu, 12u);
        this->publish(0x38860cu);
    }
    void mark_load_failed() { this->reached(Branch::load_failed); }
    void mark_succeeded_with_out() { this->reached(Branch::succeeded_with_out); }
    void mark_succeeded_null_out() { this->reached(Branch::succeeded_null_out); }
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

template<class State, class Reference, class WriteChild, class LoadChild>
bool bridge(State &s, Reference reference, WriteChild write_child, LoadChild load_child) {
    return run_owner(s, 0x388576u, 0x38860cu, reference_mode(), verify_mode(), coverage(), summary(), reference,
                     [&](State &v, std::uint32_t *c, Trace<State> *t) {
                         return Adapter<State, WriteChild, LoadChild>(v, c, t, write_child, load_child);
                     });
}

} // namespace halo2::native_sound_dsp_image_download_effects_detail
