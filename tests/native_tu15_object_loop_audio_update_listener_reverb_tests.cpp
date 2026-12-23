// Validate native TU1.5 object loop audio listener reverb update (18E970).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_object_loop_audio_update_listener_reverb.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_object_loop_audio_update_listener_reverb_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;
thread_local std::uint32_t g_found_count = 1u;
thread_local std::uint32_t g_reverb_idx = 0u;
thread_local std::uint32_t g_portal_idx = 0u;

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
    case 0x18dc70u:
        s.gp[4] += 28u;
        break;
    case 0x190a80u: {
        // args on stack at esp+4..esp+36:
        // [esp+4]=bsp, [esp+8]=cluster, [esp+12]=pos, [esp+16]=max_dist,
        // [esp+20]=reverb_out, [esp+24]=0, [esp+28]=portal_out, [esp+32]=cluster_out, [esp+36]=count_out
        const std::uint32_t rev_out = r(s.memory, s.gp[4] + 20u, 4);
        const std::uint32_t por_out = r(s.memory, s.gp[4] + 28u, 4);
        const std::uint32_t clu_out = r(s.memory, s.gp[4] + 32u, 4);
        const std::uint32_t cnt_out = r(s.memory, s.gp[4] + 36u, 4);
        w(s.memory, s.observe, target, cnt_out, 4, g_found_count);
        for (unsigned i = 0; i < 2; ++i) {
            w(s.memory, s.observe, target, rev_out + i * 4u, 4, (i == 0) ? g_reverb_idx : 0xffffffffu);
            w(s.memory, s.observe, target, por_out + i * 4u, 4, (i == 0) ? g_portal_idx : 1u);
            w(s.memory, s.observe, target, clu_out + i * 4u, 4, 2u);
        }
        s.gp[4] += 40u;
        break;
    }
    case 0x18d960u: {
        const std::uint32_t arc_out = r(s.memory, s.gp[4] + 12u, 4);
        w(s.memory, s.observe, target, arc_out + 0u, 4, 0x3f000000u);
        w(s.memory, s.observe, target, arc_out + 4u, 4, 0x3f800000u);
        w(s.memory, s.observe, target, arc_out + 8u, 4, 0x3e800000u);
        w(s.memory, s.observe, target, arc_out + 12u, 4, 0x3e000000u);
        s.gp[4] += 16u;
        break;
    }
    case 0x129170u:
        s.gp[4] += 4u;
        break;
    case 0x18cdd0u:
        s.gp[4] += 8u;
        break;
    default:
        throw std::runtime_error("unexpected target");
    }
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static std::uint32_t audio_view_read(WorldState &s, std::uint32_t, std::uint32_t addr, unsigned sz) {
    return r(s.memory, addr, sz);
}
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool) { invoke_stub(s, t, p); }
static void run_18dc70(WorldState &s) { invoke_stub(s, 0x18dc70u, 0x18ea60u); }
static void run_190a80(WorldState &s) { invoke_stub(s, 0x190a80u, 0x18ea8fu); }
static void run_18d960(WorldState &s) { invoke_stub(s, 0x18d960u, 0x18ebcau); }
static void run_129170(WorldState &s) { invoke_stub(s, 0x129170u, 0x18ec3bu); }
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
    const std::uint32_t bg_env = 0x10010400u;
    const std::uint32_t sound_state = 0x10011000u;
    const std::uint32_t user_map = 0x10011800u;
    const std::uint32_t env_hist = 0x10011900u;
    const std::uint32_t tag_tbl = 0x10012000u;
    const std::uint32_t tag_def0 = 0x10012400u;
    const std::uint32_t tag_def1 = 0x10012500u;

    for (std::uint32_t a = stack - 0x240u; a < stack + 0x80u; a += 4u) m.put(a, std::uint32_t(rng()));
    for (std::uint32_t a = sound_state; a < sound_state + 0x240u; a += 4u) m.put(a, 0u);
    for (std::uint32_t a = bg_env; a < bg_env + 0x200u; a += 4u) m.put(a, 0u);
    for (std::uint32_t a = env_hist; a < env_hist + 0x40u; a += 4u) m.put(a, 0xffffffffu);
    for (std::uint32_t a = user_map; a < user_map + 0x40u; a += 4u) m.put(a, 0xffffffffu);
    m.put(kScratch, std::uint32_t(rng()));

    put_f32(m, 0x44923cu, 6.2831853f);
    put_f32(m, 0x46a0d0u, 1.0f);
    put_f32(m, 0x46a0ecu, 0.0001f);
    put_f32(m, 0x46a11cu, 2.0f);

    m.put(0x4ecc18u, bsp);
    m.put(bsp + 0xe0u, bg_env);
    m.put(0x4f0414u, tag_tbl);
    m.put(tag_tbl + 0x00u + 8u, tag_def0);
    m.put(tag_tbl + 0x10u + 8u, tag_def1);
    m.put(tag_def0 + 0x5cu, 0x11110001u);
    m.put(tag_def0 + 0x54u, 0x11110002u);
    m.put(tag_def1 + 0x5cu, 0x22220001u);
    m.put(tag_def1 + 0x54u, 0x22220002u);
    m.put(0x4f2c50u, sound_state);
    m.put(0x4f54f0u, user_map);
    m.put(0x4f9b58u, env_hist);

    // Populate bg_env[0] (stride 72 = 9*8)
    m.put(bg_env + 0x24u, 0x00010001u);
    put_f32(m, bg_env + 0x28u, 12.0f);
    put_f32(m, bg_env + 0x2cu, (n & 1u) ? 0.5f : 0.0f);

    const unsigned sc = n % 5u;
    g_found_count = 1u;
    g_reverb_idx = 0u;
    g_portal_idx = 0u;

    if (sc == 0u) {
        // No active users
    } else if (sc == 1u) {
        m.put(user_map + 0xcu, 0u);
        // Listener 0 inactive or cluster -1
        m.put(sound_state + 0x88u + 6u, (n & 1u) ? 0u : 1u, 1);
        m.put(sound_state + 0x88u + 4u, 0xffffu, 2);
    } else if (sc == 2u) {
        m.put(user_map + 0xcu, 0u);
        m.put(sound_state + 0x88u + 6u, 1u, 1);
        m.put(sound_state + 0x88u + 4u, 2u, 2);
        g_found_count = (n & 1u) ? 1u : 2u;
        g_reverb_idx = 0u;
        g_portal_idx = (n & 2u) ? 0xffffffffu : 1u;
    } else if (sc == 3u) {
        m.put(user_map + 0xcu, 0u);
        m.put(sound_state + 0x88u + 6u, 1u, 1);
        m.put(sound_state + 0x88u + 4u, 2u, 2);
        g_found_count = 1u;
        g_reverb_idx = 0xffffffffu;
    } else {
        m.put(user_map + 0xcu, 0u);
        m.put(sound_state + 0x88u + 6u, 1u, 1);
        m.put(sound_state + 0x88u + 4u, 2u, 2);
        m.put(env_hist + 4u, 0x00010000u); // old env != new env (0x00010001 or -1)
        g_found_count = 0u;
        g_reverb_idx = 0u;
    }

    m.put(stack, 0x18ed80u);
    put_f32(m, stack + 4u, 0.0333333f);
    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(
        s, [](auto &v) { original::native_frame_misc_reference_18e970(v); },
        [](auto &v, std::uint32_t t, std::uint32_t p) { invoke_stub(v, t, p); });
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_OBJECT_LOOP_AUDIO_UPDATE_LISTENER_REVERB");
    std::mt19937 rng(0x18e970u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, original::run_18e970, t)) return 1;
    }
    auto fc = author(rng, 2u);
    fc.memory.drop(0x4ecc18u);
    if (!compare(cases, fc, native, original::run_18e970, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
