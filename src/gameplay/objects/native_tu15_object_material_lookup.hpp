#pragma once
// Boundary adapter for object material index lookup, 18B4C0
// (native_tu15_object_material_lookup_systems.hpp).
// ABI: EAX = object_datum, [ESP+4] = out_material_ptr (RET 4); direct child
// run_bcdf0; returns EAX = out_material_ptr.
// HALO2_REFERENCE_OBJECT_MATERIAL_LOOKUP=1 restores the translated body.
// HALO2_VERIFY_OBJECT_MATERIAL_LOOKUP=1 records the native run and replays the
// unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "gameplay/objects/native_tu15_object_material_lookup_systems.hpp"
#include "physics/runtime/native_tu15_frame_object_body.hpp"

namespace halo2::native_object_material_lookup_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_object_material_lookup;
using Access = logic::object_material_lookup::Access;
using Outcome = logic::object_material_lookup::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_OBJECT_MATERIAL_LOOKUP"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_OBJECT_MATERIAL_LOOKUP"); return v; }
enum Branch : unsigned {
    unit_shield_material,
    unit_body_material,
    unit_default_no_model,
    non_unit_no_model,
    empty_model_default,
    model_first_material,
    branch_count
};
static_assert(unsigned(Outcome::model_first_material) == Branch::model_first_material);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Object material lookup"}; return v; }

inline void set_low_word(std::uint32_t &reg, std::uint32_t v) {
    reg = (reg & 0xffff0000u) | (v & 0xffffu);
}

inline constexpr std::uint32_t sites[]{
    0x18b4c0u, 0x18b4c6u, 0x18b4cbu, 0x18b4dbu, 0x18b4dfu,
    0x18b4e1u, 0x18b4e8u, 0x18b4f8u, 0x18b507u, 0x18b514u,
    0x18b51du, 0x18b524u, 0x18b52du, 0x18b535u, 0x18b543u,
    0x18b547u, 0x18b54eu, 0x18b551u, 0x18b559u, 0x18b565u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::out_material_default) + 1u);

template<class State, class UnitLookup> struct Adapter : Port<State> {
    UnitLookup &unit_lookup;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, UnitLookup &u)
        : Port<State>(s, c, t, {}), unit_lookup(u) {}

    std::uint32_t instruction(Access a, std::uint32_t) { return sites[unsigned(a)]; }

    void push_ebx_ebp() {
        this->push(0x18b4c9u, this->gp[ebx]);
        this->push(0x18b4cau, this->gp[ebp]);
    }
    std::uint32_t out_ptr_arg_addr() const { return this->gp[esp] + 0xcu; }

    std::uint32_t object_slot_offset(std::uint32_t datum) {
        auto &gp = this->gp;
        gp[ecx] = datum;
        gp[ecx] = this->flags.logic(gp[ecx] & 0xffffu, 4);
        gp[ecx] = gp[ecx] + gp[ecx] * 2u;
        return gp[ecx] * 4u;
    }

    void push_esi() { this->push(0x18b4dau, this->gp[esi]); }
    void push_edi() { this->push(0x18b4e7u, this->gp[edi]); }

    std::uint32_t obj_tag_offset(std::uint32_t def_datum) {
        auto &gp = this->gp;
        gp[ecx] = this->flags.logic(def_datum & 0xffffu, 4);
        gp[ecx] = this->flags.shift(gp[ecx], 4u, 4);
        return gp[ecx];
    }

    std::uint32_t query_unit_object() {
        this->push(0x18b4fcu, logic::unit_query_type_mask);
        if (!native_frame_object_body::transfer_port(*this, 0x18b4feu, 0x18b503u))
            this->call(0x18b4feu, 0x18b503u, 0xbcdf0u, unit_lookup);
        this->flags.logic(this->gp[eax] & this->gp[eax], 4);
        return this->gp[eax];
    }

    bool test_shield_flag(std::uint32_t flags_byte) {
        auto &gp = this->gp;
        const std::uint32_t shifted = this->flags.right(flags_byte & 0xffu, 2u, 1, false);
        set_low_byte(gp[eax], shifted);
        this->flags.logic((gp[eax] & 0xffu) & 1u, 1);
        return !this->flags.zf;
    }

    std::uint32_t model_tag_offset(std::uint32_t model_datum) {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(model_datum & 0xffffu, 4);
        gp[eax] = this->flags.shift(gp[eax], 4u, 4);
        return gp[eax];
    }

    void pop_edi_before_model_store() { this->gp[edi] = this->pop(0x18b558u); }

    void epilogue_model() {
        auto &gp = this->gp;
        gp[esi] = this->pop(0x18b55du);
        gp[eax] = gp[ebp];
        gp[ebp] = this->pop(0x18b560u);
        gp[ebx] = this->pop(0x18b561u);
        this->ret(0x18b562u, 4u);
        this->publish(0x18b562u);
    }

    void epilogue_default() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0x18b569u);
        gp[esi] = this->pop(0x18b56au);
        gp[eax] = gp[ebp];
        gp[ebp] = this->pop(0x18b56du);
        gp[ebx] = this->pop(0x18b56eu);
        this->ret(0x18b56fu, 4u);
        this->publish(0x18b56fu);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        auto &fl = this->flags;
        using enum Access;
        switch (a) {
        case object_headers:
        case object_headers_data:
        case tag_instances_obj:
        case material_block_ptr:
            gp[edx] = v;
            break;
        case out_ptr_arg:
            gp[ebp] = v;
            break;
        case object_ptr:
            gp[esi] = v;
            break;
        case definition_datum:
        case tag_instances_model:
            gp[ecx] = v;
            break;
        case default_material_init:
        case shield_material_idx:
        case body_material_idx:
            set_low_word(gp[edi], v);
            break;
        case object_def_ptr:
            gp[ebx] = v;
            break;
        case shield_flags_byte:
            set_low_byte(gp[eax], v);
            break;
        case default_material_cmp:
            fl.minus(gp[edi] & 0xffffu, v & 0xffffu, 2);
            break;
        case model_datum:
            gp[eax] = v;
            fl.minus(v, logic::invalid_datum, 4);
            break;
        case model_def_ptr:
            gp[eax] = v;
            break;
        case material_count:
            gp[ecx] = v;
            fl.logic(v & v, 4);
            break;
        case first_material_idx:
            set_low_word(gp[eax], v);
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::object_material_lookup::resolve(memory, *this, this->gp[eax]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class UnitLookup>
bool bridge(State &s, Reference reference, UnitLookup unit_lookup) {
    return run_owner(s, 0x18b4c0u, 0x18b56fu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, UnitLookup>(v, c, t, unit_lookup); });
}
} // namespace halo2::native_object_material_lookup_detail
