// Validate native TU1.5 sandbox object attachment update (16B4E8) against its
// source body in source_sandbox_special. Covers all 22 branch outcomes, all
// 10 direct/dispatched children, FCOMIP epsilon comparison, native_single_spill,
// bit-15 object/tag handles, x87 depth overflow, and memory faults.
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/objects/native_tu15_sandbox_object_attachment.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sandbox_object_attachment_detail;

namespace {
constexpr std::uint32_t slots_mem = 0x10000000u;
constexpr std::uint32_t objects_tbl = 0x10020000u;
constexpr std::uint32_t objects_data = 0x10021000u;
constexpr std::uint32_t unit_mem = 0x10030000u;
constexpr std::uint32_t parent_mem = 0x10031000u;
constexpr std::uint32_t scenario_mem = 0x10040000u;
constexpr std::uint32_t variants_mem = 0x10041000u;
constexpr std::uint32_t tags_tbl = 0x10050000u;
constexpr std::uint32_t tag_def_a = 0x10060000u;
constexpr std::uint32_t tag_def_b = 0x10061000u;
constexpr std::uint32_t tag_def_p = 0x10062000u;
constexpr std::uint32_t markers_a_tbl = 0x10070000u;
constexpr std::uint32_t markers_b_tbl = 0x10071000u;
constexpr std::uint32_t marker_a_mem = 0x10072000u;
constexpr std::uint32_t marker_b_mem = 0x10073000u;
constexpr std::uint32_t lookup_res_mem = 0x10074000u;
constexpr std::uint32_t out_nodes_mem = 0x10080000u;
constexpr std::uint32_t parent_nodes_mem = 0x10090000u;
constexpr std::uint32_t scratch = 0x10600000u;

unsigned case_shape = 0;
unsigned iter_remaining = 0;
unsigned e11b0_call_count = 0;

unsigned arg_count(std::uint32_t target) {
    switch (target) {
    case 0x145560u: return 1u;
    case 0x1e1390u: return 4u;
    default: return 0u;
    }
}

void stub(WorldState &s, std::uint32_t target) {
    std::uint64_t h = entry_hash(s, target);
    const auto args = arg_count(target);
    for (unsigned k = 1u; k <= args; ++k) h = mix(h, r(s.memory, s.gp[4] + 4u * k));
    if (target == 0x1d3f90u) h = mix(h, iter_remaining);
    if (target == 0x1e11b0u) h = mix(h, e11b0_call_count);
    log_call(h);

    std::mt19937_64 rng(h);
    std::uint32_t answer = std::uint32_t(rng());
    if (target == 0xcfb40u) {
        answer = (case_shape == 4u) ? ((answer & 0xffffff00u) | 1u) : (answer & 0xffffff00u);
    } else if (target == 0xb87b0u) {
        answer = (case_shape == 5u) ? (answer & 0xffffff00u) : ((answer & 0xffffff00u) | 1u);
    } else if (target == 0x1e1620u) {
        const float wv = (case_shape == 7u) ? 0.00001f : ((case_shape == 21u) ? -0.75f : 0.75f);
        s.xmm[0] = _mm_set_ss(wv);
    } else if (target == 0x1d3f90u) {
        const auto iter_ptr = s.gp[1];
        if (iter_remaining > 0u) {
            --iter_remaining;
            std::uint32_t val_b = 0x0010u + std::uint32_t(rng() % 8u);
            if (case_shape == 9u) val_b = 0xffffffffu;
            else if (case_shape == 10u) val_b = 0u;
            w(s.memory, s.observe, 0x1d3f91u, iter_ptr + 0u, 4, 0x0020u + std::uint32_t(rng() % 8u));
            w(s.memory, s.observe, 0x1d3f92u, iter_ptr + 4u, 4, val_b);
            answer = (answer & 0xffffff00u) | 1u;
        } else {
            answer = answer & 0xffffff00u;
        }
    } else if (target == 0x11e060u) {
        answer = (case_shape == 13u) ? 0u : lookup_res_mem;
    } else if (target == 0x1e11b0u) {
        const unsigned idx = e11b0_call_count++;
        if ((idx & 1u) == 0u) {
            answer = (case_shape == 16u) ? 0xffffffffu : std::uint32_t(rng() % 3u);
        } else {
            answer = (case_shape == 17u) ? 0xffffffffu : std::uint32_t(rng() % 3u);
        }
    }

    w(s.memory, s.observe, target + 1u, scratch + std::uint32_t(rng() % 64u) * 4u, 4, std::uint32_t(rng()));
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
std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
std::uint32_t native_single_spill(long double value, std::uint16_t &status) {
    std::uint32_t result;
    std::uint16_t actual;
    asm volatile("fldt %2\n\tfstps %0\n\tfnstsw %1"
        : "=m"(result), "=m"(actual) : "m"(value) : "st");
    status = (status & ~0x200u) | (actual & 0x200u);
    return result;
}
static void run_144cb0(WorldState &s) { stub(s, 0x144cb0u); }
static void run_1d3f90(WorldState &s) { stub(s, 0x1d3f90u); }
static void run_1e11b0(WorldState &s) { stub(s, 0x1e11b0u); }
static void run_1e5a50(WorldState &s) { stub(s, 0x1e5a50u); }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    switch (target) {
    case 0x11e060u:
    case 0x145560u:
    case 0x1e1390u:
    case 0x1e1620u:
    case 0xb87b0u:
    case 0xcfb40u: stub(s, target); break;
    default: throw std::runtime_error("Unbound sandbox object attachment dispatch target");
    }
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
unsigned case_iters = 0;

Case author(std::mt19937 &rng, unsigned index) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const auto fill = [&](std::uint32_t from, std::uint32_t size) {
        for (std::uint32_t at = from; at < from + size; at += 4u) m.put(at, std::uint32_t(rng()));
    };
    const auto shape = index % 26u;
    case_shape = shape;
    case_iters = (shape == 8u) ? 0u : (1u + pick(2u));
    const auto stack = 0x20020000u + pick(16u) * 4u;

    m.put(0x4f6498u, slots_mem);
    m.put(0x4ecbd0u, objects_tbl);
    m.put(0x4ecc1cu, scenario_mem);
    m.put(0x4f0414u, tags_tbl);
    m.put(0x46a0ecu, u(0.001f));

    const std::uint32_t slot_idx = pick(3u);
    const std::uint32_t slot_addr = slots_mem + slot_idx * 0x20ccu;
    fill(slot_addr, 0x40u);
    fill(slot_addr + 0x1010u, 0x20u);

    const auto unit_idx = (pick(2u) ? 0x8000u : 0u) + pick(4u);
    const auto parent_idx = (pick(2u) ? 0x8000u : 0u) + 4u + pick(4u);
    const auto tag_a_idx = (pick(2u) ? 0x8000u : 0u) + pick(4u);
    const auto tag_b_idx = (pick(2u) ? 0x8000u : 0u) + 4u + pick(4u);
    const auto tag_p_idx = (pick(2u) ? 0x8000u : 0u) + 8u + pick(4u);

    m.put(slot_addr + 0x04u, (shape == 0u) ? 0xffffffffu : ((std::uint32_t(rng()) & 0xffff0000u) | unit_idx));
    m.put(slot_addr + 0x08u, (shape == 11u) ? 0xffffffffu : ((shape == 12u) ? 5u : pick(3u)));
    m.put(slot_addr + 0x0cu, (shape == 1u) ? 0u : 1u, 1);
    m.put(slot_addr + 0x10u, (shape == 3u) ? 0xffffffffu : ((std::uint32_t(rng()) & 0xffff0000u) | parent_idx));
    m.put(slot_addr + 0x101cu, (shape == 2u) ? 1u : 0u, 1);

    fill(objects_tbl, 0x50u); m.put(objects_tbl + 0x44u, objects_data);
    fill(objects_data + 12u * unit_idx, 12u); m.put(objects_data + 12u * unit_idx + 8u, unit_mem);
    fill(objects_data + 12u * parent_idx, 12u); m.put(objects_data + 12u * parent_idx + 8u, parent_mem);

    fill(unit_mem, 0x440u);
    m.put(unit_mem + 0x33eu, 0x0080u, 2);
    m.put(unit_mem + 0x80u + 0x81u, (shape == 6u) ? 0u : 1u, 1);

    fill(parent_mem, 0x40u);
    m.put(parent_mem + 0x00u, (std::uint32_t(rng()) & 0xffff0000u) | tag_p_idx);

    fill(scenario_mem, 0x150u);
    m.put(scenario_mem + 0x138u, 3u);
    m.put(scenario_mem + 0x13cu, variants_mem);
    fill(variants_mem, 3u * 0xbcu);
    for (unsigned k = 0; k < 3u; ++k) {
        m.put(variants_mem + k * 0xbcu + 4u,
              (shape == 14u) ? 0xffffffffu : ((std::uint32_t(rng()) & 0xffff0000u) | tag_a_idx));
    }

    fill(tags_tbl + 16u * tag_a_idx, 16u); m.put(tags_tbl + 16u * tag_a_idx + 8u, tag_def_a);
    fill(tags_tbl + 16u * tag_b_idx, 16u); m.put(tags_tbl + 16u * tag_b_idx + 8u, tag_def_b);
    fill(tags_tbl + 16u * tag_p_idx, 16u); m.put(tags_tbl + 16u * tag_p_idx + 8u, tag_def_p);

    fill(tag_def_a, 0x80u); m.put(tag_def_a + 0x5cu, markers_a_tbl);
    fill(tag_def_b, 0x80u); m.put(tag_def_b + 0x5cu, markers_b_tbl);
    fill(tag_def_p, 0x80u);

    fill(lookup_res_mem, 0x10u);
    m.put(lookup_res_mem + 4u, (shape == 15u) ? 0xffffffffu : ((std::uint32_t(rng()) & 0xffff0000u) | tag_b_idx));

    for (unsigned k = 0; k < 3u; ++k) {
        fill(markers_a_tbl + 12u * k, 12u);
        m.put(markers_a_tbl + 12u * k + 4u, (shape == 18u) ? 0u : (1u + pick(3u)));
        m.put(markers_a_tbl + 12u * k + 8u, marker_a_mem);
        fill(markers_b_tbl + 12u * k, 12u);
        m.put(markers_b_tbl + 12u * k + 4u, (shape == 19u) ? 0u : (1u + pick(3u)));
        m.put(markers_b_tbl + 12u * k + 8u, marker_b_mem);
    }

    fill(marker_a_mem, 0x30u); m.put(marker_a_mem + 2u, 0x80u + pick(4u), 1);
    fill(marker_b_mem, 0x30u); m.put(marker_b_mem + 2u, 0x80u + pick(4u), 1);

    fill(out_nodes_mem, 0x40u);
    fill(parent_nodes_mem, 0x40u);
    fill(scratch, 0x100u);
    fill(stack - 0xd0u, 0xf0u);

    m.put(stack + 0x00u, 0x16b000u + pick(0x100u));
    m.put(stack + 0x04u, out_nodes_mem);
    m.put(stack + 0x08u, parent_nodes_mem);
    random_abi(rng, c, stack);
    c.abi.gp[0] = slot_idx;

    if (shape == 22u) m.drop(slots_mem);
    else if (shape == 23u) m.drop(objects_tbl);
    else if (shape == 24u) m.drop(tags_tbl);
    else if (shape == 25u) c.abi.x87_depth = (pick(2u) ? 7u : 8u);
    return c;
}

bool native(WorldState &s) {
    iter_remaining = case_iters;
    e11b0_call_count = 0;
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_16b4e8(v); },
        [](auto &v, std::uint32_t target, std::uint32_t site) { original::dispatch(v, target, site, false); },
        [](auto &v, std::uint32_t target) {
            switch (target) {
            case 0x144cb0u: original::run_144cb0(v); break;
            case 0x1d3f90u: original::run_1d3f90(v); break;
            case 0x1e11b0u: original::run_1e11b0(v); break;
            case 0x1e5a50u: original::run_1e5a50(v); break;
            default: throw std::logic_error("Unbound sandbox object attachment direct child");
            }
        },
        original::native_single_spill);
}

void reference(WorldState &s) {
    iter_remaining = case_iters;
    e11b0_call_count = 0;
    original::run_16b4e8(s);
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SANDBOX_OBJECT_ATTACHMENT");
    std::mt19937 rng(0x16b4e8u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        const auto c = author(rng, n);
        if (!compare(n, c, native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 20u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
