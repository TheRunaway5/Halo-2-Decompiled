#pragma once
// Boundary adapter for renderer tail storage initialization continuation, 12822
// (native_tu15_renderer_tail_storage_init_systems.hpp).
// ABI: continuation entry expecting caller-saved EDI/ESI/EBX + 8-byte frame (RET 0);
//      calls direct run_20e30, run_166a80, run_20e90.
// HALO2_REFERENCE_RENDERER_TAIL_STORAGE_INIT=1 restores the translated body.
// HALO2_VERIFY_RENDERER_TAIL_STORAGE_INIT=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "rendering/renderer/native_tu15_renderer_tail_storage_init_systems.hpp"

namespace halo2::native_renderer_tail_storage_init_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_renderer_tail_storage_init;
using Access = logic::renderer_tail_storage_init::Access;
using Outcome = logic::renderer_tail_storage_init::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_RENDERER_TAIL_STORAGE_INIT"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_RENDERER_TAIL_STORAGE_INIT"); return v; }
enum Branch : unsigned {
    flag_unchanged_forward,
    flag_set_forward,
    flag_unchanged_backward,
    flag_set_backward,
    branch_count,
};
static_assert(unsigned(Outcome::flag_set_backward) == Branch::flag_set_backward);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Renderer tail storage init"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x1282eu, 0x12842u, 0x12847u, 0x12853u, 0x12866u, 0x12873u, 0x1287eu, 0x12886u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::tail_flag_write) + 1u);

template<class State, class LensChild, class CrcChild, class TailStateChild>
struct Adapter : Port<State> {
    LensChild &lens_child;
    CrcChild &crc_child;
    TailStateChild &tail_state_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t,
            LensChild &lc, CrcChild &cc, TailStateChild &tc)
        : Port<State>(s, c, t, {}), lens_child(lc), crc_child(cc), tail_state_child(tc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    bool direction_backward() const { return (this->s.other_flags & 1024u) != 0u; }

    std::uint32_t begin_table_zero() {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(gp[eax] ^ gp[eax], 4);
        gp[ecx] = logic::tail_table_dwords;
        gp[edi] = logic::tail_table_base;
        return gp[edi];
    }

    void step_stosd(std::uint32_t next_edi, std::uint32_t next_ecx) {
        this->gp[edi] = next_edi;
        this->gp[ecx] = next_ecx;
    }

    std::uint32_t zero_esi() {
        this->gp[esi] = this->flags.logic(this->gp[esi] ^ this->gp[esi], 4);
        return this->gp[esi];
    }

    void call_lens_slot_init(std::uint32_t slot) {
        this->gp[eax] = slot;
        this->call(0x12834u, 0x12839u, logic::lens_slot_init_target, lens_child);
    }

    std::uint32_t inc_esi(std::uint32_t slot) {
        this->gp[esi] = this->flags.increment(slot, 4, false);
        return this->gp[esi];
    }

    bool more_lens_slots(std::uint32_t slot) {
        this->flags.minus(slot, logic::lens_slot_count, 4);
        return this->flags.sf != this->flags.of;
    }

    std::uint32_t compute_block(std::uint32_t offset, std::uint32_t base) {
        this->gp[esi] = offset + base;
        return this->gp[esi];
    }

    std::uint32_t advance_offset(std::uint32_t offset) {
        this->gp[eax] = this->flags.plus(offset, logic::block_size_bytes, 4);
        return this->gp[eax];
    }

    void prepare_crc_call() {
        this->push(0x12858u, logic::bump_crc_global);
        this->gp[edi] = logic::crc_input_len;
        this->gp[eax] = this->gp[esp] + 0x14u;
    }

    std::uint32_t local_size_addr() const { return this->gp[esp] + 0x14u; }

    void call_crc32() {
        this->call(0x1286eu, 0x12873u, logic::crc32_update_target, crc_child);
    }

    void call_tail_state_init() {
        this->call(0x12879u, 0x1287eu, logic::tail_state_init_target, tail_state_child);
    }

    std::uint32_t caller_flag_addr() const { return this->gp[esp] + 0xfu; }

    bool check_flag_and_pop_edi_esi(std::uint32_t flag_byte) {
        this->flags.minus(flag_byte & 0xffu, this->gp[ebx] & 0xffu, 1);
        this->gp[edi] = this->pop(0x12882u);
        this->gp[esi] = this->pop(0x12883u);
        return !this->flags.zf;
    }

    void finish() {
        this->gp[ebx] = this->pop(0x1288du);
        this->gp[esp] = this->flags.plus(this->gp[esp], 8u, 4);
        this->ret(0x12891u, 0u);
        this->publish(0x12891u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::bump_offset_read) this->gp[eax] = v;
        else if (a == Access::bump_base_read) this->gp[edx] = v;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::renderer_tail_storage_init::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class LensChild, class CrcChild, class TailStateChild>
bool bridge(State &s, Reference reference,
            LensChild lens_child, CrcChild crc_child, TailStateChild tail_state_child) {
    return run_owner(s, 0x12822u, 0x12891u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, LensChild, CrcChild, TailStateChild>(
                v, c, t, lens_child, crc_child, tail_state_child);
        });
}
} // namespace halo2::native_renderer_tail_storage_init_detail
