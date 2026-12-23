// Validate native TU1.5 object loop audio sound parameter builder (18F9B0).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_object_loop_audio_build_sound_parameters.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_object_loop_audio_build_sound_parameters_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;
thread_local std::uint8_t g_proj_ok = 1u;
thread_local std::uint8_t g_playback_nibble = 0u;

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
    case 0x17e160u:
        s.gp[0] = (s.gp[0] & 0xffffff00u) | g_proj_ok;
        s.gp[4] += 12u;
        break;
    case 0x18bbc0u:
    case 0x11e600u:
    case 0x18b580u:
    case 0xbac70u:
    case 0xbc330u:
        s.gp[4] += 4u;
        break;
    case 0xbc200u:
        s.gp[4] += 8u;
        break;
    case 0x230b10u:
    case 0xbcb70u:
    case 0xbad60u:
        s.gp[4] += 16u;
        break;
    case 0x1902e0u: {
        const std::uint32_t out_ptr = r(s.memory, s.gp[4] + 8u, 4);
        w(s.memory, s.observe, target, out_ptr, 1, g_playback_nibble);
        s.gp[4] += 16u;
        break;
    }
    default:
        throw std::runtime_error("unexpected target");
    }
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool) { invoke_stub(s, t, p); }
static void run_18b580(WorldState &s) { invoke_stub(s, 0x18b580u, 0x18fc46u); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
void put_f32(Memory &m, std::uint32_t a, float v) { m.put(a, std::bit_cast<std::uint32_t>(v)); }

Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (rng() % 8u) * 4u;
    const std::uint32_t loop_hdr = 0x10010000u;
    const std::uint32_t loop_data = 0x10010400u;
    const std::uint32_t tag_tbl = 0x10010800u;
    const std::uint32_t tag_def = 0x10010c00u;
    const std::uint32_t proj_hdr = 0x10011000u;
    const std::uint32_t proj_data = 0x10011400u;
    const std::uint32_t part_hdr = 0x10011800u;
    const std::uint32_t part_data = 0x10011c00u;
    const std::uint32_t obj_hdr = 0x10012000u;
    const std::uint32_t obj_data = 0x10012400u;
    const std::uint32_t obj_body = 0x10012800u;
    const std::uint32_t out_params = 0x10013000u;

    for (std::uint32_t a = stack - 0x140u; a < stack + 0x80u; a += 4u) m.put(a, std::uint32_t(rng()));
    for (std::uint32_t a = loop_data; a < loop_data + 0x100u; a += 4u) m.put(a, 0u);
    for (std::uint32_t a = proj_data; a < proj_data + 0x400u; a += 4u) m.put(a, 0u);
    for (std::uint32_t a = obj_body; a < obj_body + 0x180u; a += 4u) m.put(a, 0u);
    for (std::uint32_t a = out_params; a < out_params + 0x80u; a += 4u) m.put(a, 0u);
    m.put(kScratch, std::uint32_t(rng()));

    put_f32(m, 0x44ebd8u, 1.0f);
    m.put(0x474ce8u, 0x10013400u);
    m.put(0x474d10u, 0x10013500u);
    m.put(0x4f9b5cu, loop_hdr);
    m.put(loop_hdr + 0x44u, loop_data);
    m.put(0x4f0414u, tag_tbl);
    m.put(tag_tbl + 0x10u + 8u, tag_def);
    m.put(tag_def + 0u, (n & 1u) ? 0x08u : 0x00u, 1);
    m.put(0x4f720cu, proj_hdr);
    m.put(proj_hdr + 0x44u, proj_data);
    m.put(0x52d68cu, part_hdr);
    m.put(part_hdr + 0x44u, part_data);
    m.put(0x4ecbd0u, obj_hdr);
    m.put(obj_hdr + 0x44u, obj_data);

    const std::uint32_t idx = 1u;
    const std::uint32_t handle = 0x12340000u | idx;
    const std::uint32_t elem = loop_data + idx * 0x18u;
    m.put(elem + 6u, (n & 2u) ? 0xffffu : 0x0002u, 2);
    put_f32(m, elem + 8u, 0.8f);
    m.put(elem + 0xcu, 0x00010001u);
    m.put(elem + 0x10u, 0x00020001u);
    m.put(elem + 0x14u, 0x00000001u);
    m.put(elem + 0x15u, 2u, 1);
    m.put(elem + 0x16u, 3u, 2);

    // Object slot 1 (type=10 -> 1<<10 = 0x400 -> bit 2 of bh set!)
    m.put(obj_data + 1u * 12u + 3u, 10u, 1);
    m.put(obj_data + 1u * 12u + 8u, obj_body);
    m.put(obj_body + 0x12cu, 0x33u, 1);
    m.put(obj_body + 0x130u, 0x44444444u);
    put_f32(m, obj_body + 0x134u, 0.5f);
    put_f32(m, obj_body + 0x138u, 0.6f);
    put_f32(m, obj_body + 0x13cu, 0.7f);
    put_f32(m, obj_body + 0x140u, 0.8f);
    put_f32(m, obj_body + 0x144u, -0.5f); // 0 > -0.5f triggers bit 0x40!

    const unsigned sc = n % 7u;
    g_proj_ok = 1u;
    g_playback_nibble = (n & 4u) ? 0u : 2u;

    if (sc == 0u) {
        m.put(elem + 3u, 3u, 1);
        m.put(elem + 4u, 0u, 1);
        g_proj_ok = 1u;
    } else if (sc == 1u) {
        m.put(elem + 3u, 3u, 1);
        m.put(elem + 4u, (n & 1u) ? 2u : 0u, 1);
        g_proj_ok = 0u;
    } else if (sc == 2u) {
        m.put(elem + 3u, 2u, 1);
        m.put(elem + 4u, 0u, 1);
    } else if (sc == 3u) {
        m.put(elem + 3u, 2u, 1);
        m.put(elem + 4u, 2u, 1);
    } else if (sc == 4u) {
        m.put(elem + 3u, 0u, 1);
        m.put(elem + 4u, (n & 1u) ? 0x21u : 0x01u, 1);
    } else if (sc == 5u) {
        m.put(elem + 3u, 1u, 1);
        m.put(elem + 4u, 0x20u, 1);
    } else {
        m.put(elem + 3u, 1u, 1);
        m.put(elem + 4u, 0x01u, 1);
    }

    m.put(stack, 0x18fdc0u);
    random_abi(rng, c, stack);
    c.abi.gp[0] = handle;
    c.abi.gp[1] = out_params;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(
        s, [](auto &v) { original::native_frame_misc_reference_18f9b0(v); },
        [](auto &v, std::uint32_t t, std::uint32_t p) { invoke_stub(v, t, p); });
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_OBJECT_LOOP_AUDIO_BUILD_SOUND_PARAMETERS");
    std::mt19937 rng(0x18f9b0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, original::run_18f9b0, t)) return 1;
    }
    auto fc = author(rng, 5u);
    fc.memory.drop(0x4f9b5cu);
    if (!compare(cases, fc, native, original::run_18f9b0, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 5u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
