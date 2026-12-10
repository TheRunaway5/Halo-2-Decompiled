// Validate native TU1.5 vehicle suspension update (F8BD0) against its source
// body in physics_live_support. Covers all 34 branch outcomes, all 7 direct and
// dispatched children (1E5160, BAD60, 185670, 16BDA0, 121E30, 18BE50, BDA50),
// damaged-region fallback, 4-tick caching (including negative signed mod 4),
// dual-NaN scalar SSE, bit-15 handles, and memory faults.
#include "native_tu15_frame_misc_harness.hpp"
#include "physics/runtime/native_tu15_vehicle_suspension_update.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_vehicle_suspension_update_detail;

namespace {
constexpr std::uint32_t objects_tbl = 0x10000000u;
constexpr std::uint32_t objects_data = 0x10001000u;
constexpr std::uint32_t tags_tbl = 0x10010000u;
constexpr std::uint32_t veh_mem = 0x10020000u;
constexpr std::uint32_t veh_tag_mem = 0x10030000u;
constexpr std::uint32_t model_tag_mem = 0x10032000u;
constexpr std::uint32_t regions_tbl_mem = 0x10034000u;
constexpr std::uint32_t game_time_mem = 0x10040000u;
constexpr std::uint32_t havok_tbl = 0x10050000u;
constexpr std::uint32_t havok_data = 0x10051000u;
constexpr std::uint32_t havok_body_mem = 0x10058000u;
constexpr std::uint32_t scratch = 0x10600000u;

unsigned case_shape = 0;
unsigned points_remaining = 0;
unsigned e121_calls = 0;

unsigned arg_count(std::uint32_t target) {
    switch (target) {
    case 0xbad60u: return 3u;
    case 0x16bda0u: return 4u;
    case 0x121e30u: return 3u;
    case 0x18be50u: return 3u;
    default: return 0u;
    }
}

void stub(WorldState &s, std::uint32_t target) {
    std::uint64_t h = entry_hash(s, target);
    const auto args = arg_count(target);
    for (unsigned k = 1u; k <= args; ++k) h = mix(h, r(s.memory, s.gp[4] + 4u * k));
    if (target == 0x1e5160u) h = mix(h, points_remaining);
    if (target == 0x121e30u) h = mix(h, e121_calls);
    log_call(h);

    std::mt19937_64 rng(h);
    std::uint32_t answer = std::uint32_t(rng());
    if (target == 0x1e5160u) {
        const auto iter = s.gp[0];
        if (points_remaining > 0u) {
            --points_remaining;
            const std::uint32_t marker = (case_shape == 3u) ? 0u : 0x1234u;
            const std::uint32_t rname = (case_shape == 5u || case_shape == 6u) ? 0xabcd0001u : 0xdead0000u;
            w(s.memory, s.observe, 0x1e5161u, iter + 0x00u, 4, marker);
            w(s.memory, s.observe, 0x1e5162u, iter + 0x04u, 4, rname);
            w(s.memory, s.observe, 0x1e5163u, iter + 0x08u, 4, u(0.25f)); // norm_x
            w(s.memory, s.observe, 0x1e5164u, iter + 0x0cu, 4, u(1.0f));  // norm_y (len)
            w(s.memory, s.observe, 0x1e5165u, iter + 0x10u, 4, u(0.2f));  // norm_z
            w(s.memory, s.observe, 0x1e5166u, iter + 0x14u, 4, u(0.15f)); // alt_x
            w(s.memory, s.observe, 0x1e5167u, iter + 0x18u, 4, u(0.8f));  // alt_y
            w(s.memory, s.observe, 0x1e5168u, iter + 0x1cu, 4, u(0.1f));  // alt_z
            w(s.memory, s.observe, 0x1e5169u, iter + 0x20u, 4, points_remaining & 3u); // susp_idx in [0..3]
            if (case_shape == 25u) {
                std::mt19937_64 fp_rng(rng());
                for (std::uint32_t off = 0x08u; off <= 0x1cu; off += 4u)
                    w(s.memory, s.observe, 0x1e516au, iter + off, 4, special_float(fp_rng));
            }
            answer = (answer & 0xffffff00u) | 1u;
        } else {
            answer = answer & 0xffffff00u;
        }
    } else if (target == 0xbad60u) {
        const auto xform = s.gp[3];
        w(s.memory, s.observe, 0xbad61u, xform + 0x00u, 2, (case_shape == 7u) ? 1u : 0u);
        if (case_shape == 25u) {
            std::mt19937_64 fp_rng(rng());
            w(s.memory, s.observe, 0xbad62u, xform + 0x60u, 4, special_float(fp_rng));
            w(s.memory, s.observe, 0xbad63u, xform + 0x64u, 4, special_float(fp_rng));
            w(s.memory, s.observe, 0xbad64u, xform + 0x68u, 4, special_float(fp_rng));
        } else {
            w(s.memory, s.observe, 0xbad62u, xform + 0x60u, 4, u(1.0f));
            w(s.memory, s.observe, 0xbad63u, xform + 0x64u, 4, u(2.0f));
            w(s.memory, s.observe, 0xbad64u, xform + 0x68u, 4, u(3.0f));
        }
        answer = (answer & 0xffff0000u) | ((case_shape == 2u) ? 0u : 1u);
    } else if (target == 0x185670u) {
        const auto ray = s.gp[0];
        if (case_shape == 15u) {
            answer = answer & 0xffffff00u;
        } else {
            float hit_t = 0.5f;
            if (case_shape == 16u) hit_t = 2.0f;       // ratio < 0 -> sweep_clamp_low
            else if (case_shape == 17u) hit_t = -1.0f; // ratio > 1 -> sweep_clamp_high
            else if (case_shape == 21u) hit_t = 0.25f; // high delta -> impact_in_range
            else if (case_shape == 22u) hit_t = 0.0f;  // huge delta -> impact_clamp_high
            else if (case_shape == 23u) hit_t = 0.5f;  // negative scale -> impact_clamp_low
            w(s.memory, s.observe, 0x185671u, ray + 0x18u, 4, u(hit_t));
            answer = (answer & 0xffffff00u) | 1u;
        }
    } else if (target == 0x16bda0u) {
        answer = (case_shape == 15u) ? ((answer & 0xffffff00u) | 1u) : (answer & 0xffffff00u);
    } else if (target == 0x121e30u) {
        ++e121_calls;
        if (case_shape == 19u) answer = (answer & 0xffffff00u) | 0x20u; // same as prev_quant 0x20
        else answer = (answer & 0xffffff00u) | 0x80u;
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
static void run_121e30(WorldState &s) { stub(s, 0x121e30u); }
static void run_16bda0(WorldState &s) { stub(s, 0x16bda0u); }
static void run_185670(WorldState &s) { stub(s, 0x185670u); }
static void run_18be50(WorldState &s) { stub(s, 0x18be50u); }
static void run_1e5160(WorldState &s) { stub(s, 0x1e5160u); }
static void run_bad60(WorldState &s) { stub(s, 0xbad60u); }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    if (target == 0xbda50u) stub(s, target);
    else throw std::runtime_error("Unbound vehicle suspension dispatch target");
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
unsigned case_points = 0;

Case author(std::mt19937 &rng, unsigned index) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const auto fill = [&](std::uint32_t from, std::uint32_t size) {
        for (std::uint32_t at = from; at < from + size; at += 4u) m.put(at, std::uint32_t(rng()));
    };
    const auto shape = index % 29u;
    case_shape = shape;
    case_points = (shape == 1u) ? 0u : (1u + pick(2u));
    const auto stack = 0x20020000u + pick(16u) * 4u;

    m.put(0x4ecbd0u, objects_tbl);
    m.put(0x4f0414u, tags_tbl);
    m.put(0x51df54u, game_time_mem);
    m.put(0x52be5cu, havok_tbl);
    m.put(0x46a0d0u, u(1.0f));
    m.put(0x46a0c4u, u(1.0f / 255.0f));
    m.put(0x46a0ccu, u(0.5f));
    m.put(0x456918u, u((shape == 21u || shape == 22u || shape == 23u) ? 0.1f : 5.0f));
    m.put(0x46aae8u, u((shape == 23u) ? -2.0f : ((shape == 22u) ? 10.0f : 0.5f)));
    m.put(0x474d08u, 0x11111111u);
    m.put(0x474ce8u, 0x22222222u);

    const auto obj_idx = (pick(2u) ? 0x8000u : 0u) + pick(4u);
    const auto vtag_idx = (pick(2u) ? 0x8000u : 0u) + pick(4u);
    const auto mtag_idx = (pick(2u) ? 0x8000u : 0u) + 4u + pick(4u);
    const auto hcomp_idx = (pick(2u) ? 0x8000u : 0u) + pick(4u);

    fill(objects_tbl, 0x50u); m.put(objects_tbl + 0x44u, objects_data);
    fill(objects_data + 12u * obj_idx, 12u);
    m.put(objects_data + 12u * obj_idx + 8u, veh_mem);

    fill(tags_tbl + 16u * vtag_idx, 16u); m.put(tags_tbl + 16u * vtag_idx + 8u, veh_tag_mem);
    fill(tags_tbl + 16u * mtag_idx, 16u); m.put(tags_tbl + 16u * mtag_idx + 8u, model_tag_mem);

    fill(veh_mem, 0x400u);
    m.put(veh_mem + 0x00u, (std::uint32_t(rng()) & 0xffff0000u) | vtag_idx);
    m.put(veh_mem + 0x7cu, u(0.0f));
    m.put(veh_mem + 0x80u, u(0.0f));
    m.put(veh_mem + 0x84u, u(1.0f));
    m.put(veh_mem + 0xb4u, (shape == 12u) ? 0xffffffffu : ((std::uint32_t(rng()) & 0xffff0000u) | hcomp_idx));
    m.put(veh_mem + 0x118u, 20u, 2); // 20 / 10 = 2 -> *2 = +4
    m.put(veh_mem + 0x11au, 0x0200u, 2); // regions base = veh_mem + 0x204
    m.put(veh_mem + 0x12au, 0x0140u, 2); // vehicle_sub = veh_mem + 0x140
    m.put(veh_mem + 0x140u + 0x68u, (std::uint32_t(rng()) & 0xffff0000u) | mtag_idx);
    m.put(veh_mem + 0x204u + 1u * 8u + 1u, (shape == 6u) ? 0x05u : 0x01u, 1); // dmg_state for idx 1
    for (unsigned k = 0; k < 4u; ++k) {
        m.put(veh_mem + 0x390u + k, (shape == 10u) ? 0xffu : 0x40u, 1);
        m.put(veh_mem + 0x398u + k, (shape == 18u) ? 0xffu : 0x20u, 1);
    }

    fill(veh_tag_mem, 0x300u);
    m.put(veh_tag_mem + 0x288u, (shape == 21u || shape == 22u || shape == 23u) ? 0x00010001u : 0xffffffffu);
    m.put(veh_tag_mem + 0x2acu, (shape == 0u) ? 1u : 0u, 1);
    m.put(veh_tag_mem + 0x2f0u, (shape == 4u) ? 0u : 2u);
    m.put(veh_tag_mem + 0x2f4u, regions_tbl_mem);

    fill(regions_tbl_mem, 2u * 0x4cu);
    m.put(regions_tbl_mem + 0x44u, 0x11111111u);
    m.put(regions_tbl_mem + 0x48u, 0xffffffffu);
    m.put(regions_tbl_mem + 0x4cu + 0x42u, 3u, 2);
    m.put(regions_tbl_mem + 0x4cu + 0x44u, 0xabcd0001u);
    m.put(regions_tbl_mem + 0x4cu + 0x48u, 1u);

    fill(model_tag_mem, 0x40u);
    fill(game_time_mem, 0x20u);
    std::uint32_t tick = 0u; // tick + susp_idx: force sweep on shapes 9,12..25
    if (shape == 9u) tick = 0xfffffffcu; // negative tick -> tick_mod_neg & sweep!
    else if (shape == 10u || shape == 11u) tick = 1u; // non-multiple of 4 -> cached!
    else if (shape == 24u) tick = 0xfffffffdu; // negative non-multiple of 4 -> tick_mod_neg + cached!
    m.put(game_time_mem + 8u, tick);

    fill(havok_tbl, 0x50u); m.put(havok_tbl + 0x44u, havok_data);
    const std::uint32_t h_entry = havok_data + hcomp_idx * 160u;
    fill(h_entry, 0xa0u);
    m.put(h_entry + 4u, (shape == 13u) ? 0u : 0x20u); // bit 5 active
    m.put(h_entry + 0x9cu, (shape == 14u) ? 0u : havok_body_mem);
    fill(havok_body_mem, 0x40u);

    if (shape == 25u) {
        std::mt19937_64 fp_rng(rng());
        m.put(veh_mem + 0x7cu, special_float(fp_rng));
        m.put(veh_mem + 0x80u, special_float(fp_rng));
        m.put(veh_mem + 0x84u, special_float(fp_rng));
        m.put(0x46a0c4u, special_float(fp_rng));
        m.put(0x46a0ccu, special_float(fp_rng));
        m.put(0x46aae8u, special_float(fp_rng));
    }

    fill(scratch, 0x100u);
    fill(stack - 0x110u, 0x130u);
    const bool update_flag = !(shape == 8u || shape == 20u);
    m.put(stack + 0x00u, 0x0f8000u + pick(0x100u));
    m.put(stack + 0x04u, (std::uint32_t(rng()) & 0xffff0000u) | obj_idx);
    m.put(stack + 0x08u, update_flag ? 1u : 0u);
    random_abi(rng, c, stack);

    if (shape == 26u) m.drop(objects_tbl);
    else if (shape == 27u) m.drop(tags_tbl);
    else if (shape == 28u) m.drop(havok_tbl);
    return c;
}

bool native(WorldState &s) {
    points_remaining = case_points;
    e121_calls = 0;
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_f8bd0(v); },
        [](auto &v, std::uint32_t target, std::uint32_t site) { original::dispatch(v, target, site, false); },
        [](auto &v, std::uint32_t target) {
            switch (target) {
            case 0x121e30u: original::run_121e30(v); break;
            case 0x16bda0u: original::run_16bda0(v); break;
            case 0x185670u: original::run_185670(v); break;
            case 0x18be50u: original::run_18be50(v); break;
            case 0x1e5160u: original::run_1e5160(v); break;
            case 0xbad60u: original::run_bad60(v); break;
            default: throw std::logic_error("Unbound vehicle suspension direct child");
            }
        });
}

void reference(WorldState &s) {
    points_remaining = case_points;
    e121_calls = 0;
    original::run_f8bd0(s);
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_VEHICLE_SUSPENSION_UPDATE");
    std::mt19937 rng(0xf8bd0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        const auto c = author(rng, n);
        if (!compare(n, c, native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 21u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
