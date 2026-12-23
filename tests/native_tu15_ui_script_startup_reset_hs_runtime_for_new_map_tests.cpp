// Validate native TU1.5 UI script startup reset_hs_runtime_for_new_map (211360).
#include "native_tu15_frame_misc_harness.hpp"
#include "ui/native_tu15_ui_script_startup_reset_hs_runtime_for_new_map.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_ui_script_startup_reset_hs_runtime_for_new_map_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void run_16e600(WorldState &s) { log_call(entry_hash(s, 0x16e600u)); s.pop(); }
static void run_16e7f0(WorldState &s) { log_call(entry_hash(s, 0x16e7f0u)); s.gp[0] = 0x00010002u; s.pop(); }
static void run_211a80(WorldState &s) { log_call(entry_hash(s, 0x211a80u)); s.gp[0] = 0x00010001u; s.pop(); s.gp[4] += 4u; }
static void run_211cb0(WorldState &s) { log_call(entry_hash(s, 0x211cb0u)); s.pop(); s.gp[4] += 4u; }
static void run_211b10(WorldState &s) { log_call(entry_hash(s, 0x211b10u)); s.pop(); }
static void run_2125b0(WorldState &s) { log_call(entry_hash(s, 0x2125b0u)); s.pop(); }
static void run_212760(WorldState &s) {
    log_call(entry_hash(s, 0x212760u));
    const std::uint32_t scen = r(s.memory, s.gp[4] + 0x20u, 4);
    const std::uint32_t total = r(s.memory, scen + 0x1c0u, 4);
    if (total == 0x8002u && s.gp[0] == 0u) {
        s.gp[7] = 0x8000u;
    }
    s.pop();
}
static void run_16e8a0(WorldState &s) { log_call(entry_hash(s, 0x16e8a0u)); s.pop(); }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    if (target == 0x16e600u) { run_16e600(s); return; }
    if (target == 0x16e7f0u) { run_16e7f0(s); return; }
    if (target == 0x211a80u) { run_211a80(s); return; }
    if (target == 0x211cb0u) { run_211cb0(s); return; }
    if (target == 0x211b10u) { run_211b10(s); return; }
    if (target == 0x2125b0u) { run_2125b0(s); return; }
    if (target == 0x212760u) { run_212760(s); return; }
    if (target == 0x16e8a0u) { run_16e8a0(s); return; }
    log_call(mix(entry_hash(s, target), site));
    s.pop();
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
void fill_words(Memory &m, std::uint32_t base, std::uint32_t count, std::mt19937 &rng) {
    for (std::uint32_t k = 0; k < count; ++k) m.put(base + k * 4u, std::uint32_t(rng()));
}

Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (std::uint32_t(rng() % 32u) * 4u);
    fill_words(m, stack - 0x60u, 0x30u, rng);
    m.put(stack, 0x00123456u);
    random_abi(rng, c, stack);

    const std::uint32_t threads_hdr = 0x30001000u;
    const std::uint32_t threads_data = 0x30002000u;
    const std::uint32_t thread_frame = 0x30003000u;
    const std::uint32_t globals_hdr = 0x30004000u;
    const std::uint32_t globals_data = 0x30005000u;
    const std::uint32_t sg_hdr = 0x3000a000u;
    const std::uint32_t sg_data = 0x3000b000u;
    const std::uint32_t opts = 0x3000c000u;
    const std::uint32_t scen = 0x3000d000u;
    const std::uint32_t gentries = 0x3000e000u;
    const std::uint32_t sentries = 0x3000f000u;

    m.put(0x505e5cu, threads_hdr);
    m.put(0x505e58u, globals_hdr);
    m.put(0x5020b0u, sg_hdr);
    m.put(0x505e60u, 0u);
    m.put(0x505e64u, 0u);
    m.put(0x4f3218u, opts);
    m.put(0x4ecc20u, scen);

    fill_words(m, threads_hdr, 0x18u, rng);
    m.put(threads_hdr + 0x44u, threads_data);
    fill_words(m, threads_data + 0x418u, 0x10u, rng);
    m.put(threads_data + 0x418u + 0x10u, thread_frame);
    fill_words(m, thread_frame, 0x10u, rng);

    fill_words(m, globals_hdr, 0x18u, rng);
    m.put(globals_hdr + 0x44u, globals_data);
    fill_words(m, globals_data, 0x20u, rng);
    m.put(globals_data + 0x41du * 8u + 4u, (n & 1u) ? 0x00010002u : 0xffffffffu);
    m.put(globals_data + 1u * 8u + 4u, 0x00010003u);

    fill_words(m, sg_hdr, 0x18u, rng);
    m.put(sg_hdr + 0x44u, sg_data);
    fill_words(m, sg_data, 0x20u, rng);

    const unsigned kind = n % 8u;
    m.put(0x474c20u, (kind == 0u) ? 0xffffffffu : 0x00010005u);
    m.put(opts + 0xcu, (kind == 1u) ? 4u : 1u);

    fill_words(m, gentries, 0x30u, rng);
    fill_words(m, sentries, 0x40u, rng);
    m.put(scen + 0x1bcu, sentries);
    m.put(scen + 0x1c4u, gentries);

    if (kind == 2u) {
        m.put(scen + 0x1c0u, 0u);
        m.put(scen + 0x1b8u, 0u);
    } else if (kind == 3u) {
        // High-bit + object-list refcount path
        m.put(threads_data + 0x418u, 0x01000000u);
        m.put(scen + 0x1c0u, 0x8002u);
        m.put(gentries + 0x20u, 0x001fu);
        m.put(gentries + 0x28u + 0x20u, 0x001fu);
        m.put(scen + 0x1b8u, 4u);
        m.put(sentries + 0x00u + 0x20u, 0u);
        m.put(sentries + 0x28u + 0x20u, 1u);
        m.put(sentries + 0x50u + 0x20u, 2u);
        m.put(sentries + 0x78u + 0x20u, 3u);
    } else if (kind == 4u) {
        // Inactive eval thread (skip tick)
        m.put(threads_data + 0x418u, 0x00000000u);
        m.put(scen + 0x1c0u, 2u);
        m.put(scen + 0x1b8u, 2u);
        m.put(sentries + 0x00u + 0x20u, 0u);
        m.put(sentries + 0x28u + 0x20u, 5u);
    } else {
        // Active eval thread, mixed type != 0x1f and == 0x1f (with invalid & valid val)
        m.put(threads_data + 0x418u, 0x01000000u);
        m.put(scen + 0x1c0u, 2u);
        m.put(gentries + 0x20u, (kind == 5u) ? 0x001fu : 0x0005u);
        m.put(gentries + 0x28u + 0x20u, 0x0007u);
        m.put(scen + 0x1b8u, 3u);
        m.put(sentries + 0x00u + 0x20u, 1u);
        m.put(sentries + 0x28u + 0x20u, 2u);
        m.put(sentries + 0x50u + 0x20u, 4u);
    }
    if ((n % 31u) == 30u) m.drop(0x505e5cu);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(
        s,
        [](auto &v) { original::native_frame_misc_reference_211360(v); },
        [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) { original::dispatch(v, target, site, tail); });
}
void reference(WorldState &s) { original::run_211360(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_UI_SCRIPT_STARTUP_RESET_HS_RUNTIME_FOR_NEW_MAP");
    std::mt19937 rng(0x211360u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 3u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
