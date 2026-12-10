#pragma once
// Boundary adapter for sound APU hardware memory regions initialization, 38E996
// (native_tu15_sound_hardware_regions_init_systems.hpp).
// ABI: thiscall ECX = HardwareStorageObjLayout* -> EAX = HRESULT (RET 0).
// Calls direct run_38f53e, run_38a57d, run_38a603 and dispatches 0x38524F, 0x387A32, 0x38E71C.
// HALO2_REFERENCE_SOUND_HARDWARE_REGIONS_INIT=1 restores the translated body.
// HALO2_VERIFY_SOUND_HARDWARE_REGIONS_INIT=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_hardware_regions_init_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_hardware_regions_init_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_hardware_regions_init;
using Access = logic::sound_hardware_regions_init::Access;
using Outcome = logic::sound_hardware_regions_init::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_HARDWARE_REGIONS_INIT"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_HARDWARE_REGIONS_INIT"); return v; }
enum Branch : unsigned {
    reused_allocator_succeeded,
    created_allocator_succeeded,
    allocator_oom_failed,
    region_alloc_failed,
    branch_count,
};
static_assert(unsigned(Outcome::region_alloc_failed) == Branch::region_alloc_failed);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound hardware regions init"}; return v; }

inline std::uint32_t desc_site(std::uint32_t off) {
    switch (off) {
    case 0x08u: return 0x38e9dcu;
    case 0x0cu: return 0x38e9dfu;
    case 0xfffffffcu: return 0x38e9eau;
    case 0x00u: return 0x38e9edu;
    case 0x04u: return 0x38e9f0u;
    case 0x10u: return 0x38e9f3u;
    case 0x14u: return 0x38e9fau;
    case 0x18u: return 0x38e9fdu;
    case 0x1cu: return 0x38ea00u;
    case 0x20u: return 0x38ea03u;
    case 0x24u: return 0x38ea0au;
    case 0x28u: return 0x38ea0du;
    case 0x2cu: return 0x38ea10u;
    case 0x30u: return 0x38ea13u;
    case 0x34u: return 0x38ea16u;
    case 0x38u: return 0x38ea19u;
    case 0x3cu: return 0x38ea20u;
    case 0x40u: return 0x38ea23u;
    case 0x44u: return 0x38ea26u;
    case 0x48u: return 0x38ea29u;
    case 0x4cu: return 0x38ea2cu;
    case 0x50u: return 0x38ea2fu;
    case 0x54u: return 0x38ea36u;
    case 0x58u: return 0x38ea39u;
    default:    return 0x38ea40u; // 0x5c
    }
}

inline constexpr std::uint32_t sites[]{
    0x38e9b2u, 0x38e9b5u, 0x38e9b8u, 0x38e9bbu, 0x38e9c0u, 0x38e9ceu,
    0u,        0x38ea50u, 0x38ea59u, 0x38ea5cu, 0x38ea63u, 0x38ea66u,
    0x38ea71u, 0x38ea93u, 0x38eaa4u, 0x38eaacu, 0x38eab2u, 0x38eab7u,
    0x38eac0u, 0x38eacdu, 0x38ead2u, 0x38eae5u, 0x38eae8u, 0x38eaeau,
    0x38eaf7u, 0x38eb0bu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::local_hr_return_read) + 1u);

template<class State, class ScratchChild, class InitChild, class AddBlockChild, class Dispatch>
struct Adapter : Port<State> {
    ScratchChild &scratch_child;
    InitChild &init_child;
    AddBlockChild &add_block_child;
    Dispatch &dispatch_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t,
            ScratchChild &sc, InitChild &ic, AddBlockChild &abc, Dispatch &dc)
        : Port<State>(s, c, t, {}), scratch_child(sc), init_child(ic),
          add_block_child(abc), dispatch_child(dc) {}

    std::uint32_t instruction(Access a, std::uint32_t addr) const {
        if (a == Access::desc_write_rest) {
            return desc_site(addr - this->gp[ebp]);
        }
        return sites[unsigned(a)];
    }

    void prologue(std::uint32_t obj_ptr) {
        auto &gp = this->gp;
        this->push(0x38e996u, gp[ebp]);
        gp[ebp] = gp[esp] + 0xffffff88u;
        gp[esp] = this->flags.minus(gp[esp], 0x88u, 4);
        this->push(0x38e9a1u, gp[ebx]);
        this->push(0x38e9a2u, gp[esi]);
        gp[ebx] = obj_ptr;
        gp[esi] = this->flags.logic(gp[esi] ^ gp[esi], 4);
        gp[edx] = 0x2000u;
        gp[ecx] = 0x1000u;
        this->push(0x38e9b1u, gp[edi]);
    }

    std::uint32_t ebp_off(std::uint32_t off) const { return this->gp[ebp] + off; }

    std::uint32_t zero_voice_sum() {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        return this->gp[eax];
    }

    std::uint32_t accum_voice_sum(std::uint32_t sum, std::uint32_t v) {
        this->gp[eax] = this->flags.plus(sum, v, 4);
        return this->gp[eax];
    }

    bool advance_voice_off(std::uint32_t &off) {
        this->gp[esi] = this->flags.plus(off, 4u, 4);
        off = this->gp[esi];
        this->flags.minus(off, 8u, 4);
        return this->flags.cf;
    }

    std::uint32_t compute_voice_pt_bytes(std::uint32_t voice_sum) {
        auto &gp = this->gp;
        gp[esi] = 0x8000u;
        this->push(0x38e9d6u, logic::extra_scratch_pages);
        gp[eax] = this->flags.right(voice_sum, logic::page_shift, 4, false);
        gp[edi] = this->pop(0x38e9dbu);
        return gp[eax];
    }

    void set_esi_4000() { this->gp[esi] = 0x4000u; }

    std::uint32_t shift_voice_pt(std::uint32_t v) {
        this->gp[eax] = this->flags.shift(v, 3u, 4);
        return this->gp[eax];
    }

    std::uint32_t call_scratch_size() {
        this->call(0x38ea43u, 0x38ea48u, logic::scratch_size_target, scratch_child);
        return this->gp[eax];
    }

    std::uint32_t compute_scratch_bytes(std::uint32_t raw) {
        auto &gp = this->gp;
        gp[eax] = this->flags.right(raw, logic::page_shift, 4, false);
        gp[eax] = this->flags.plus(gp[eax], gp[edi], 4);
        gp[eax] = this->flags.shift(gp[eax], logic::page_shift, 4);
        return gp[eax];
    }

    std::uint32_t compute_scratch_pt(std::uint32_t aligned) {
        auto &gp = this->gp;
        gp[eax] = this->flags.right(aligned, logic::page_shift, 4, false);
        gp[eax] = this->flags.shift(gp[eax], 3u, 4);
        return gp[eax];
    }

    bool test_singleton(std::uint32_t singleton) {
        this->flags.logic(singleton & singleton, 4);
        return !this->flags.zf;
    }

    std::uint32_t call_addref_singleton(std::uint32_t singleton) {
        this->push(0x38ea6bu, singleton);
        this->push(0x38ea6cu, 0x38ea71u);
        this->enter(logic::allocator_addref_target, [&](State &st) {
            dispatch_child(st, logic::allocator_addref_target, 0x38ea6cu, false);
        });
        return this->gp[eax];
    }

    std::uint32_t call_pool_alloc() {
        this->push(0x38ea76u, 1u);
        this->push(0x38ea78u, logic::allocator_object_bytes);
        this->push(0x38ea7au, logic::allocator_pool_tag);
        this->push(0x38ea7fu, 0x38ea84u);
        this->enter(logic::pool_alloc_target, [&](State &st) {
            dispatch_child(st, logic::pool_alloc_target, 0x38ea7fu, false);
        });
        return this->gp[eax];
    }

    bool test_nonnull(std::uint32_t p) {
        this->flags.logic(p & p, 4);
        return !this->flags.zf;
    }

    std::uint32_t call_init_allocator(std::uint32_t mem) {
        this->gp[ecx] = mem;
        this->call(0x38ea8au, 0x38ea8fu, logic::allocator_init_target, init_child);
        return this->gp[eax];
    }

    std::uint32_t zero_eax() {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        return 0u;
    }

    std::uint32_t compute_alloc_hr(std::uint32_t ptr) {
        auto &gp = this->gp;
        gp[eax] = this->flags.minus(0u, ptr, 4);
        gp[eax] = this->flags.borrow(gp[eax], gp[eax], 4);
        gp[eax] = this->flags.logic(gp[eax] & logic::e_outofmemory_mask, 4);
        gp[eax] = this->flags.plus(gp[eax], logic::e_outofmemory, 4);
        return gp[eax];
    }

    std::uint32_t begin_region_loop() {
        this->gp[edi] = this->gp[ebp] + 0xfffffff4u;
        this->gp[esi] = this->flags.logic(this->gp[esi] ^ this->gp[esi], 4);
        return this->gp[edi];
    }

    bool hr_is_failed(std::uint32_t hr) {
        this->flags.minus(hr, 0u, 4);
        return this->flags.sf != this->flags.of;
    }

    void push_alloc_flags() { this->push(0x38eab5u, 4u); }

    std::uint32_t prepare_region_alloc(std::uint32_t align, std::uint32_t reg_off) {
        this->push(0x38eab7u, align);
        this->gp[ebx] = logic::region_table_base + reg_off;
        this->push(0x38eabfu, this->gp[ebx]);
        return this->gp[ebx];
    }

    std::uint32_t call_region_alloc() {
        this->push(0x38eac6u, 0x38eacbu);
        this->enter(logic::region_alloc_target, [&](State &st) {
            dispatch_child(st, logic::region_alloc_target, 0x38eac6u, false);
        });
        return this->gp[eax];
    }

    bool test_alloc_hr(std::uint32_t hr) {
        this->flags.logic(hr & hr, 4);
        return this->flags.sf == this->flags.of;
    }

    void push_block_sizes(std::uint32_t raw_size) {
        auto &gp = this->gp;
        this->push(0x38ead8u, raw_size);
        gp[eax] = this->flags.plus(raw_size, logic::page_align_bias, 4);
        gp[eax] = this->flags.right(gp[eax], logic::page_shift, 4, false);
        gp[eax] = this->flags.shift(gp[eax], logic::page_shift, 4);
        this->push(0x38eae4u, gp[eax]);
    }

    void push_region_base(std::uint32_t base_va) { this->push(0x38eae8u, base_va); }

    std::uint32_t call_add_block(std::uint32_t alloc_obj) {
        this->gp[ecx] = alloc_obj;
        this->call(0x38eaedu, 0x38eaf2u, logic::allocator_add_block_target, add_block_child);
        return this->gp[eax];
    }

    std::uint32_t negate_bool_to_flag(std::uint32_t added) {
        auto &gp = this->gp;
        gp[eax] = this->flags.minus(0u, added, 4);
        gp[eax] = this->flags.borrow(gp[eax], gp[eax], 4);
        gp[eax] = this->flags.increment(gp[eax], 4, false);
        return gp[eax];
    }

    bool advance_region_loop(std::uint32_t &reg_off, std::uint32_t &desc_cursor) {
        auto &gp = this->gp;
        gp[esi] = this->flags.plus(reg_off, logic::region_stride, 4);
        reg_off = gp[esi];
        gp[edi] = this->flags.plus(desc_cursor, 8u, 4);
        desc_cursor = gp[edi];
        this->flags.minus(reg_off, logic::region_table_bytes, 4);
        return this->flags.cf;
    }

    void finish() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0x38eb0eu);
        gp[esi] = this->pop(0x38eb0fu);
        gp[ebx] = this->pop(0x38eb10u);
        gp[ebp] = this->flags.plus(gp[ebp], 0x78u, 4);
        gp[esp] = gp[ebp];
        gp[ebp] = this->pop(0x38eb14u);
        this->ret(0x38eb15u, 0u);
        this->publish(0x38eb15u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        using enum Access;
        switch (a) {
        case singleton_read:
        case desc_size_read:
        case region_size_reload:
        case local_this_reload:
        case local_hr_return_read:
            gp[eax] = v;
            break;
        case obj_alloc_read:
            gp[ecx] = v;
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_hardware_regions_init::run(memory, *this, this->gp[ecx]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class ScratchChild, class InitChild, class AddBlockChild, class Dispatch>
bool bridge(State &s, Reference reference, ScratchChild scratch_child, InitChild init_child,
            AddBlockChild add_block_child, Dispatch dispatch_child) {
    return run_owner(s, 0x38e996u, 0x38eb15u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, ScratchChild, InitChild, AddBlockChild, Dispatch>(
                v, c, t, scratch_child, init_child, add_block_child, dispatch_child);
        });
}
} // namespace halo2::native_sound_hardware_regions_init_detail
