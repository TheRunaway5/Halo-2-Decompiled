#pragma once

#include "gameplay/weapons/native_tu15_projectile_length_measure.hpp"
#include "physics/runtime/native_tu15_portal_predicate_leaves.hpp"
#include "physics/runtime/native_tu15_two_bone_solve.hpp"

namespace halo2::native_projectile_contact_transform {

namespace detail {
using physics_world_runtime_detail::WorldState;
using namespace physics_step_detail;
using native_tu15_leaves::ordered_mul_ss;
using native_tu15_leaves::ordered_add_ss;

class Frame {
    struct RecordSites {
        unsigned origin, load_x, destination, save_x, load_y, save_y, load_z, save_z, marker;
    };
    WorldState &state;
    decltype(WorldState::gp) &gp = state.gp;
    decltype(WorldState::xmm) &x = state.xmm;
    static constexpr unsigned eax = 0, ecx = 1, edx = 2, ebx = 3, esp = 4, ebp = 5, esi = 6, edi = 7;

    void at(unsigned pc) { state.instruction_literal(pc); }
    std::uint32_t local(unsigned offset) const { return gp[esp] + offset; }
    std::uint32_t load(unsigned pc, std::uint32_t address) {
        at(pc);
        return r(state.memory, address, 4);
    }
    void save(unsigned pc, std::uint32_t address, std::uint32_t value) {
        at(pc);
        w(state.memory, state.observe, pc, address, 4, value);
    }
    void push(unsigned pc, unsigned reg) {
        at(pc);
        native_two_bone_solve::push_word(state, pc, gp[reg]);
    }
    void pop(unsigned pc, unsigned reg) { at(pc); gp[reg] = state.pop(); }
    __m128 scalar(unsigned pc, std::uint32_t address) { return _mm_set_ss(f(load(pc, address))); }
    void save_scalar(unsigned pc, unsigned offset, unsigned source) {
        save(pc, gp[eax] + offset, u(_mm_cvtss_f32(x[source])));
    }

    void record_origin(unsigned offset, std::uint32_t marker, const RecordSites &site) {
        at(site.origin); gp[edi] = gp[ecx];
        gp[ebx] = load(site.load_x, gp[edi]);
        at(site.destination); gp[edx] = gp[eax] + offset;
        save(site.save_x, gp[edx], gp[ebx]);
        gp[ebx] = load(site.load_y, gp[edi] + 4u);
        save(site.save_y, gp[edx] + 4u, gp[ebx]);
        gp[edi] = load(site.load_z, gp[edi] + 8u);
        save(site.save_z, gp[edx] + 8u, gp[edi]);
        save(site.marker, gp[eax] + offset + 0x18u, marker);
    }

    void initialize_origins() {
        push(0x179230u, ecx);
        push(0x179231u, ebx);
        push(0x179232u, ebp);
        push(0x179233u, esi);
        push(0x179234u, edi);
        at(0x179235u); gp[esi] = gp[edx];
        at(0x179237u); gp[edx] = gp[ecx];
        gp[ebx] = load(0x179239u, gp[edx]);
        at(0x17923bu); gp[edi] = gp[eax];
        save(0x17923du, gp[edi], gp[ebx]);
        gp[ebx] = load(0x17923fu, gp[edx] + 4u);
        save(0x179242u, gp[edi] + 4u, gp[ebx]);
        gp[edx] = load(0x179245u, gp[edx] + 8u);
        save(0x179248u, gp[edi] + 8u, gp[edx]);
        save(0x17924bu, gp[eax] + 0x18u, 0x60000b8u);

        record_origin(0x1cu, 0x700054cu, {0x179252u,0x179254u,0x179256u,0x179259u,0x17925bu,0x17925eu,0x179261u,0x179264u,0x179267u});
        record_origin(0x38u, 0x8000550u, {0x17926eu,0x179270u,0x179272u,0x179275u,0x179277u,0x17927au,0x17927du,0x179280u,0x179283u});
        record_origin(0x54u, 0xa0000bfu, {0x17928au,0x17928cu,0x17928eu,0x179291u,0x179293u,0x179296u,0x179299u,0x17929cu,0x17929fu});
        record_origin(0x70u, 0x70000c0u, {0x1792a6u,0x1792a8u,0x1792aau,0x1792adu,0x1792afu,0x1792b2u,0x1792b5u,0x1792b8u,0x1792bbu});

        gp[edi] = load(0x1792c5u, gp[ecx]);
        at(0x1792c7u); gp[edx] = gp[eax] + 0x8cu;
        save(0x1792cdu, gp[edx], gp[edi]);
        gp[edi] = load(0x1792cfu, gp[ecx] + 4u);
        save(0x1792d2u, gp[edx] + 4u, gp[edi]);
        gp[ecx] = load(0x1792d5u, gp[ecx] + 8u);
        save(0x1792d8u, gp[edx] + 8u, gp[ecx]);
        gp[ecx] = load(0x1792dbu, local(0x18u));
        save(0x1792dfu, gp[eax] + 0xa4u, 0x20000cau);
    }

    void initialize_directions() {
        gp[ebx] = load(0x1792e9u, gp[ecx]);
        x[0] = scalar(0x1792ebu, 0x46a0dcu);
        at(0x1792f3u); gp[edx] = gp[eax] + 0xcu;
        at(0x1792f6u); gp[edi] = gp[edx];
        save(0x1792f8u, gp[edi], gp[ebx]);
        gp[ebx] = load(0x1792fau, gp[ecx] + 4u);
        save(0x1792fdu, gp[edi] + 4u, gp[ebx]);
        gp[ecx] = load(0x179300u, gp[ecx] + 8u);
        save(0x179303u, gp[edi] + 8u, gp[ecx]);
        at(0x179306u); gp[ecx] = gp[eax] + 0x28u;
        at(0x179309u); gp[edi] = gp[esi];
        gp[ebp] = load(0x17930bu, gp[edi]);
        at(0x17930du); gp[ebx] = gp[ecx];
        save(0x17930fu, gp[ebx], gp[ebp]);
        gp[ebp] = load(0x179311u, gp[edi] + 4u);
        save(0x179314u, gp[ebx] + 4u, gp[ebp]);
        gp[edi] = load(0x179317u, gp[edi] + 8u);
        save(0x17931au, gp[ebx] + 8u, gp[edi]);

        x[1] = scalar(0x17931du, gp[esi]);
        at(0x179321u); x[1] = ordered_mul_ss(x[1], x[0]);
        save_scalar(0x179325u, 0x44u, 1);
        x[1] = scalar(0x17932au, gp[esi] + 4u);
        at(0x17932fu); x[1] = ordered_mul_ss(x[1], x[0]);
        save_scalar(0x179333u, 0x48u, 1);
        x[1] = scalar(0x179338u, gp[esi] + 8u);
        at(0x17933du); x[1] = ordered_mul_ss(x[1], x[0]);
        save_scalar(0x179341u, 0x4cu, 1);
    }

    void reflect_direction() {
        x[0] = scalar(0x179346u, gp[ecx] + 4u);
        x[0] = ordered_mul_ss(x[0], scalar(0x17934bu, gp[edx] + 4u));
        x[1] = scalar(0x179350u, gp[ecx] + 8u);
        x[1] = ordered_mul_ss(x[1], scalar(0x179355u, gp[edx] + 8u));
        x[2] = scalar(0x17935au, gp[ecx]);
        at(0x17935eu); x[0] = ordered_add_ss(x[0], x[1]);
        x[1] = scalar(0x179362u, gp[ecx]);
        x[1] = ordered_mul_ss(x[1], scalar(0x179366u, gp[edx]));
        at(0x17936au); x[0] = ordered_add_ss(x[0], x[1]);
        x[0] = ordered_mul_ss(x[0], scalar(0x17936eu, 0x46a11cu));

        x[1] = scalar(0x179376u, gp[edx]);
        at(0x17937au); x[1] = ordered_mul_ss(x[1], x[0]);
        at(0x17937eu); x[2] = _mm_sub_ss(x[2], x[1]);
        save_scalar(0x179382u, 0x60u, 2);
        x[2] = scalar(0x179387u, gp[ecx] + 4u);
        at(0x17938cu); x[1] = x[0];
        x[1] = ordered_mul_ss(x[1], scalar(0x17938fu, gp[edx] + 4u));
        at(0x179394u); x[2] = _mm_sub_ss(x[2], x[1]);
        save_scalar(0x179398u, 0x64u, 2);
        x[1] = scalar(0x17939du, gp[edx] + 8u);
        at(0x1793a2u); x[1] = ordered_mul_ss(x[1], x[0]);
        x[0] = scalar(0x1793a6u, gp[ecx] + 8u);
        at(0x1793abu); x[0] = _mm_sub_ss(x[0], x[1]);
        save_scalar(0x1793afu, 0x68u, 0);
    }

    void normalize_incident_direction() {
        native_projectile_length_measure::measure(state, gp[ecx], local(0x10u), 0x1793b4u, 0x1793d8u);
        at(0x1793e4u);
        if (!state.flags.cf && !state.flags.zf) return;
        x[0] = scalar(0x1793e6u, 0x46a0d0u);
        x[0] = _mm_div_ss(x[0], scalar(0x1793eeu, local(0x10u)));
        at(0x1793f4u); x[1] = x[0];
        x[1] = ordered_mul_ss(x[1], scalar(0x1793f7u, gp[ecx]));
        save_scalar(0x1793fbu, 0x28u, 1);
        at(0x1793ffu); x[1] = x[0];
        x[1] = ordered_mul_ss(x[1], scalar(0x179402u, gp[ecx] + 4u));
        x[0] = ordered_mul_ss(x[0], scalar(0x179407u, gp[ecx] + 8u));
        save_scalar(0x17940cu, 0x2cu, 1);
        save_scalar(0x179411u, 0x30u, 0);
    }

    void restore_normal_and_axes() {
        gp[ecx] = load(0x179416u, local(0x18u));
        gp[esi] = load(0x17941au, gp[ecx]);
        save(0x17941cu, gp[edx], gp[esi]);
        gp[esi] = load(0x17941eu, gp[ecx] + 4u);
        save(0x179421u, gp[edx] + 4u, gp[esi]);
        gp[ecx] = load(0x179424u, gp[ecx] + 8u);
        save(0x179427u, gp[edx] + 8u, gp[ecx]);
        gp[ecx] = load(0x17942au, 0x474d1cu);
        gp[esi] = load(0x179430u, gp[ecx]);
        at(0x179432u); gp[edx] = gp[eax] + 0x7cu;
        save(0x179435u, gp[edx], gp[esi]);
        gp[esi] = load(0x179437u, gp[ecx] + 4u);
        save(0x17943au, gp[edx] + 4u, gp[esi]);
        gp[ecx] = load(0x17943du, gp[ecx] + 8u);
        save(0x179440u, gp[edx] + 8u, gp[ecx]);
        gp[edx] = load(0x179443u, 0x474d10u);
        gp[ecx] = load(0x179449u, gp[edx]);
        at(0x17944bu); gp[eax] = state.flags.plus(gp[eax], 0x98u, 4);
        save(0x179450u, gp[eax], gp[ecx]);
        gp[ecx] = load(0x179452u, gp[edx] + 4u);
        pop(0x179455u, edi);
        pop(0x179456u, esi);
        save(0x179457u, gp[eax] + 4u, gp[ecx]);
        gp[edx] = load(0x17945au, gp[edx] + 8u);
        pop(0x17945du, ebp);
        save(0x17945eu, gp[eax] + 8u, gp[edx]);
        pop(0x179461u, ebx);
        pop(0x179462u, ecx);
        at(0x179463u); state.pop(); gp[esp] += 4u;
    }

public:
    explicit Frame(WorldState &state) : state(state) {}

    void run() {
        initialize_origins();
        initialize_directions();
        reflect_direction();
        normalize_incident_direction();
        restore_normal_and_axes();
    }
};
} // namespace detail

inline void build(physics_world_runtime_detail::WorldState &state) { detail::Frame(state).run(); }

} // namespace halo2::native_projectile_contact_transform
