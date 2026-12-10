#pragma once
// Boundary adapter for sound DSP image resize scratch (38DE81).
#include "audio/dsp/native_tu15_sound_dsp_image_resize_scratch_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "halo2/source_sound_dsp_image_tu15.hpp"
#include <atomic>
#include <cstdint>

namespace halo2::native_sound_dsp_image_resize_scratch_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_sound_dsp_image_resize_scratch;
using Access = logic::Access;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_DSP_IMAGE_RESIZE_SCRATCH"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_DSP_IMAGE_RESIZE_SCRATCH"); return v; }

enum Branch : unsigned {
    exceeds_capacity,
    already_large_enough,
    alloc_failed,
    pages_mapped,
    zero_pages,
    freed_old,
    old_va_null,
    no_old_block,
    branch_count,
};

inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound DSP image resize scratch"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x38de8au, 0x38de8du, 0x38de8fu, 0x38de94u, 0x38de97u, 0x38de9cu, 0x38dea8u, 0x38deadu,
    0x38dec8u, 0x38ded2u, 0x38dedeu, 0x38dee6u, 0x38deecu, 0x38def3u, 0x38def6u, 0x38def9u,
    0x38def9u, 0x38df00u, 0x38df03u, 0x38df06u, 0x38df0au, 0x38df10u, 0x38df10u, 0x38df14u,
    0x38df14u, 0x38df1bu, 0x38df20u, 0x38df20u, 0x38df25u, 0x38df27u, 0x38df2au, 0x38df2du,
    0x38df3au, 0x38df3du, 0x38df42u, 0x38df48u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::old_va_free_arg_read) + 1u);

template<class State, class FreeChild, class Dispatch>
struct Adapter : Port<State> {
    FreeChild &free_child;
    Dispatch &dispatch;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, FreeChild &fc, Dispatch &d)
        : Port<State>(s, c, t, {}), free_child(fc), dispatch(d) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, unsigned, std::uint32_t v) {
        auto &gp = this->gp;
        switch (a) {
        case Access::rem_read:
        case Access::local_used_reload: gp[Register::edx] = v; break;
        case Access::total_read:
        case Access::pt_va_read:
        case Access::local_pages_reload:
        case Access::cur_va_loop_read:
        case Access::total_final_read: gp[Register::eax] = v; break;
        case Access::size_arg_read:
        case Access::local_pt_va_reload: gp[Register::ecx] = v; break;
        case Access::lock_fn_read: gp[Register::edi] = v; break;
        default: break;
        }
    }

    std::uint32_t ebp_off(std::uint32_t off) const { return this->gp[Register::ebp] + off; }
    std::uint32_t prologue() {
        auto &gp = this->gp;
        this->push(0x38de81u, gp[Register::ebp]);
        gp[Register::ebp] = gp[Register::esp];
        gp[Register::esp] = this->flags.minus(gp[Register::esp], logic::frame_bytes, 4);
        this->push(0x38de87u, gp[Register::ebx]);
        gp[Register::ebx] = gp[Register::ecx];
        return gp[Register::ebx];
    }
    std::uint32_t sub_eax(std::uint32_t a, std::uint32_t b) {
        this->gp[Register::eax] = this->flags.minus(a, b, 4);
        return this->gp[Register::eax];
    }
    std::uint32_t compute_pages_cmp_rem_push(std::uint32_t req_sz, std::uint32_t rem) {
        auto &gp = this->gp;
        gp[Register::eax] = this->flags.right(req_sz, 0xcu, 4, false);
        this->flags.minus(gp[Register::eax], rem, 4);
        this->push(0x38dea6u, gp[Register::esi]);
        this->push(0x38dea7u, gp[Register::edi]);
        return gp[Register::eax];
    }
    bool pages_exceed_rem() const { return !this->flags.cf && !this->flags.zf; }
    bool cur_below_req(std::uint32_t cur, std::uint32_t req) {
        this->flags.minus(cur, req, 4);
        return this->flags.cf;
    }
    void copy_old_block_and_push_alloc(std::uint32_t self, std::uint32_t req_sz) {
        auto &gp = this->gp;
        gp[Register::esi] = self + 0x14u;
        gp[Register::edi] = gp[Register::ebp] + 0xffffffe4u;
        const std::uint32_t delta = (this->s.other_flags & 1024u) ? 4294967292u : 4u;
        for (const std::uint32_t pc : {0x38debcu, 0x38debdu, 0x38debeu}) {
            const auto x = this->read(pc, gp[Register::esi], 4);
            this->store(pc, gp[Register::edi], 4, x);
            gp[Register::esi] += delta;
            gp[Register::edi] += delta;
        }
        this->push(0x38debfu, 1u);
        this->push(0x38dec1u, req_sz);
        {
            const auto x = this->read(0x38dec2u, gp[Register::esi], 4);
            this->store(0x38dec2u, gp[Register::edi], 4, x);
            gp[Register::esi] += delta;
            gp[Register::edi] += delta;
        }
        this->push(0x38dec3u, logic::pool_tag_dsda);
    }
    std::uint32_t call_alloc_contig() {
        this->call(0x38decbu, 0x38ded0u, logic::alloc_contig_target,
                   [&](State &v) { dispatch(v, logic::alloc_contig_target, 0x38decbu, false); });
        this->flags.logic(this->gp[Register::eax] & this->gp[Register::eax], 4);
        return this->gp[Register::eax];
    }
    void set_oom() { this->gp[Register::eax] = logic::err_out_of_memory; }
    void push_arg(std::uint32_t pc, std::uint32_t v) { this->push(pc, v); }
    void call_lock(std::uint32_t cpc, std::uint32_t npc, std::uint32_t fn) {
        this->call(cpc, npc, fn, [&](State &v) { dispatch(v, fn, cpc, false); });
    }
    bool test_positive(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !(this->flags.cf || this->flags.zf);
    }
    std::uint32_t and_zero(std::uint32_t v) { return this->flags.logic(v & 0u, 4); }
    std::uint32_t set_esi_pte(std::uint32_t ptv, std::uint32_t used) {
        this->gp[Register::esi] = ptv + used * 8u;
        return this->gp[Register::esi];
    }
    std::uint32_t add_eax(std::uint32_t a, std::uint32_t b) {
        this->gp[Register::eax] = this->flags.plus(a, b, 4);
        return this->gp[Register::eax];
    }
    std::uint32_t call_get_phys(std::uint32_t fn) {
        this->call(0x38df0au, 0x38df10u, fn, [&](State &v) { dispatch(v, fn, 0x38df0au, false); });
        return this->gp[Register::eax];
    }
    std::uint32_t add_flags(std::uint32_t a, std::uint32_t b) { return this->flags.plus(a, b, 4); }
    std::uint32_t add_esi_8() {
        this->gp[Register::esi] = this->flags.plus(this->gp[Register::esi], 8u, 4);
        return this->gp[Register::esi];
    }
    std::uint32_t dec_flags(std::uint32_t v) { return this->flags.increment(v, 4, true); }
    bool loop_continue() const { return !this->flags.zf; }
    std::uint32_t compute_final_cnt(std::uint32_t tot, std::uint32_t rem, std::uint32_t pages) {
        auto &gp = this->gp;
        gp[Register::eax] = this->flags.minus(tot, rem, 4);
        gp[Register::eax] = this->flags.plus(gp[Register::eax], pages, 4);
        return gp[Register::eax];
    }
    bool cmp_nonzero(std::uint32_t v) { this->flags.minus(v, 0u, 4); return !this->flags.zf; }
    void dsp_write(std::uint32_t pc, std::uint32_t addr, std::uint32_t val) {
        if (auto *mmio = dynamic_cast<halo2::SourceSoundDspImageMmioTu15 *>(&this->s.memory)) {
            if (this->cursor) *this->cursor = pc;
            mmio->write_sound_dsp_mmio(pc, addr, val);
            if (this->trace) this->trace->events.push_back({1, pc, addr, 4, val});
            return;
        }
        this->store(pc, addr, 4, val);
    }
    void call_free_old(std::uint32_t va) {
        this->push(0x38df48u, va);
        this->call(0x38df4bu, 0x38df50u, logic::free_pool_target, free_child);
    }
    void zero_eax() { this->gp[Register::eax] = this->flags.logic(this->gp[Register::eax] ^ this->gp[Register::eax], 4); }
    void epilogue_and_return() {
        auto &gp = this->gp;
        gp[Register::edi] = this->pop(0x38df52u);
        gp[Register::esi] = this->pop(0x38df53u);
        gp[Register::ebx] = this->pop(0x38df54u);
        gp[Register::esp] = gp[Register::ebp];
        gp[Register::ebp] = this->pop(0x38df55u);
        this->ret(0x38df56u, 4u);
        this->publish(0x38df56u);
    }
    void mark_exceeds_capacity() { this->reached(Branch::exceeds_capacity); }
    void mark_already_large_enough() { this->reached(Branch::already_large_enough); }
    void mark_alloc_failed() { this->reached(Branch::alloc_failed); }
    void mark_pages_mapped() { this->reached(Branch::pages_mapped); }
    void mark_zero_pages() { this->reached(Branch::zero_pages); }
    void mark_freed_old() { this->reached(Branch::freed_old); }
    void mark_old_va_null() { this->reached(Branch::old_va_null); }
    void mark_no_old_block() { this->reached(Branch::no_old_block); }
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

template<class State, class Reference, class FreeChild, class Dispatch>
bool bridge(State &s, Reference reference, FreeChild free_child, Dispatch dispatch) {
    return run_owner(s, 0x38de81u, 0x38df56u, reference_mode(), verify_mode(), coverage(), summary(), reference,
                     [&](State &v, std::uint32_t *c, Trace<State> *t) {
                         return Adapter<State, FreeChild, Dispatch>(v, c, t, free_child, dispatch);
                     });
}

} // namespace halo2::native_sound_dsp_image_resize_scratch_detail
