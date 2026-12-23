// Validate native TU1.5 object loop audio sound-effects update (22C560).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_object_loop_audio_update_sound_effects.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_object_loop_audio_update_sound_effects_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;
thread_local float g_curve_ret = 0.5f;
thread_local std::uint32_t g_resolve_ret = 0u;
thread_local std::uint32_t g_dsp_len = 0u;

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
    case 0x13de70u:
        s.xmm[0] = _mm_set_ss(g_curve_ret);
        s.gp[4] += 12u;
        break;
    case 0x1903a0u:
        s.gp[0] = 0x12340001u;
        s.gp[4] += 4u;
        break;
    case 0x18fe80u:
        s.gp[0] = g_resolve_ret;
        s.gp[4] += 4u;
        break;
    case 0x2292e0u:
        // Writes packet byte length at [esi + 0x400] (which is [esp_old + 0x440])!
        w(s.memory, s.observe, target, s.gp[6] + 0x400u, 4, g_dsp_len);
        s.gp[4] += 8u;
        break;
    case 0x224040u:
        s.gp[4] += 12u;
        break;
    case 0x226370u:
        s.gp[4] += 8u;
        break;
    default:
        throw std::runtime_error("unexpected target");
    }
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool) { invoke_stub(s, t, p); }
static void run_226370(WorldState &s) { invoke_stub(s, 0x226370u, 0x22c7d3u); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20020800u + (rng() % 8u) * 4u;
    const std::uint32_t slots = 0x10010000u;
    const std::uint32_t tag_tbl = 0x10010400u;
    const std::uint32_t tag_def = 0x10010800u;
    const std::uint32_t blocks = 0x10011000u;
    const std::uint32_t curve = 0x10011800u;
    const std::uint32_t sfx_hdr = 0x10012000u;
    const std::uint32_t sfx_data = 0x10012400u;
    const std::uint32_t params = 0x10012800u;

    // Large stack window so both DF=0 and DF=1 rep stosd / rep movsd stay safely mapped!
    for (std::uint32_t a = stack - 0x1200u; a < stack + 0x100u; a += 4u) m.put(a, std::uint32_t(rng()));
    for (std::uint32_t a = slots; a < slots + 0x80u; a += 4u) m.put(a, 0u);
    for (std::uint32_t a = blocks; a < blocks + 0x200u; a += 4u) m.put(a, 0u);
    for (std::uint32_t a = sfx_data; a < sfx_data + 0x100u; a += 4u) m.put(a, 0u);
    m.put(kScratch, std::uint32_t(rng()));

    m.put(0x46a180u, std::bit_cast<std::uint32_t>(0.0001f));
    m.put(0x46a0d0u, std::bit_cast<std::uint32_t>(1.0f));
    m.put(0x474ce8u, params);
    m.put(params + 0u, 0x11111111u);
    m.put(params + 4u, 0x22222222u);
    m.put(params + 8u, 0x33333333u);
    m.put(0x4f0414u, tag_tbl);
    m.put(tag_tbl + 0x10u + 8u, tag_def);
    m.put(tag_def + 0x70u, blocks);
    m.put(0x52d670u, sfx_hdr);
    m.put(sfx_hdr + 0x44u, sfx_data);
    m.put(0x52d684u, slots);

    const unsigned sc = n % 6u;
    g_curve_ret = (n % 3u == 0u) ? -0.25f : (n % 3u == 1u ? 0.5f : 1.5f);
    g_resolve_ret = 0u;
    g_dsp_len = 0u;

    if (sc == 1u || sc == 2u || sc == 3u) {
        m.put(slots + 0u, 1u, 1);
        m.put(slots + 4u, (sc == 3u) ? 0x00010001u : 0xffffffffu);
        m.put(slots + 8u, std::bit_cast<std::uint32_t>((sc == 3u) ? 2.0f : 0.4f));
        m.put(slots + 0xcu, 0x00010001u); // tag index 1
        m.put(slots + 0x10u, 0u);          // block index 0
        m.put(blocks + 0x3cu, 0xdead0001u);
        m.put(blocks + 0x40u, std::bit_cast<std::uint32_t>(1.0f));
        if (sc == 1u) {
            m.put(blocks + 0x44u, 0u);
            m.put(blocks + 0x48u, (n & 1u) ? 0u : curve);
        } else {
            m.put(blocks + 0x44u, 1u);
            m.put(blocks + 0x48u, curve);
            m.put(curve + 1u, (sc == 2u) ? 0x00u : 0x10u, 1);
            m.put(curve + 4u, std::bit_cast<std::uint32_t>(0.2f));
            m.put(curve + 8u, std::bit_cast<std::uint32_t>(0.9f));
        }
    } else if (sc == 4u || sc == 5u) {
        const std::uint32_t s1 = slots + 0x14u;
        m.put(s1 + 0u, 1u, 1);
        m.put(s1 + 4u, 0x00020000u);
        m.put(s1 + 8u, std::bit_cast<std::uint32_t>(0.5f));
        m.put(s1 + 0xcu, 0xbeef0002u);
        m.put(s1 + 0x10u, std::bit_cast<std::uint32_t>(0.75f));
        g_resolve_ret = (sc == 5u) ? 1u : ((n & 1u) ? 1u : 0u);
        g_dsp_len = (sc == 5u) ? 0x20u : 0u;
    }

    m.put(stack, 0x22c7f0u);
    m.put(stack + 4u, std::bit_cast<std::uint32_t>(0.0333333f));
    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(
        s, [](auto &v) { original::native_frame_misc_reference_22c560(v); },
        [](auto &v, std::uint32_t t, std::uint32_t p) { invoke_stub(v, t, p); });
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_OBJECT_LOOP_AUDIO_UPDATE_SOUND_EFFECTS");
    std::mt19937 rng(0x22c560u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, original::run_22c560, t)) return 1;
    }
    auto fc = author(rng, 5u);
    fc.memory.drop(0x52d684u);
    if (!compare(cases, fc, native, original::run_22c560, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 5u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
