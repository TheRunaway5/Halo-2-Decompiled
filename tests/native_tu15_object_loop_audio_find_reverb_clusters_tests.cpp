// Validate native TU1.5 object loop audio nearby reverb cluster finder (190A80).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_object_loop_audio_find_reverb_clusters.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_object_loop_audio_find_reverb_clusters_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;
thread_local float g_cluster_dist = 1.0f;
thread_local float g_portal_dist = 2.0f;

void invoke_stub(WorldState &s, std::uint32_t target, std::uint32_t) {
    const auto h = entry_hash(s, target);
    log_call(h);
    std::mt19937_64 random(h);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, target, kScratch, 4, acc ^ target ^ std::uint32_t(h));
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    if (target != 0x220200u) s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);

    switch (target) {
    case 0x253070u:
        s.xmm[0] = _mm_set_ss(g_cluster_dist);
        s.gp[4] += 4u;
        break;
    case 0x14dd70u:
        s.xmm[0] = _mm_set_ss(g_portal_dist);
        s.gp[4] += 4u;
        break;
    case 0x140910u:
        s.gp[4] += 16u;
        break;
    case 0x220200u:
        s.gp[0] = std::bit_cast<std::uint32_t>(-6.0f);
        s.gp[4] += 4u;
        break;
    default:
        throw std::runtime_error("unexpected target");
    }
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
namespace x87 = halo2::native_object_loop_audio_x87;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static long double native_fldl2e() { return x87::fldl2e(); }
static long double native_frndint(long double x, std::uint16_t &st) { return x87::frndint(x, st); }
static long double native_f2xm1(long double x, std::uint16_t &st) { return x87::f2xm1(x, st); }
static long double native_fscale(long double x, long double e, std::uint16_t &st) { return x87::fscale(x, e, st); }
static std::uint32_t native_single_spill(long double x, std::uint16_t &st) {
    return halo2::native_tu15_x87::single_spill(x, st);
}
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool) { invoke_stub(s, t, p); }
[[maybe_unused]] static void run_253070(WorldState &s) { invoke_stub(s, 0x253070u, 0x190b98u); }
[[maybe_unused]] static void run_14dd70(WorldState &s) { invoke_stub(s, 0x14dd70u, 0x190bb2u); }
[[maybe_unused]] static void run_220200(WorldState &s) { invoke_stub(s, 0x220200u, 0x190f17u); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
void put_f32(Memory &m, std::uint32_t a, float v) { m.put(a, std::bit_cast<std::uint32_t>(v)); }

Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (rng() % 8u) * 4u;
    const std::uint32_t bsp = 0x10010000u;
    const std::uint32_t clusters = 0x10011000u;
    const std::uint32_t portals = 0x10012000u;
    const std::uint32_t reverb_envs = 0x10013000u;
    const std::uint32_t vis_groups = 0x10014000u;
    const std::uint32_t portal_refs = 0x10014400u;
    const std::uint32_t point = 0x10015000u;
    const std::uint32_t out_env = 0x10015100u;
    const std::uint32_t out_gain = 0x10015200u;
    const std::uint32_t out_portal = 0x10015300u;
    const std::uint32_t out_cluster = 0x10015400u;
    const std::uint32_t out_count = 0x10015500u;

    for (std::uint32_t a = stack - 0x500u; a < stack + 0x80u; a += 4u) m.put(a, std::uint32_t(rng()));
    for (std::uint32_t a = clusters; a < clusters + 0x400u; a += 4u) m.put(a, 0u);
    for (std::uint32_t a = portals; a < portals + 0x200u; a += 4u) m.put(a, 0u);
    for (std::uint32_t a = reverb_envs; a < reverb_envs + 0x200u; a += 4u) m.put(a, 0u);
    for (std::uint32_t a = out_env; a < out_count + 0x40u; a += 4u) m.put(a, 0u);
    m.put(kScratch, std::uint32_t(rng()));

    put_f32(m, 0x455b0cu, -64.0f);
    put_f32(m, 0x455b14u, 2.3025851f);
    put_f32(m, 0x45695cu, 1.0e30f);
    put_f32(m, 0x46a0d0u, 1.0f);
    put_f32(m, 0x46a0e4u, 3.0f);
    put_f32(m, 0x46a0ecu, 0.0001f);
    put_f32(m, 0x46a11cu, 2.0f);
    put_f32(m, 0x46a12cu, 0.05f);
    put_f32(m, 0x46a180u, 0.0001f);

    m.put(bsp + 0x60u, portals);
    m.put(bsp + 0xa0u, clusters);
    m.put(bsp + 0xdcu, 2u); // env count
    m.put(bsp + 0xe0u, reverb_envs);
    m.put(bsp + 0x154u, vis_groups);

    // Cluster 0 has env 0, Cluster 1 has env 1
    m.put(clusters + 0u * 0xb0u + 0x74u, 0u, 2);
    m.put(clusters + 0u * 0xb0u + 0x7au, 0u, 2);
    m.put(clusters + 1u * 0xb0u + 0x74u, 1u, 2);
    m.put(clusters + 1u * 0xb0u + 0x7au, 0u, 2);

    // Vis group 0 lists portal 0 linking to cluster 1
    m.put(vis_groups + 4u, 1u);
    m.put(vis_groups + 8u, portal_refs);
    m.put(portal_refs + 0u, 0u, 2);
    m.put(portals + 0u, 1u, 2);
    m.put(portals + 0x18u, 0u, 1);

    // Reverb env 0 and 1 radii (stride 72 = 9*8)
    put_f32(m, reverb_envs + 0u * 72u + 0x28u, 10.0f);
    put_f32(m, reverb_envs + 1u * 72u + 0x28u, 10.0f);

    const unsigned sc = n % 6u;
    std::uint32_t arg_gain = out_gain;
    std::uint32_t arg_portal = out_portal;
    std::uint32_t arg_cluster = out_cluster;
    std::uint32_t arg_count = out_count;
    g_cluster_dist = 1.0f;
    g_portal_dist = 2.0f;

    if (sc == 0u) {
        m.put(bsp + 0xdcu, 0u);
    } else if (sc == 1u) {
        m.put(clusters + 0u * 0xb0u + 0x74u, 0xffffu, 2);
        m.put(vis_groups + 4u, 0u);
    } else if (sc == 2u) {
        m.put(clusters + 0u * 0xb0u + 0x74u, 0xffffu, 2);
        m.put(vis_groups + 4u, 0u);
        arg_count = 0u;
    } else if (sc == 3u) {
        arg_gain = 0u;
    } else if (sc == 4u) {
        put_f32(m, reverb_envs + 0u * 72u + 0x28u, 10.0f);
        put_f32(m, reverb_envs + 1u * 72u + 0x28u, 8.0f);
        g_cluster_dist = 1.5f;
        g_portal_dist = 2.5f;
    } else {
        // Radius <= kSmallEps -> step gain path!
        put_f32(m, reverb_envs + 0u * 72u + 0x28u, 0.0f);
        put_f32(m, reverb_envs + 1u * 72u + 0x28u, 0.0f);
        put_f32(m, 0x46a180u, 0.00001f); // clamped radius < 0.0001f!
    }

    m.put(stack, 0x190fe0u);
    m.put(stack + 4u, bsp);
    m.put(stack + 8u, 0u);
    m.put(stack + 12u, point);
    put_f32(m, stack + 16u, 100.0f);
    m.put(stack + 20u, out_env);
    m.put(stack + 24u, arg_gain);
    m.put(stack + 28u, arg_portal);
    m.put(stack + 32u, arg_cluster);
    m.put(stack + 36u, arg_count);
    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(
        s, [](auto &v) { original::native_frame_misc_reference_190a80(v); },
        [](auto &v, std::uint32_t t, std::uint32_t p) { invoke_stub(v, t, p); });
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_OBJECT_LOOP_AUDIO_FIND_REVERB_CLUSTERS");
    std::mt19937 rng(0x190a80u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, original::run_190a80, t)) return 1;
    }
    auto fc = author(rng, 4u);
    fc.memory.drop(0x100100a0u);
    if (!compare(cases, fc, native, original::run_190a80, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 4u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
