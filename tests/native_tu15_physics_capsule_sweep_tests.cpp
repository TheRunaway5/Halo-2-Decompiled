// Validate native TU1.5 Havok capsule/sphere contact collector (185190) against
// its source body in physics_live_support. Covers all 24 branch outcomes, all
// 4 virtual vtable+0x14 calls, 14CE30, 184C50, 186C10, 1F66D0, 185A00, 1D7530,
// 1D75B0, dual-NaN scalar SSE, BSP/instanced-geometry/dynamic-body paths, and faults.
#include "native_tu15_frame_misc_harness.hpp"
#include "physics/runtime/native_tu15_physics_capsule_sweep.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_physics_capsule_sweep_detail;

namespace {
constexpr std::uint32_t collector_mem = 0x10000000u;
constexpr std::uint32_t out_array_mem = 0x10001000u;
constexpr std::uint32_t hit_info_mem = 0x10003000u;
constexpr std::uint32_t target_cd_mem = 0x10004000u;
constexpr std::uint32_t parent_cd_mem = 0x10004200u;
constexpr std::uint32_t sphere_cd_mem = 0x10005000u;
constexpr std::uint32_t sphere_parent_mem = 0x10005200u;
constexpr std::uint32_t target_shape_mem = 0x10006000u;
constexpr std::uint32_t sphere_shape_mem = 0x10006200u;
constexpr std::uint32_t sphere_sub_mem = 0x10006400u;
constexpr std::uint32_t sp_parent_shape_mem = 0x10006600u;
constexpr std::uint32_t filter_obj_mem = 0x10006800u;
constexpr std::uint32_t vt_target_mem = 0x10007000u;
constexpr std::uint32_t vt_sphere_mem = 0x10007100u;
constexpr std::uint32_t vt_sp_parent_mem = 0x10007200u;
constexpr std::uint32_t entity_mem = 0x10008000u;
constexpr std::uint32_t props_mem = 0x10008200u;
constexpr std::uint32_t dyn_root_mem = 0x10008400u;
constexpr std::uint32_t sbsp_mem = 0x10009000u;
constexpr std::uint32_t inst_tbl_mem = 0x10009400u;
constexpr std::uint32_t inst_defs_mem = 0x10009800u;
constexpr std::uint32_t inst_surfs_mem = 0x10009c00u;
constexpr std::uint32_t bsp_coll_mem = 0x1000a000u;
constexpr std::uint32_t bsp_surfs_mem = 0x1000a400u;
constexpr std::uint32_t mat_word_mem = 0x1000b000u;
constexpr std::uint32_t scratch = 0x10600000u;

constexpr std::uint32_t fn_target_type = 0x900001u;
constexpr std::uint32_t fn_sphere_type = 0x900002u;
constexpr std::uint32_t fn_sp_parent_type = 0x900003u;

unsigned case_shape = 0;

unsigned arg_count(std::uint32_t target) {
    switch (target) {
    case 0x14ce30u: return 1u;
    case 0x185a00u: return 2u;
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
    if (target == fn_target_type) {
        if (case_shape == 5u || case_shape == 6u || case_shape == 19u || case_shape == 20u) answer = 0x10u;
        else answer = 0x18u;
    } else if (target == fn_sphere_type) {
        answer = (case_shape == 7u) ? 3u : 4u;
    } else if (target == fn_sp_parent_type) {
        answer = (case_shape == 9u) ? 9u : 2u;
    } else if (target == 0x14ce30u) {
        const auto plane_out = s.gp[0];
        if (case_shape == 22u) {
            std::mt19937_64 fp_rng(rng());
            for (unsigned k = 0; k < 4u; ++k)
                w(s.memory, s.observe, 0x14ce31u, plane_out + 4u * k, 4, special_float(fp_rng));
        } else {
            const float sign = (case_shape == 15u || case_shape == 17u) ? -1.0f : 1.0f;
            w(s.memory, s.observe, 0x14ce31u, plane_out + 0u, 4, u(0.0f));
            w(s.memory, s.observe, 0x14ce31u, plane_out + 4u, 4, u(0.0f));
            w(s.memory, s.observe, 0x14ce31u, plane_out + 8u, 4, u(sign));
            w(s.memory, s.observe, 0x14ce31u, plane_out + 12u, 4, u(0.0f));
        }
    } else if (target == 0x1f66d0u) {
        answer = mat_word_mem;
    } else if (target == 0x186c10u) {
        answer = dyn_root_mem;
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
static void run_14ce30(WorldState &s) { stub(s, 0x14ce30u); }
static void run_184c50(WorldState &s) { stub(s, 0x184c50u); }
static void run_186c10(WorldState &s) { stub(s, 0x186c10u); }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    switch (target) {
    case fn_target_type:
    case fn_sphere_type:
    case fn_sp_parent_type:
    case 0x185a00u:
    case 0x1d7530u:
    case 0x1d75b0u:
    case 0x1f66d0u: stub(s, target); break;
    default: throw std::runtime_error("Unbound physics capsule sweep dispatch target");
    }
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned index) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const auto fill = [&](std::uint32_t from, std::uint32_t size) {
        for (std::uint32_t at = from; at < from + size; at += 4u) m.put(at, std::uint32_t(rng()));
    };
    const auto shape = index % 26u;
    case_shape = shape;
    const auto stack = 0x20020000u + pick(16u) * 4u;

    m.put(0x4ecc18u, sbsp_mem);
    m.put(0x4ecc10u, bsp_coll_mem);
    m.put(0x46a0e8u, 0u);

    fill(collector_mem, 0x30u);
    m.put(collector_mem + 0x08u, out_array_mem);
    m.put(collector_mem + 0x0cu, u((shape == 21u) ? 2.0f : 0.0f)); // min_nz
    m.put(collector_mem + 0x10u, 8u); // max_slots
    m.put(collector_mem + 0x14u, (shape == 8u) ? 0x12345u : 0xffffffffu); // ignore_object

    fill(out_array_mem, 10u * 0x3cu);
    for (unsigned k = 0; k < 10u; ++k)
        m.put(out_array_mem + k * 0x3cu + 4u, u((shape == 12u) ? 0.1f : 100.0f));

    fill(hit_info_mem, 0x30u);
    m.put(hit_info_mem + 0x00u, u(1.0f));
    m.put(hit_info_mem + 0x04u, u(2.0f));
    m.put(hit_info_mem + 0x08u, u(3.0f));
    m.put(hit_info_mem + 0x0cu, u(0.5f));
    m.put(hit_info_mem + 0x10u, u(0.0f));
    m.put(hit_info_mem + 0x14u, u(0.0f));
    m.put(hit_info_mem + 0x18u, u(1.0f));
    m.put(hit_info_mem + 0x20u, sphere_cd_mem);
    m.put(hit_info_mem + 0x24u, target_cd_mem);

    const bool has_parent = (shape == 0u || shape == 1u);
    fill(target_cd_mem, 0x40u);
    fill(parent_cd_mem, 0x40u);
    const std::uint32_t root = has_parent ? parent_cd_mem : target_cd_mem;
    m.put(target_cd_mem + 0x00u, target_shape_mem);
    m.put(target_cd_mem + 0x0cu, has_parent ? parent_cd_mem : 0u);
    m.put(parent_cd_mem + 0x0cu, 0u);
    m.put(root + 0x18u, (shape == 1u) ? 2u : 1u);
    m.put(root + 0x20u, (shape == 2u) ? 0u : entity_mem);

    fill(entity_mem, 0x40u);
    m.put(entity_mem + 0x30u, props_mem);
    m.put(entity_mem + 0x34u, (shape == 4u) ? 0u : 2u);
    fill(props_mem, 0x20u);
    m.put(props_mem + 0x00u, 0x1000u);
    m.put(props_mem + 0x08u, (shape == 4u) ? 0x1001u : 0x2001u);
    m.put(props_mem + 0x0cu, (shape == 8u) ? 0x12345u : 0x55555u);

    fill(target_shape_mem, 0x20u);
    m.put(target_shape_mem + 0x00u, vt_target_mem);
    std::uint32_t tkey = (1u << 29) | 0x0001u; // world BSP surface
    if (shape == 5u || shape == 6u) tkey = filter_obj_mem; // > 16 -> dereferences +0x1e
    else if (shape == 9u) tkey = 2u; // in [1..16] for slot adjust
    else if (shape == 13u || shape == 19u || shape == 20u) tkey = 0u; // bsp_zero_key / skip filter for dyn body
    else if (shape == 16u || shape == 17u || shape == 22u) tkey = (2u << 29) | (1u << 16) | 1u; // instanced geom
    m.put(target_shape_mem + 0x08u, tkey);

    fill(filter_obj_mem, 0x30u);
    m.put(filter_obj_mem + 0x1eu, (shape == 5u) ? 0x01u : 0xffu, 1);

    fill(sphere_cd_mem, 0x20u);
    m.put(sphere_cd_mem + 0x00u, sphere_shape_mem);
    std::uint32_t s_slot = 1u;
    if (shape == 10u) s_slot = 0xffffffffu;
    else if (shape == 11u) s_slot = 10u;
    m.put(sphere_cd_mem + 0x04u, s_slot);
    m.put(sphere_cd_mem + 0x08u, sphere_sub_mem);
    m.put(sphere_cd_mem + 0x0cu, (shape == 9u) ? sphere_parent_mem : 0u);

    fill(sphere_parent_mem, 0x10u);
    m.put(sphere_parent_mem + 0x00u, sp_parent_shape_mem);
    fill(sp_parent_shape_mem, 0x20u);
    m.put(sp_parent_shape_mem + 0x00u, vt_sp_parent_mem);
    m.put(sp_parent_shape_mem + 0x08u, 1u); // +8 - 8 = 0 adjustment (valid slot!)

    fill(sphere_shape_mem, 0x20u);
    m.put(sphere_shape_mem + 0x00u, vt_sphere_mem);
    m.put(sphere_shape_mem + 0x0cu, u(0.25f));

    fill(sphere_sub_mem, 0x60u);
    m.put(sphere_sub_mem + 0x50u, u(0.0f));
    m.put(sphere_sub_mem + 0x54u, u(0.0f));
    m.put(sphere_sub_mem + 0x58u, u(2.0f));

    fill(vt_target_mem, 0x20u); m.put(vt_target_mem + 0x14u, fn_target_type);
    fill(vt_sphere_mem, 0x20u); m.put(vt_sphere_mem + 0x14u, fn_sphere_type);
    fill(vt_sp_parent_mem, 0x20u); m.put(vt_sp_parent_mem + 0x14u, fn_sp_parent_type);

    fill(dyn_root_mem, 0x30u);
    m.put(dyn_root_mem + 0x18u, (shape == 19u) ? 1u : 2u);
    m.put(dyn_root_mem + 0x20u, (shape == 19u) ? entity_mem : 0u);

    fill(sbsp_mem, 0x160u);
    m.put(sbsp_mem + 0x13cu, inst_defs_mem);
    m.put(sbsp_mem + 0x144u, inst_tbl_mem);
    fill(inst_tbl_mem, 0x200u);
    for (unsigned k = 0; k < 4u; ++k) {
        const std::uint32_t base = inst_tbl_mem + k * 0x58u;
        m.put(base + 0x00u, u(1.0f));
        m.put(base + 0x04u, u(1.0f)); m.put(base + 0x08u, u(0.0f)); m.put(base + 0x0cu, u(0.0f));
        m.put(base + 0x10u, u(0.0f)); m.put(base + 0x14u, u(1.0f)); m.put(base + 0x18u, u(0.0f));
        m.put(base + 0x1cu, u(0.0f)); m.put(base + 0x20u, u(0.0f)); m.put(base + 0x24u, u(1.0f));
        m.put(base + 0x28u, u(0.0f)); m.put(base + 0x2cu, u(0.0f)); m.put(base + 0x30u, u(0.0f));
        m.put(base + 0x34u, (k == 1u) ? 1u : 0u, 2);
    }
    const std::uint32_t inst1 = inst_tbl_mem + 0x58u;

    fill(inst_defs_mem, 0x200u);
    m.put(inst_defs_mem + 0x9cu, inst_surfs_mem);
    m.put(inst_defs_mem + 0xc8u + 0x9cu, inst_surfs_mem);
    fill(inst_surfs_mem, 0x20u);

    fill(bsp_coll_mem, 0x40u);
    m.put(bsp_coll_mem + 0x2cu, bsp_surfs_mem);
    fill(bsp_surfs_mem, 0x20u);
    m.put(bsp_surfs_mem + 8u + 4u, (shape == 14u) ? 0x20u : 0x00u, 1);

    if (shape == 22u) {
        std::mt19937_64 fp_rng(rng());
        for (std::uint32_t off = 0u; off <= 0x30u; off += 4u)
            m.put(inst1 + off, special_float(fp_rng));
        m.put(sphere_sub_mem + 0x50u, special_float(fp_rng));
        m.put(sphere_sub_mem + 0x54u, special_float(fp_rng));
        m.put(sphere_sub_mem + 0x58u, special_float(fp_rng));
        m.put(hit_info_mem + 0x0cu, 0x7fc11111u);
        m.put(sphere_shape_mem + 0x0cu, 0xffc22222u);
    }

    fill(mat_word_mem, 0x10u);
    fill(scratch, 0x100u);
    fill(stack - 0x80u, 0xa0u);

    m.put(stack + 0x00u, 0x185000u + pick(0x100u));
    m.put(stack + 0x04u, hit_info_mem);
    random_abi(rng, c, stack);
    c.abi.gp[1] = collector_mem;

    if (shape == 23u) m.drop(hit_info_mem);
    else if (shape == 24u) m.drop(target_cd_mem);
    else if (shape == 25u) m.drop(collector_mem);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_185190(v); },
        [](auto &v, std::uint32_t target, std::uint32_t site) { original::dispatch(v, target, site, false); },
        [](auto &v, std::uint32_t target) {
            switch (target) {
            case 0x14ce30u: original::run_14ce30(v); break;
            case 0x184c50u: original::run_184c50(v); break;
            case 0x186c10u: original::run_186c10(v); break;
            default: throw std::logic_error("Unbound physics capsule sweep direct child");
            }
        });
}

void reference(WorldState &s) { original::run_185190(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_PHYSICS_CAPSULE_SWEEP");
    std::mt19937 rng(0x185190u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        const auto c = author(rng, n);
        if (!compare(n, c, native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 14u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
