// Validate native TU1.5 renderer full startup initialization (12560)
// against its source body in source_renderer_request_tu15_generated.cpp.
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/renderer/native_tu15_renderer_startup_init.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_renderer_startup_init_detail;

namespace {
constexpr std::uint32_t palette_src = 0x10010000u;
constexpr std::uint32_t bump_mem = 0x10020000u;
constexpr std::uint32_t scratch = 0x10030000u;
constexpr std::uint32_t cfg_slot = 0x10030010u;

void stub_ret(WorldState &s, std::uint32_t tag, std::uint32_t cleanup, std::uint32_t force_al, bool has_al) {
    const auto hash = entry_hash(s, tag);
    log_call(hash);
    w(s.memory, s.observe, tag, scratch, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    if (has_al) s.gp[0] = (s.gp[0] & 0xffffff00u) | (force_al & 0xffu);
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u + cleanup;
}

void defaults_child(WorldState &s) { stub_ret(s, 0x169d0u, 0u, 0u, false); }
void bounds_child(WorldState &s) { stub_ret(s, 0x16a10u, 0u, 0u, false); }
void device_child(WorldState &s) {
    const std::uint32_t cfg = r(s.memory, cfg_slot, 4);
    stub_ret(s, 0x128a0u, 0u, (cfg == 1u) ? 0u : 1u, true);
}

void dispatch_child(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    const std::uint32_t cfg = r(s.memory, cfg_slot, 4);
    std::uint32_t cleanup = 0u;
    bool has_al = false;
    std::uint32_t al_val = 1u;
    switch (target) {
    case 0x1d3d0u:
        cleanup = 8u; has_al = true; al_val = (cfg == 2u) ? 0u : 1u; break;
    case 0x4025b0u:
    case 0x3ff5d0u:
    case 0x3ffa90u:
    case 0x3ffe00u:
    case 0x166a80u:
        cleanup = 4u; break;
    case 0x145e0u: has_al = true; al_val = (cfg == 3u) ? 0u : 1u; break;
    case 0x14830u: has_al = true; al_val = (cfg == 4u) ? 0u : 1u; break;
    case 0x1d750u: has_al = true; al_val = (cfg == 5u) ? 0u : 1u; break;
    case 0x1d0c0u: has_al = true; al_val = (cfg == 6u) ? 0u : 1u; break;
    case 0x1e0f0u: has_al = true; al_val = (cfg == 7u) ? 0u : 1u; break;
    case 0x1efd0u: has_al = true; al_val = (cfg == 8u) ? 0u : 1u; break;
    default: break;
    }
    stub_ret(s, target ^ site ^ (tail ? 1u : 0u), cleanup, al_val, has_al);
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void run_169d0(WorldState &s) { defaults_child(s); }
static void run_16a10(WorldState &s) { bounds_child(s); }
static void run_128a0(WorldState &s) { device_child(s); }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    dispatch_child(s, target, site, tail);
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    // Run the cheap already_initialized path most of the time, and run full
    // 4144-dword + 511-slot tail init on ~1/32 of cases so 8000 cases run fast.
    const unsigned bucket = n % 32u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x60u; at < stack + 0x40u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x10100u);
    m.put(scratch, 0u);

    std::uint8_t already = 1u;
    std::uint32_t cfg = 0u;
    bool backward = false;
    bool fault = false;

    if (bucket < 24u) {
        already = static_cast<std::uint8_t>(1u + pick(7u));
    } else if (bucket == 24u) {
        already = 0u; cfg = 1u; // device_request_failed
    } else if (bucket == 25u) {
        already = 0u; cfg = 2u; // fallback_texture_failed
    } else if (bucket == 26u) {
        already = 0u; cfg = 3u + pick(6u); // subsystem_init_failed (145e0..1efd0)
    } else if (bucket == 27u) {
        already = 0u; cfg = 0u; backward = true; // initialized_backward
    } else if (bucket == 28u) {
        already = 0u; cfg = 0u; fault = true;
    } else {
        already = 0u; cfg = 0u; // initialized_forward
    }

    m.put(0x4922a8u, already, 1);
    m.put(cfg_slot, cfg);

    if (already == 0u) {
        m.put(0x46a0d0u, 0x3f800000u);
        m.put(0x41272cu, 0u);
        m.put(0x412728u, 0u);
        m.put(0x47361cu, 0u, 1);
        m.put(0x4915dcu, 0x10040000u);
        m.put(0x411570u, std::uint32_t(rng()));
        for (std::uint32_t a : {0x41165cu, 0x411660u, 0x411664u, 0x411668u, 0x41166cu, 0x411670u,
                                0x411674u, 0x411678u, 0x4116a0u, 0x4116bcu, 0x4116e8u, 0x411710u, 0x411714u}) {
            m.put(a, 0u);
        }
        m.put(0x473658u, 0u);
        m.put(0x474ce8u, palette_src);
        m.put(palette_src + 0u, std::uint32_t(rng()));
        m.put(palette_src + 4u, std::uint32_t(rng()));
        m.put(palette_src + 8u, std::uint32_t(rng()));
        for (std::uint32_t off = 0u; off < 0x10u; off += 4u) m.put(0x4c3ad4u + off, 0u);
        m.put(0x4f2950u, bump_mem);
        m.put(0x4f2954u, pick(16u) * 0x10u);
        m.put(0x515e2cu, 0u);

        const std::uint32_t step = backward ? 0xfffffffcu : 4u;
        std::uint32_t p = 0x4915f0u;
        for (std::uint32_t i = 0u; i < 0x60u; ++i, p += step) m.put(p, 0u);
        std::uint32_t q = 0x52dfd8u;
        for (std::uint32_t i = 0u; i < 0x1030u; ++i, q += step) m.put(q, 0u);

        if (fault) {
            const std::uint32_t drops[]{0x46a0d0u, 0x411570u, 0x474ce8u, 0x4f2954u};
            m.drop(drops[pick(4u)]);
        }
    }

    random_abi(rng, c, stack);
    if (backward) c.abi.eflags |= 0x400u;
    else c.abi.eflags &= ~0x400u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_12560(v); },
        defaults_child, bounds_child, device_child, dispatch_child);
}
void reference(WorldState &s) { original::run_12560(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_RENDERER_STARTUP_INIT");
    std::mt19937 rng(0x12560u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 29u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
