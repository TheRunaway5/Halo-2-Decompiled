// Validate native TU1.5 animation mode & overlay resolver (1D46A0) against its
// source body in physics_live_support, source_ai_frame, and source_ai_actor.
// Covers all 24 branch outcomes, all 5 children (1D45A0, 1E3420, 1E33D0,
// 1E5810, 126200), fallback action 0x400000C, 5-step wildcard 0x30000D9 search,
// all 5 primary + 5 inherited overlay passes, bit-15 tag indices, and faults.
#include "gameplay/animation/native_tu15_animation_mode_resolve.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_animation_mode_resolve_detail;

namespace {
constexpr std::uint32_t tags_base = 0x10000000u;
constexpr std::uint32_t mgr_mem = 0x10200000u;
constexpr std::uint32_t graph_mem = 0x10210000u;
constexpr std::uint32_t inh_graph1_mem = 0x10212000u;
constexpr std::uint32_t inh_graph2_mem = 0x10214000u;
constexpr std::uint32_t inh_list_mem = 0x10220000u;
constexpr std::uint32_t anim_table1_mem = 0x10230000u;
constexpr std::uint32_t anim_table2_mem = 0x10232000u;
constexpr std::uint32_t overlay_entry_mem = 0x10240000u;
constexpr std::uint32_t overlay_empty_mem = 0x10241000u;
constexpr std::uint32_t overlay_arr_mem = 0x10242000u;
constexpr std::uint32_t lvl1_node_mem = 0x10244000u;
constexpr std::uint32_t lvl2_node_mem = 0x10245000u;
constexpr std::uint32_t in_ids_mem = 0x10250000u;
constexpr std::uint32_t out_ids_mem = 0x10251000u;
constexpr std::uint32_t out_anim_id_mem = 0x10252000u;
constexpr std::uint32_t ret_res_hit_mem = 0x10253000u;
constexpr std::uint32_t ret_res_miss_mem = 0x10254000u;
constexpr std::uint32_t scratch = 0x10600000u;

unsigned case_shape = 0;
unsigned wc_call_idx = 0;
unsigned lookup_call_idx = 0;

unsigned arg_count(std::uint32_t target) {
    if (target == 0x1d45a0u) return 2u;
    if (target == 0x1e3420u) return 8u;
    if (target == 0x1e33d0u) return 2u;
    if (target == 0x1e5810u) return 3u;
    return 0u; // 126200
}

void stub(WorldState &s, std::uint32_t target) {
    std::uint64_t h = entry_hash(s, target);
    const auto args = arg_count(target);
    for (unsigned k = 1u; k <= args; ++k) h = mix(h, r(s.memory, s.gp[4] + 4u * k));
    log_call(h);

    std::mt19937_64 rng(h);
    std::uint32_t answer = std::uint32_t(rng());
    if (target == 0x1e3420u) {
        const bool is_fallback = (s.gp[0] == 0x400000cu);
        bool hit = false;
        if (!is_fallback) {
            hit = (case_shape == 0u || case_shape >= 11u);
        } else {
            hit = (case_shape == 2u);
        }
        answer = hit ? ret_res_hit_mem : ret_res_miss_mem;
    } else if (target == 0x1e33d0u) {
        ++wc_call_idx;
        bool hit = false;
        if (case_shape == 5u && wc_call_idx == 1u) hit = true;
        else if (case_shape == 6u && wc_call_idx == 2u) hit = true;
        else if (case_shape == 7u && wc_call_idx == 3u) hit = true;
        else if (case_shape == 8u && wc_call_idx == 4u) hit = true;
        else if (case_shape == 9u && wc_call_idx == 5u) hit = true;
        answer = hit ? 1u : 0u;
    } else if (target == 0x1e5810u) {
        ++lookup_call_idx;
        const std::uint32_t tbl_ptr = r(s.memory, s.gp[4] + 4u);
        const std::uint32_t stride = r(s.memory, s.gp[4] + 12u);
        if (tbl_ptr == 0x34u) {
            answer = 0u;
        } else if (stride == 0x34u) {
            if (case_shape == 13u) answer = 0u;
            else if (case_shape == 14u) answer = overlay_empty_mem;
            else answer = overlay_entry_mem;
        } else if (tbl_ptr == lvl1_node_mem + 4u) {
            answer = (case_shape == 12u) ? 0u : lvl2_node_mem;
        } else {
            if (case_shape == 11u) answer = 0u;
            else if (case_shape == 16u && (lookup_call_idx & 1u) == 0u) answer = 0u;
            else answer = lvl1_node_mem;
        }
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
static std::uint32_t selected(std::uint32_t p, halo2::SourcePhysicsContactImage) { return p; }
static void run_1d45a0(WorldState &s) { stub(s, 0x1d45a0u); }
static void run_1e3420(WorldState &s) { stub(s, 0x1e3420u); }
static void run_1e33d0(WorldState &s) { stub(s, 0x1e33d0u); }
static void run_1e5810(WorldState &s) { stub(s, 0x1e5810u); }
static void run_126200(WorldState &s) { stub(s, 0x126200u); }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    if (target == 0x1e33d0u) stub(s, target);
    else throw std::runtime_error("Unbound animation mode resolve dispatch target");
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned index) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = index % 19u;
    case_shape = shape;
    const std::uint32_t sp = 0x20020000u + pick(16u) * 4u;

    m.put(0x4f0414u, tags_base);

    const std::uint32_t g_idx = (shape == 17u) ? 0x8001u : 1u;
    const std::uint32_t ih1_idx = (shape == 17u) ? 0x8002u : 2u;
    const std::uint32_t ih2_idx = (shape == 17u) ? 0x8003u : 3u;
    m.put(tags_base + g_idx * 16u + 8u, graph_mem);
    m.put(tags_base + ih1_idx * 16u + 8u, inh_graph1_mem);
    m.put(tags_base + ih2_idx * 16u + 8u, inh_graph2_mem);

    m.put(mgr_mem + 0x68u, (0x1000u << 16u) | g_idx);

    std::int32_t inh_cnt = 0;
    std::uint32_t flags = 0x6u;
    if (shape == 1u) flags = 0x0u;            // exact_miss_no_bit1 + wildcard_no_bit2 + return_not_found
    else if (shape == 2u) flags = 0x2u;       // fallback_action_hit + post_action_already_found
    else if (shape == 3u) flags = 0x2u;       // fallback_action_miss + wildcard_no_bit2 + return_not_found
    else if (shape == 4u) flags = 0x4u;       // exact_miss_no_bit1 + wildcard_5_miss + return_not_found
    else if (shape == 5u) flags = 0x4u;       // wildcard_1_hit
    else if (shape == 6u) flags = 0x4u;       // wildcard_2_hit
    else if (shape == 7u) flags = 0x4u;       // wildcard_3_hit
    else if (shape == 8u) flags = 0x4u;       // wildcard_4_hit
    else if (shape == 9u) flags = 0x4u;       // wildcard_5_hit
    else if (shape == 10u) flags = 0x6u;      // fallback_action_miss + wildcard_5_miss
    else if (shape == 15u) inh_cnt = 2;       // inherited_tag_valid + inherited_more + inherited_tag_none + inherited_done
    else if (shape == 16u) inh_cnt = 2;       // mixed overlay misses + inherited graphs
    else if (shape == 17u) inh_cnt = 2;       // bit-15 tag indices + both valid inherited graphs
    else if (shape == 18u) inh_cnt = 1;       // fault probes

    // Primary graph & inherited graphs.
    m.put(graph_mem + 0x4cu, std::uint32_t(inh_cnt));
    m.put(graph_mem + 0x50u, inh_list_mem);
    m.put(graph_mem + 0xb0u, anim_table1_mem);
    m.put(inh_graph1_mem + 0xb0u, anim_table2_mem);
    m.put(inh_graph2_mem + 0xb0u, anim_table2_mem);

    // Inherited list entries (stride 0x20, tag datum at +4).
    m.put(inh_list_mem + 4u, (0x2000u << 16u) | ih1_idx);
    m.put(inh_list_mem + 0x20u + 4u, (shape == 15u) ? 0xffffffffu : ((0x2000u << 16u) | ih2_idx));

    // Overlay entries: 2 animations (anim 0 has flag 0 -> skip, anim 1 has flag 1 -> call 126200).
    m.put(overlay_entry_mem + 0x24u, 2u);
    m.put(overlay_entry_mem + 0x28u, overlay_arr_mem);
    m.put(overlay_empty_mem + 0x24u, 0u);
    m.put(overlay_arr_mem + 0u, 0u);
    m.put(overlay_arr_mem + 4u, 1u);

    // Animation tables (stride 0x14 = 20, flag byte at +0x10).
    m.put(anim_table1_mem + 0u * 20u + 0x10u, std::uint8_t(0u), 1);
    m.put(anim_table1_mem + 1u * 20u + 0x10u, std::uint8_t(1u), 1);
    m.put(anim_table2_mem + 0u * 20u + 0x10u, std::uint8_t(0u), 1);
    m.put(anim_table2_mem + 1u * 20u + 0x10u, std::uint8_t(1u), 1);

    // Input/output tuples & 1e3420 result words.
    m.put(in_ids_mem + 0u, 0x01000011u);
    m.put(in_ids_mem + 4u, 0x01000022u);
    m.put(in_ids_mem + 8u, 0x01000033u);
    m.put(in_ids_mem + 12u, 0x01000044u);
    for (unsigned k = 0; k < 4u; ++k) m.put(out_ids_mem + k * 4u, 0u);
    m.put(out_anim_id_mem, 0xffffffffu);
    m.put(ret_res_hit_mem, 0x00030007u);
    m.put(ret_res_miss_mem, 0xffff0000u);

    for (unsigned k = 0; k < 64u; ++k) m.put(scratch + k * 4u, 0u);
    for (std::uint32_t at = sp - 0x80u; at < sp + 0x30u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(sp, 0x1d46a000u);
    m.put(sp + 4u, 0x11111111u);
    m.put(sp + 8u, 0x22222222u);
    m.put(sp + 12u, 0x33333333u);
    m.put(sp + 16u, 0x44444444u);
    m.put(sp + 20u, flags);
    m.put(sp + 24u, out_anim_id_mem);

    random_abi(rng, c, sp);
    c.abi.gp[0] = mgr_mem;
    c.abi.gp[1] = out_ids_mem;
    c.abi.gp[2] = in_ids_mem;

    if (shape == 18u) {
        const std::uint32_t targets[]{
            mgr_mem + 0x68u, 0x4f0414u, in_ids_mem + 4u, out_ids_mem + 4u,
            out_anim_id_mem, graph_mem + 0x4cu, graph_mem + 0x50u, graph_mem + 0xb0u,
            overlay_entry_mem + 0x24u, overlay_entry_mem + 0x28u, anim_table1_mem + 20u + 0x10u,
            inh_list_mem + 4u
        };
        m.drop(targets[pick(std::uint32_t(std::size(targets)))]);
    }
    return c;
}

bool native(WorldState &s) {
    wc_call_idx = 0u;
    lookup_call_idx = 0u;
    return owner::bridge(
        s,
        [](auto &v) { original::native_frame_misc_reference_1d46a0(v); },
        [](auto &v, std::uint32_t, std::uint32_t) { original::run_1e33d0(v); },
        [](auto &v, std::uint32_t target) {
            switch (target) {
            case 0x1d45a0u: original::run_1d45a0(v); break;
            case 0x1e3420u: original::run_1e3420(v); break;
            case 0x1e5810u: original::run_1e5810(v); break;
            case 0x126200u: original::run_126200(v); break;
            default: throw std::logic_error("Unbound animation mode resolve direct child");
            }
        });
}

void reference(WorldState &s) {
    wc_call_idx = 0u;
    lookup_call_idx = 0u;
    original::run_1d46a0(s);
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_ANIMATION_MODE_RESOLVE");
    std::mt19937 rng(0x1d46a0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        const auto c = author(rng, n);
        if (!compare(n, c, native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
