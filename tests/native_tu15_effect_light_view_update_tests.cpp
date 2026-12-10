// Validate native TU1.5 effect light view fade updater (C3300) against
// its source body in source_effect_light_view_tu15_generated.cpp.
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/effects/native_tu15_effect_light_view_update.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_effect_light_view_update_detail;

namespace {
constexpr std::uint32_t lights_arr_base = 0x10000000u;
constexpr std::uint32_t lights_data_base = 0x10010000u;
constexpr std::uint32_t tags_base = 0x10020000u;
constexpr std::uint32_t def_base = 0x10030000u;
constexpr std::uint32_t scratch = 0x10040000u;

void fade_child(WorldState &s) {
    auto hash = entry_hash(s, 0xc2a80u);
    const std::uint32_t arg_rad = r(s.memory, s.gp[4] + 4u, 4);
    const std::uint32_t arg_tbl = r(s.memory, s.gp[4] + 8u, 4);
    hash = mix(hash, arg_rad);
    hash = mix(hash, arg_tbl);
    log_call(hash);
    const std::uint32_t call_idx = r(s.memory, scratch, 4);
    w(s.memory, s.observe, 0xc2a80u, scratch, 4, call_idx + 1u);
    w(s.memory, s.observe, 0xc2a80u, scratch + 4u + (call_idx % 5u) * 4u, 4, std::uint32_t(hash));
    // Overwrite stack arg_rad just like real c2a80 spills excess there
    w(s.memory, s.observe, 0xc2a80u, s.gp[4] + 4u, 4, std::uint32_t(hash ^ 0x55aa55aau));
    const std::uint32_t out_bits = r(s.memory, scratch + 0x20u + (call_idx % 5u) * 4u, 4);
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.xmm[0] = _mm_set_ss(f(out_bits));
    s.xmm[1] = _mm_set_ss(f(std::uint32_t(random())));
    s.xmm[2] = _mm_set_ss(f(std::uint32_t(random())));
    s.xmm[3] = _mm_set_ss(f(std::uint32_t(random())));
    s.xmm[4] = _mm_set_ss(f(std::uint32_t(random())));
    s.xmm[5] = _mm_set_ss(f(std::uint32_t(random())));
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 12u; // ret 8
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void run_c2a80(WorldState &s) { fade_child(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 10u;
    const auto stack = 0x20010200u + pick(32u) * 4u;

    for (std::uint32_t at = stack - 0x40u; at < stack + 0x40u; at += 4u)
        m.put(at, std::uint32_t(rng()));

    const std::uint32_t light_idx = pick(8u);
    const std::uint32_t light_datum = ((rng() & 0xffffu) << 16u) | light_idx;
    const std::uint32_t light = lights_data_base + light_idx * 0x110u;

    const std::uint32_t tag_idx = pick(32u);
    const std::uint32_t tag_datum = ((rng() & 0xffffu) << 16u) | tag_idx;
    const std::uint32_t def = def_base + pick(4u) * 0x100u;

    std::mt19937_64 fp_rng(rng());
    m.put(0x4ecbdcu, lights_arr_base);
    m.put(lights_arr_base + 0x44u, lights_data_base);
    m.put(0x4f0414u, tags_base);
    m.put(tags_base + tag_idx * 16u + 8u, def);

    m.put(0x46a110u, shape == 8u ? special_float(fp_rng) : u(2.0f));
    m.put(0x46a100u, shape == 8u ? special_float(fp_rng) : u(1.5f));
    m.put(0x46a0d0u, shape == 8u ? special_float(fp_rng) : u(1.0f));
    m.put(0x46a0ccu, shape == 8u ? special_float(fp_rng) : u(0.5f));

    m.put(light + 0x04u, tag_datum);
    m.put(light + 0x34u, shape == 8u ? special_float(fp_rng) : u(1.0f + float(pick(10u)) * 0.5f));
    m.put(light + 0xf8u, 0u);
    m.put(light + 0xfcu, 0u);
    m.put(light + 0x100u, 0u);
    m.put(light + 0x104u, 0u);
    m.put(light + 0x108u, 0u);

    m.put(def + 0xb8u, static_cast<std::uint16_t>(int(pick(9u)) - 4), 2);
    m.put(def + 0xbau, static_cast<std::uint16_t>(int(pick(9u)) - 4), 2);
    m.put(def + 0xbcu, static_cast<std::uint16_t>(int(pick(9u)) - 4), 2);

    float fades[5]{0.5f, 0.5f, 0.4f, 0.5f, 0.7f};
    switch (shape) {
    case 0: // keep_both: f1 <= f0, f3 <= f1
        fades[0] = 0.8f; fades[1] = 0.6f; fades[3] = 0.4f;
        break;
    case 1: // clamp_f8_only: f1 > f0 (f8 becomes f0), f3 <= f0
        fades[0] = 0.5f; fades[1] = 0.9f; fades[3] = 0.3f;
        break;
    case 2: // clamp_104_only: f1 <= f0, f3 > f1
        fades[0] = 0.8f; fades[1] = 0.4f; fades[3] = 0.7f;
        break;
    case 3: // clamp_both: f1 > f0 (f8 becomes f0), f3 > f0
        fades[0] = 0.4f; fades[1] = 0.9f; fades[3] = 0.6f;
        break;
    case 4: // exact tie: f1 == f0, f3 == f1 -> keep_both
        fades[0] = 0.5f; fades[1] = 0.5f; fades[3] = 0.5f;
        break;
    case 5: // f1 > f0, f3 == f0 (clamped f8!) -> clamp_f8_only (tests reading post-clamp f8!)
        fades[0] = 0.4f; fades[1] = 0.8f; fades[3] = 0.4f;
        break;
    case 6: // f1 > f0, f0 < f3 < f1 -> clamp_both (tests reading post-clamp f8!)
        fades[0] = 0.3f; fades[1] = 0.9f; fades[3] = 0.6f;
        break;
    case 7: // random floats
        for (float &v : fades) v = float(pick(20u)) * 0.1f;
        break;
    case 8: // special floats / NaNs
        break;
    default: // fault injection
        break;
    }

    m.put(scratch, 0u);
    for (unsigned k = 0; k < 5u; ++k) {
        m.put(scratch + 4u + k * 4u, 0u);
        m.put(scratch + 0x20u + k * 4u, shape == 8u ? special_float(fp_rng) : u(fades[k]));
    }

    m.put(stack + 0u, 0xc3631u);
    if (shape == 9u) {
        const std::uint32_t drops[]{0x4ecbdcu, 0x4f0414u, light + 0x04u, def + 0xb8u, 0x46a0ccu};
        m.drop(drops[pick(5u)]);
    }

    random_abi(rng, c, stack);
    c.abi.gp[2] = light_datum; // EDX
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_c3300(v); }, fade_child);
}
void reference(WorldState &s) { original::run_c3300(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_EFFECT_LIGHT_VIEW_UPDATE");
    std::mt19937 rng(0xc3300u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
