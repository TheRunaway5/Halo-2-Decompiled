// Validate native TU1.5 object loop audio background sound updater (18DC70).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_object_loop_audio_update_background_sounds.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_object_loop_audio_update_background_sounds_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;
thread_local std::uint32_t g_bg_count = 0u;
thread_local std::uint32_t g_alloc_ret = 0x00010002u;
thread_local float g_portal_dist = 2.0f;

void invoke_stub(WorldState &s, std::uint32_t target, std::uint32_t) {
    const auto h = entry_hash(s, target);
    log_call(h);
    std::mt19937_64 random(h);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, target, kScratch, 4, acc ^ target ^ std::uint32_t(h));
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);

    switch (target) {
    case 0x190520u: {
        // 9 args on stack: [esp+4]=bsp, [esp+8]=cluster, [esp+12]=pos, [esp+16]=20.0f,
        // [esp+20]=env_idx_out, [esp+24]=gain_out, [esp+28]=portal_out, [esp+32]=cluster_out, [esp+36]=count_out
        const std::uint32_t env_out = r(s.memory, s.gp[4] + 20u, 4);
        const std::uint32_t gain_out = r(s.memory, s.gp[4] + 24u, 4);
        const std::uint32_t por_out = r(s.memory, s.gp[4] + 28u, 4);
        const std::uint32_t clu_out = r(s.memory, s.gp[4] + 32u, 4);
        const std::uint32_t cnt_out = r(s.memory, s.gp[4] + 36u, 4);
        w(s.memory, s.observe, target, cnt_out, 4, g_bg_count);
        for (unsigned i = 0; i < g_bg_count; ++i) {
            w(s.memory, s.observe, target, env_out + i * 4u, 4, i);
            w(s.memory, s.observe, target, gain_out + i * 4u, 4, std::bit_cast<std::uint32_t>(-6.0f));
            w(s.memory, s.observe, target, por_out + i * 4u, 4, (i == 0) ? 0xffffffffu : 0u);
            w(s.memory, s.observe, target, clu_out + i * 4u, 4, (i == 0) ? 1u : 2u);
        }
        s.gp[4] += 40u;
        break;
    }
    case 0x14dd70u:
        s.xmm[0] = _mm_set_ss(g_portal_dist);
        s.gp[4] += 4u;
        break;
    case 0x16e6a0u:
        s.gp[0] = g_alloc_ret;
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
static long double native_fldlg2() { return x87::fldlg2(); }
static long double native_fyl2x(long double y, long double x, std::uint16_t &st) { return x87::fyl2x(y, x, st); }
static long double native_frndint(long double x, std::uint16_t &st) { return x87::frndint(x, st); }
static long double native_f2xm1(long double x, std::uint16_t &st) { return x87::f2xm1(x, st); }
static long double native_fscale(long double x, long double e, std::uint16_t &st) { return x87::fscale(x, e, st); }
static std::uint32_t native_single_spill(long double x, std::uint16_t &st) {
    return halo2::native_tu15_x87::single_spill(x, st);
}
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool) { invoke_stub(s, t, p); }
[[maybe_unused]] static void run_190520(WorldState &s) { invoke_stub(s, 0x190520u, 0x18dcdau); }
[[maybe_unused]] static void run_14dd70(WorldState &s) { invoke_stub(s, 0x14dd70u, 0x18de22u); }
[[maybe_unused]] static void run_16e6a0(WorldState &s) { invoke_stub(s, 0x16e6a0u, 0x18e381u); }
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
    const std::uint32_t portals = 0x10010400u;
    const std::uint32_t bg_envs = 0x10011000u;
    const std::uint32_t tag_tbl = 0x10012000u;
    const std::uint32_t override_def = 0x10012400u;
    const std::uint32_t loop_hdr = 0x10013000u;
    const std::uint32_t loop_data = 0x10013400u;
    const std::uint32_t loop_bits = 0x10013800u;
    const std::uint32_t env_hist = 0x10014000u;
    const std::uint32_t env_override = 0x10014400u;
    const std::uint32_t pos = 0x10014800u;

    for (std::uint32_t a = stack - 0x600u; a < stack + 0x80u; a += 4u) m.put(a, std::uint32_t(rng()));
    for (std::uint32_t a = bg_envs; a < bg_envs + 0x200u; a += 4u) m.put(a, 0u);
    for (std::uint32_t a = loop_data; a < loop_data + 0x200u; a += 4u) m.put(a, 0u);
    for (std::uint32_t a = env_hist; a < env_hist + 0x280u; a += 4u) m.put(a, 0xffffffffu);
    m.put(kScratch, std::uint32_t(rng()));

    put_f32(m, 0x455b0cu, -64.0f);
    put_f32(m, 0x455b14u, 2.3025851f);
    put_f32(m, 0x46a0d0u, 1.0f);
    put_f32(m, 0x46a0e4u, 3.0f);
    put_f32(m, 0x46a0ecu, 0.0001f);
    put_f32(m, 0x46a118u, 20.0f);
    put_f32(m, 0x46a11cu, 2.0f);
    put_f32(m, 0x46a12cu, 0.05f);
    put_f32(m, 0x47365cu, 0.5f);
    m.put(0x474c24u, 1u, 1);

    m.put(0x4ecc18u, bsp);
    m.put(bsp + 0x60u, portals);
    m.put(bsp + 0xd8u, bg_envs);

    // bg_envs[0] and bg_envs[1] (stride 0x64)
    for (unsigned i = 0; i < 2u; ++i) {
        const std::uint32_t b = bg_envs + i * 0x64u;
        m.put(b + 0x24u, 0x00010010u + i);
        m.put(b + 0x2cu, 0xffffffffu); // ambient tag
        put_f32(m, b + 0x44u, 8.0f);
        m.put(b + 0x48u, 0x0fu); // flags: bit0, bit1, bit2, bit3
        put_f32(m, b + 0x4cu, 0.8f);
        put_f32(m, b + 0x50u, 0.5f);
        put_f32(m, b + 0x54u, 0.3f);
        put_f32(m, b + 0x58u, 1.0f);
    }

    m.put(0x4f0414u, tag_tbl);
    m.put(tag_tbl + 0x10u + 8u, override_def);
    m.put(override_def + 0x3cu, 0x00010020u);
    put_f32(m, override_def + 0x48u, 0.25f);
    put_f32(m, override_def + 0x4cu, 0.75f);

    m.put(0x4f9b58u, env_hist);
    m.put(env_hist + 0x240u, (n & 1u) ? 1u : 0u, 1);
    m.put(0x4f9b5cu, loop_hdr);
    m.put(loop_hdr + 0x24u, 0x18u);
    m.put(loop_hdr + 0x38u, 4u);
    m.put(loop_hdr + 0x44u, loop_data);
    m.put(loop_hdr + 0x48u, loop_bits);
    m.put(loop_bits, 0u);
    m.put(0x515f00u, (n & 2u) ? 1u : 0u);
    m.put(0x51df50u, (n & 4u) ? env_override : 0u);
    m.put(env_override + 5u, 1u, 1);

    const unsigned sc = n % 6u;
    std::uint32_t arg_cluster = 1u;
    std::uint32_t arg_override = 0xffffffffu;
    float arg_dt = 0.0333333f;
    g_bg_count = 0u;
    g_alloc_ret = 0x00010002u;
    g_portal_dist = 2.0f;

    if (sc == 0u) {
        arg_cluster = 0xffffffffu;
    } else if (sc == 1u) {
        arg_cluster = 0xffffffffu;
        arg_override = 0x00010001u;
    } else if (sc == 2u) {
        // Existing active background loop matches bg_envs[0] + another unmatched loop decays without stopping
        g_bg_count = 1u;
        m.put(loop_bits, 0x03u); // slots 0 and 1 active
        // Slot 0 matches bg_envs[0] tag 0x00010010
        m.put(loop_data + 0u, 0x0001u, 2);
        m.put(loop_data + 3u, 0u, 1);
        m.put(loop_data + 4u, 0x0000u, 2);
        put_f32(m, loop_data + 8u, 0.5f);
        m.put(loop_data + 0xcu, 0x00010010u);
        put_f32(m, loop_data + 0x10u, -12.0f);
        m.put(loop_data + 0x14u, 0u, 1);
        // Slot 1 unmatched (decays slightly from -6dB, still > eps)
        const std::uint32_t s1 = loop_data + 0x18u;
        m.put(s1 + 0u, 0x0002u, 2);
        m.put(s1 + 3u, 0u, 1);
        m.put(s1 + 4u, 0x0000u, 2);
        put_f32(m, s1 + 8u, 0.5f);
        m.put(s1 + 0xcu, 0x00099999u);
        put_f32(m, s1 + 0x10u, -6.0f);
        m.put(s1 + 0x14u, 1u, 1);
    } else if (sc == 3u) {
        // Stale loop at -64dB decays to <= eps and gets marked stopped (bit 1 of flags)
        arg_cluster = 0xffffffffu;
        m.put(loop_bits, 0x01u);
        m.put(loop_data + 0u, 0x0001u, 2);
        m.put(loop_data + 3u, 0u, 1);
        m.put(loop_data + 4u, 0x0000u, 2);
        put_f32(m, loop_data + 8u, 0.0f);
        m.put(loop_data + 0xcu, 0x00099999u);
        put_f32(m, loop_data + 0x10u, -64.0f);
        m.put(loop_data + 0x14u, 0u, 1);
        arg_dt = 0.5f;
    } else if (sc == 4u) {
        // 2 clusters found where second shares tag with first -> triggers L18df58 portal transition!
        g_bg_count = 2u;
        m.put(bg_envs + 1u * 0x64u + 0x24u, 0x00010010u); // same tag as bg_envs[0]!
    } else {
        // Cluster ambient tag non-null -> allocates ambient datum!
        g_bg_count = 1u;
        m.put(bg_envs + 0x2cu, 0x00010030u);
        m.put(env_hist + 0u, (n & 1u) ? 0x00010001u : 0xffffffffu);
    }

    m.put(stack, 0x18e970u);
    m.put(stack + 4u, bsp);
    m.put(stack + 8u, 0u); // listener idx
    m.put(stack + 12u, pos);
    m.put(stack + 16u, arg_cluster);
    m.put(stack + 20u, arg_override);
    put_f32(m, stack + 24u, arg_dt);
    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(
        s, [](auto &v) { original::native_frame_misc_reference_18dc70(v); },
        [](auto &v, std::uint32_t t, std::uint32_t p) { invoke_stub(v, t, p); });
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_OBJECT_LOOP_AUDIO_UPDATE_BACKGROUND_SOUNDS");
    std::mt19937 rng(0x18dc70u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, original::run_18dc70, t)) return 1;
    }
    auto fc = author(rng, 4u);
    fc.memory.drop(0x4ecc18u);
    if (!compare(cases, fc, native, original::run_18dc70, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 4u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
