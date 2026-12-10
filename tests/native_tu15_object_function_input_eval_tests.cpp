// Validate native TU1.5 object function input evaluator (BEC50) against its
// source body in physics_live_support. Covers all 37 branch outcomes, all 10
// direct children (BAC00, C1F90, BEAA0, BEB00, BEB40, BEB90, BEBE0, BE9A0,
// C3910, 15B2D0), compiled symbol resolution, FPATAN, FCOMIP, UCOMISS+PF,
// dual-NaN scalar SSE, bit-15 handles, x87 depth overflow, and memory faults.
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/objects/native_tu15_object_function_input_eval.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_object_function_input_eval_detail;

namespace {
constexpr std::uint32_t objects_tbl = 0x10000000u;
constexpr std::uint32_t objects_data = 0x10001000u;
constexpr std::uint32_t tags_tbl = 0x10010000u;
constexpr std::uint32_t obj_mem = 0x10020000u;
constexpr std::uint32_t obj_tag_mem = 0x10022000u;
constexpr std::uint32_t model_tag_mem = 0x10024000u;
constexpr std::uint32_t world_state_mem = 0x10030000u;
constexpr std::uint32_t game_engine_mem = 0x10031000u;
constexpr std::uint32_t timers_mem = 0x10032000u;
constexpr std::uint32_t vel_out_mem = 0x10034000u;
constexpr std::uint32_t out_val_mem = 0x10040000u;
constexpr std::uint32_t out_act_mem = 0x10041000u;
constexpr std::uint32_t scratch = 0x10600000u;

unsigned case_shape = 0;

unsigned arg_count(std::uint32_t target) {
    switch (target) {
    case 0x15b2d0u:
    case 0xbac00u:
    case 0xbe9a0u:
    case 0xc1f90u: return 1u;
    default: return 0u;
    }
}

void stub(WorldState &s, std::uint32_t target) {
    std::uint64_t h = entry_hash(s, target);
    const auto args = arg_count(target);
    for (unsigned k = 1u; k <= args; ++k) h = mix(h, r(s.memory, s.gp[4] + 4u * k));
    log_call(h);

    std::mt19937_64 rng(h);
    std::uint32_t answer = std::uint32_t(rng());
    if (target == 0xbac00u) {
        answer = vel_out_mem;
    } else if (target == 0xc1f90u) {
        s.xmm[0] = (case_shape == 34u) ? _mm_set_ss(f(0x7fc11111u)) : _mm_set_ss(0.5f);
    } else if (target == 0xbe9a0u) {
        const auto dst = r(s.memory, s.gp[4] + 4u);
        w(s.memory, s.observe, 0xbe9a1u, dst, 4, u(0.4f));
        answer = (answer & 0xffffff00u) | 1u; // sets bl = 1 -> exit_force!
    } else if (target == 0x15b2d0u) {
        s.xmm[0] = _mm_set_ss((case_shape == 20u) ? 0.0f : 0.75f);
    } else if (target == 0xbeaa0u || target == 0xbeb00u || target == 0xbeb40u ||
               target == 0xbeb90u || target == 0xbebe0u || target == 0xc3910u) {
        const float v = (target == 0xbeaa0u) ? -0.5f : ((target == 0xbeb00u) ? 2.5f : 0.5f);
        s.xmm[0] = _mm_set_ss(v);
    }

    w(s.memory, s.observe, target + 2u, scratch + std::uint32_t(rng() % 64u) * 4u, 4, std::uint32_t(rng()));
    s.gp[0] = answer;
    s.gp[1] = std::uint32_t(rng());
    s.gp[2] = std::uint32_t(rng());
    s.flags.load(std::uint32_t(rng()) & 0x8d5u);
    if (policy & 1u) _mm_setcsr(_mm_getcsr() | std::uint32_t(rng() % 64u));
    s.gp[4] += 4u + 4u * args;
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
template<class Mem>
std::uint32_t source_object_function_compiled_symbol_tu15(const Mem &, std::uint32_t, std::uint32_t orig) {
    return orig;
}
long double native_fpatan(long double y, long double x) { return owner::x87_fpatan(y, x); }
static void run_15b2d0(WorldState &s) { stub(s, 0x15b2d0u); }
static void run_bac00(WorldState &s) { stub(s, 0xbac00u); }
static void run_be9a0(WorldState &s) { stub(s, 0xbe9a0u); }
static void run_beaa0(WorldState &s) { stub(s, 0xbeaa0u); }
static void run_beb00(WorldState &s) { stub(s, 0xbeb00u); }
static void run_beb40(WorldState &s) { stub(s, 0xbeb40u); }
static void run_beb90(WorldState &s) { stub(s, 0xbeb90u); }
static void run_bebe0(WorldState &s) { stub(s, 0xbebe0u); }
static void run_c1f90(WorldState &s) { stub(s, 0xc1f90u); }
static void run_c3910(WorldState &s) { stub(s, 0xc3910u); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
constexpr std::uint32_t all_syms[]{
    0xf0005aau, // 0: LCG random
    0x30005a6u, // 1: const 1
    0x40005a7u, // 2: const 0
    0x500055bu, // 3: flag 10a bit2 == 0 -> 1
    0x500055bu, // 4: flag 10a bit2 == 1 -> 0
    0x700055cu, // 5: bac00 eps -> 1
    0x700055cu, // 6: bac00 atan -> c1f90
    0x700055du, // 7: region total <= 0
    0x700055du, // 8: region neg clamp
    0x700055du, // 9: region hi clamp
    0x700055du, // 10: region in range
    0x70006bau, // 11: bebe0
    0x90006b5u, // 12: beaa0 (<0 clamp)
    0xa0006b6u, // 13: beb00 (>1 clamp)
    0xa0006b9u, // 14: mid_sub 0 -> 1
    0xc0006b7u, // 15: mid_sub 1 -> beb40 (0xa0006b9 + 0x1fffffe = 0xc0006b7)
    0xc0006b8u, // 16: mid_sub 2 -> beb90 (0xc0006b7 + 1)
    0xd000558u, // 17: field ec
    0xd0005ffu, // 18: be9a0 (exit_force!)
    0xf000559u, // 19: field f0
    0xf0005acu, // 20: alive 15b2d0 == 0
    0xf0005acu, // 21: alive f0 != 0 (and NaN test)
    0xf0005acu, // 22: alive f0 == 0 -> 1
    0x100006b4u,// 23: const 1
    0x13000556u,// 24: field f8
    0x130006bbu,// 25: c3910
    0x15000557u,// 26: field f4
    0x170005fbu,// 27: be9a0 range
    0x1800055au,// 28: field f0 - 1
    0x180005fcu,// 29: high_sub 0 -> be9a0
    0x1a00071au,// 30: high_sub 1 -> timer 70 (0x180005fc + 0x200011e)
    0x1a00071bu,// 31: high_sub 2 -> timer 74
    0x1a00071cu,// 32: timer 78
    0x1a00071du,// 33: timer 7c
    0x700055cu, // 34: dual-NaN on bac00->c1f90 mul/add
    0x1d0005fdu,// 35: be9a0 high range
    0x00000001u,// 36: unknown low
    0x1fffffffu,// 37: unknown high
    0x19000000u,// 38: unknown high_sub
};

Case author(std::mt19937 &rng, unsigned index) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const auto fill = [&](std::uint32_t from, std::uint32_t size) {
        for (std::uint32_t at = from; at < from + size; at += 4u) m.put(at, std::uint32_t(rng()));
    };
    const auto shape = index % 43u;
    case_shape = shape;
    const auto stack = 0x20020000u + pick(16u) * 4u;

    m.put(0x4ecbd0u, objects_tbl);
    m.put(0x4f0414u, tags_tbl);
    m.put(0x4ecc20u, world_state_mem);
    m.put(0x4f3218u, game_engine_mem);
    m.put(0x4eabc4u, timers_mem);
    m.put(0x46a0d0u, u(1.0f));
    m.put(0x46a0ccu, (shape == 34u) ? 0xffc33333u : u(0.5f));
    m.put(0x46a0f8u, u(0.01f));
    m.put(0x46a614u, (shape == 34u) ? 0x7fc22222u : u(0.15915494f));
    m.put(0x46a0c8u, u(4294967296.0f));
    m.put(0x46a160u, u(1.0f / 65536.0f));

    const auto obj_idx = (pick(2u) ? 0x8000u : 0u) + pick(4u);
    const auto otag_idx = (pick(2u) ? 0x8000u : 0u) + pick(4u);
    const auto mtag_idx = (pick(2u) ? 0x8000u : 0u) + 4u + pick(4u);

    fill(objects_tbl, 0x50u); m.put(objects_tbl + 0x44u, objects_data);
    fill(objects_data + 12u * obj_idx, 12u);
    m.put(objects_data + 12u * obj_idx + 8u, obj_mem);

    fill(tags_tbl + 16u * otag_idx, 16u); m.put(tags_tbl + 16u * otag_idx + 8u, obj_tag_mem);
    fill(tags_tbl + 16u * mtag_idx, 16u); m.put(tags_tbl + 16u * mtag_idx + 8u, model_tag_mem);

    fill(obj_mem, 0x160u);
    m.put(obj_mem + 0x00u, (std::uint32_t(rng()) & 0xffff0000u) | otag_idx);
    m.put(obj_mem + 0xaau, 1u, 1); // 1 << 1 = 2 (in mask 3!)
    m.put(obj_mem + 0xb1u, (shape == 8u) ? 0xfdu : ((shape == 9u) ? 0x10u : 0x02u), 1);
    m.put(obj_mem + 0xecu, u(0.6f));
    if (shape == 21u) m.put(obj_mem + 0xf0u, ((index / 43u) & 1u) ? 0x7fc00001u : u(0.5f));
    else if (shape == 22u) m.put(obj_mem + 0xf0u, 0u);
    else if (shape == 28u) m.put(obj_mem + 0xf0u, u(1.4f));
    else m.put(obj_mem + 0xf0u, u(0.3f));
    m.put(obj_mem + 0xf4u, u(0.4f));
    m.put(obj_mem + 0xf8u, u(0.8f));
    m.put(obj_mem + 0x10au, (shape == 4u) ? 0x04u : 0x00u, 1);
    m.put(obj_mem + 0x13cu, 0x1234u);

    fill(obj_tag_mem, 0x50u);
    m.put(obj_tag_mem + 0x38u, (std::uint32_t(rng()) & 0xffff0000u) | mtag_idx);
    fill(model_tag_mem, 0x60u);
    m.put(model_tag_mem + 0x50u, (shape == 7u) ? 0u : 5u);

    fill(world_state_mem, 0x30u);
    fill(game_engine_mem, 0x20u);
    m.put(game_engine_mem + 8u, 2u);
    fill(timers_mem, 0x90u);
    m.put(timers_mem + 0x70u, u(0.25f));
    m.put(timers_mem + 0x74u, u(0.50f));
    m.put(timers_mem + 0x78u, u(0.75f));
    m.put(timers_mem + 0x7cu, u(0.90f));

    fill(vel_out_mem, 0x20u);
    m.put(vel_out_mem + 0x04u, u(0.6f));
    m.put(vel_out_mem + 0x08u, u(0.8f));
    m.put(vel_out_mem + 0x0cu, u((shape == 5u || shape == 34u) ? 0.001f : -0.5f)); // negative tests fabs!

    fill(out_val_mem, 0x10u);
    fill(out_act_mem, 0x10u);
    fill(scratch, 0x100u);
    fill(stack - 0x40u, 0x60u);

    const std::uint32_t sym = (shape < std::size(all_syms)) ? all_syms[shape] : 0xf0005aau;
    m.put(stack + 0x00u, 0x0be000u + pick(0x100u));
    m.put(stack + 0x04u, (std::uint32_t(rng()) & 0xffff0000u) | obj_idx);
    m.put(stack + 0x08u, sym);
    m.put(stack + 0x0cu, out_val_mem);
    m.put(stack + 0x10u, out_act_mem);
    random_abi(rng, c, stack);
    if (c.abi.x87_depth > 5u && shape != 42u) c.abi.x87_depth = pick(5u);

    if (shape == 39u) m.drop(objects_tbl);
    else if (shape == 40u) m.drop(out_val_mem);
    else if (shape == 41u) m.drop(out_act_mem);
    else if (shape == 42u) c.abi.x87_depth = 6u + pick(3u);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_bec50(v); },
        [](auto &v, std::uint32_t target) {
            switch (target) {
            case 0x15b2d0u: original::run_15b2d0(v); break;
            case 0xbac00u: original::run_bac00(v); break;
            case 0xbe9a0u: original::run_be9a0(v); break;
            case 0xbeaa0u: original::run_beaa0(v); break;
            case 0xbeb00u: original::run_beb00(v); break;
            case 0xbeb40u: original::run_beb40(v); break;
            case 0xbeb90u: original::run_beb90(v); break;
            case 0xbebe0u: original::run_bebe0(v); break;
            case 0xc1f90u: original::run_c1f90(v); break;
            case 0xc3910u: original::run_c3910(v); break;
            default: throw std::logic_error("Unbound object function input eval direct child");
            }
        },
        [](const auto &mem, std::uint32_t pc, std::uint32_t orig) {
            return original::source_object_function_compiled_symbol_tu15(mem, pc, orig);
        });
}

void reference(WorldState &s) { original::run_bec50(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_OBJECT_FUNCTION_INPUT_EVAL");
    std::mt19937 rng(0xbec50u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        const auto c = author(rng, n);
        if (!compare(n, c, native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 6u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
