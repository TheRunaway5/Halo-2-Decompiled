// Validate native TU1.5 object loop audio frame update (18EE50).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_object_loop_audio_update_frame.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_object_loop_audio_update_frame_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;
thread_local std::uint32_t g_lookup_ret = 0u;
thread_local std::uint32_t g_find_first = 0xffffffffu;
thread_local std::uint32_t g_find_second = 0xffffffffu;
thread_local unsigned g_find_calls = 0u;
thread_local std::uint8_t g_exists_ret = 1u;
thread_local std::uint32_t g_cluster_ret = 0u;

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
    case 0x129f10u:
    case 0x18e970u:
    case 0x22c560u:
    case 0x18d5a0u:
        s.gp[4] += 8u;
        break;
    case 0x18f900u:
    case 0x18ed80u:
    case 0x129dd0u:
    case 0x223da0u:
    case 0x16e8a0u:
        s.gp[4] += 4u;
        break;
    case 0xbcdf0u:
        s.gp[0] = g_lookup_ret;
        s.gp[4] += 8u;
        break;
    case 0x18ffb0u:
        s.gp[0] = (g_find_calls++ == 0u) ? g_find_first : g_find_second;
        s.gp[4] += 8u;
        break;
    case 0xbbd50u:
        s.gp[0] = (s.gp[0] & 0xffffff00u) | g_exists_ret;
        s.gp[4] += 4u;
        break;
    case 0xbc330u:
        w(s.memory, s.observe, target, s.gp[4] + 0x18u, 4, g_cluster_ret); // wait: arg in eax!
        break;
    default:
        throw std::runtime_error("unexpected target");
    }
}

void invoke_stub_checked(WorldState &s, std::uint32_t target, std::uint32_t site) {
    if (target == 0xbc330u) {
        const auto h = entry_hash(s, target);
        log_call(h);
        std::mt19937_64 random(h);
        const std::uint32_t out_ptr = s.gp[0];
        const std::uint32_t acc = r(s.memory, kScratch, 4);
        w(s.memory, s.observe, target, kScratch, 4, acc ^ target ^ std::uint32_t(h));
        w(s.memory, s.observe, target, out_ptr + 4u, 4, g_cluster_ret);
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
        return;
    }
    invoke_stub(s, target, site);
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool) { invoke_stub_checked(s, t, p); }
static void run_18f900(WorldState &s) { invoke_stub_checked(s, 0x18f900u, 0x18ee78u); }
static void run_18e970(WorldState &s) { invoke_stub_checked(s, 0x18e970u, 0x18ee82u); }
static void run_22c560(WorldState &s) { invoke_stub_checked(s, 0x22c560u, 0x18ee88u); }
static void run_18ed80(WorldState &s) { invoke_stub_checked(s, 0x18ed80u, 0x18ee8du); }
static void run_129dd0(WorldState &s) { invoke_stub_checked(s, 0x129dd0u, 0x18eec0u); }
static void run_223da0(WorldState &s) { invoke_stub_checked(s, 0x223da0u, 0x18ef15u); }
static void run_18d5a0(WorldState &s) { invoke_stub_checked(s, 0x18d5a0u, 0x18ef76u); }
static void run_18ffb0(WorldState &s) { invoke_stub_checked(s, 0x18ffb0u, 0x18ef9eu); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (rng() % 8u) * 4u;
    const std::uint32_t sound_state = 0x10010000u;
    const std::uint32_t env_override = 0x10010400u;
    const std::uint32_t time_state = 0x10010500u;
    const std::uint32_t game_time = 0x10010600u;
    const std::uint32_t loop_hdr = 0x10011000u;
    const std::uint32_t loop_data = 0x10012000u;
    const std::uint32_t loop_bits = 0x10013000u;

    for (std::uint32_t a = stack - 0x80u; a < stack + 0x40u; a += 4u) m.put(a, std::uint32_t(rng()));
    for (std::uint32_t a = sound_state; a < sound_state + 0x100u; a += 4u) m.put(a, 0u);
    for (std::uint32_t a = loop_data; a < loop_data + 0x200u; a += 4u) m.put(a, 0u);
    for (std::uint32_t a = 0x55d730u; a < 0x55d750u; a += 4u) m.put(a, 0u);
    m.put(kScratch, std::uint32_t(rng()));

    m.put(0x4f2c50u, sound_state);
    m.put(0x51df50u, (n & 1u) ? env_override : 0u);
    m.put(env_override + 5u, (n & 2u) ? 1u : 0u, 1);
    m.put(0x4f9b58u, time_state);
    m.put(0x51df54u, game_time);
    m.put(time_state + 0x24u, 100u);
    m.put(game_time + 8u, (n & 4u) ? 50u : 150u);
    m.put(0x4f9b5cu, loop_hdr);
    m.put(loop_hdr + 0x24u, 0x18u);
    m.put(loop_hdr + 0x38u, 4u);
    m.put(loop_hdr + 0x44u, loop_data);
    m.put(loop_hdr + 0x48u, loop_bits);

    const unsigned sc = n % 8u;
    g_lookup_ret = 0u;
    g_find_first = 0xffffffffu;
    g_find_second = 0xffffffffu;
    g_exists_ret = 1u;
    g_cluster_ret = 2u;

    if (sc == 0u) {
        m.put(loop_bits, 0u);
    } else if (sc == 1u) {
        m.put(sound_state + 0x78u, 1u, 1);
        m.put(sound_state + 0x79u, 1u, 1);
        m.put(sound_state + 0x7au, 1u, 1);
        m.put(loop_bits, 0u);
    } else {
        const std::uint32_t idx = n % 3u;
        const std::uint32_t salt = 0x1234u;
        const std::uint32_t handle = (salt << 16u) | idx;
        m.put(loop_bits, 1u << idx);
        const std::uint32_t elem = loop_data + idx * 0x18u;
        m.put(elem + 0u, std::uint16_t(salt), 2);
        m.put(elem + 0xcu, 0x55551111u); // tag
        if (sc == 2u) {
            m.put(elem + 3u, 2u, 1); // non-type-1, non-type-4
        } else if (sc == 3u) {
            m.put(elem + 3u, 4u, 1);
            m.put(elem + 0x10u, 10u); // <= game_time + 8 (50 or 150)
        } else if (sc == 4u) {
            m.put(elem + 3u, 1u, 1);
            m.put(elem + 4u, 1u, 1);
            m.put(elem + 0x10u, 0x44440001u);
            g_lookup_ret = 0u;
            g_find_first = 0x99990000u; // != handle
        } else if (sc == 5u) {
            m.put(elem + 3u, 1u, 1);
            m.put(elem + 4u, 1u, 1);
            m.put(elem + 0x10u, 0x44440001u);
            g_lookup_ret = 0u;
            g_find_first = handle;
            const std::uint32_t other_idx = 3u;
            g_find_second = (0x2222u << 16u) | other_idx;
            m.put(loop_data + other_idx * 0x18u + 0xcu, 0x55551111u);
            m.put(loop_data + other_idx * 0x18u + 4u, 0xffu, 1);
        } else if (sc == 6u) {
            m.put(elem + 3u, 1u, 1);
            m.put(elem + 4u, 0u, 1);
            m.put(elem + 0x10u, 0x44440002u);
            g_exists_ret = 1u;
            g_cluster_ret = 2u;
            m.put(0x55d730u, 1u << 2u);
        } else {
            m.put(elem + 3u, 1u, 1);
            m.put(elem + 4u, 1u, 1);
            m.put(elem + 5u, 0xffu, 1);
            m.put(elem + 0x10u, 0x44440002u);
            g_lookup_ret = 0x10020000u;
            g_exists_ret = 1u;
            g_cluster_ret = (n & 1u) ? 0xffffu : 3u;
            m.put(0x55d730u, 0u);
        }
    }

    m.put(stack, 0x18f040u);
    m.put(stack + 4u, 0x3d088889u);
    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    g_find_calls = 0u;
    return owner::bridge(
        s, [](auto &v) { g_find_calls = 0u; original::native_frame_misc_reference_18ee50(v); },
        [](auto &v, std::uint32_t t, std::uint32_t p) { invoke_stub_checked(v, t, p); });
}
void orig_run(WorldState &s) {
    g_find_calls = 0u;
    original::run_18ee50(s);
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_OBJECT_LOOP_AUDIO_UPDATE_FRAME");
    std::mt19937 rng(0x18ee50u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, orig_run, t)) return 1;
    }
    auto fc = author(rng, 6u);
    fc.memory.drop(0x4f2c50u);
    if (!compare(cases, fc, native, orig_run, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 6u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
