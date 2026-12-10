// Validate native TU1.5 CTF activation point_below_kill_plane (165610).
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/multiplayer/native_tu15_ctf_activation_point_below_kill_plane.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_ctf_activation_point_below_kill_plane_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    log_call(mix(entry_hash(s, target), site));
    (void)s.pop();
    const std::uint32_t out_ptr = s.gp[1];
    w(s.memory, s.observe, 0xfce50u, out_ptr + 0u, 4, 0x3f800000u);
    w(s.memory, s.observe, 0xfce50u, out_ptr + 4u, 4, 0x40000000u);
    w(s.memory, s.observe, 0xfce50u, out_ptr + 8u, 4, r(s.memory, 0x30090000u, 4));
    s.gp[0] ^= out_ptr;
    s.flags.logic(s.gp[0], 4);
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
void fill_words(Memory &m, std::uint32_t base, std::uint32_t count, std::mt19937 &rng) {
    for (std::uint32_t k = 0; k < count; ++k) m.put(base + k * 4u, std::uint32_t(rng()));
}

void store_sim_entity(Memory &m, std::uint32_t sim_state, std::uint32_t sim_world,
                      std::uint32_t sim_entities, std::uint32_t role,
                      std::uint32_t datum, std::uint8_t flags_byte, std::uint32_t mask) {
    m.put(0x4dc04cu, sim_state);
    m.put(sim_state + 0x4u, sim_world);
    m.put(sim_state + 0x8u, role);
    m.put(sim_world + 0x20a4u, sim_entities);
    const std::uint32_t idx = datum & 0x3ffu;
    m.put(sim_entities + idx * 8u + 0x44u, flags_byte, 1);
    const std::uint32_t entry = sim_world + 0x2098u + idx * 36u + 0x14u;
    m.put(entry + 0xcu, mask);
}

Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (std::uint32_t(rng() % 32u) * 4u);
    fill_words(m, stack - 0x60u, 0x30u, rng);
    m.put(stack, 0x00123456u);
    random_abi(rng, c, stack);
    const std::uint32_t scen = 0x30001000u;
    const std::uint32_t plane = 0x30002000u;
    m.put(0x4ecc20u, scen);
    m.put(scen + 0x31cu, plane);
    m.put(0x46a0e8u, (n % 11u == 10u) ? 0x80000000u : 0x00000000u);
    const unsigned mode = n % 7u;
    if (mode == 0u) {
        m.put(scen + 0x318u, (rng() & 1u) ? 0u : 0xffffffffu);
    } else if (mode == 1u) {
        m.put(scen + 0x318u, 1u);
        m.put(plane + 8u, (rng() & 1u) ? 0x00000000u : 0x80000000u);
    } else if (mode == 2u) {
        m.put(scen + 0x318u, 1u);
        m.put(plane + 8u, 0xc1200000u);
        c.abi.gp[2] = 0u;
    } else if (mode == 3u) {
        m.put(scen + 0x318u, 1u);
        m.put(plane + 8u, 0xc1200000u);
        c.abi.gp[2] = 0x12345678u;
        m.put(0x30090000u, (rng() & 1u) ? 0xc1200000u : 0x41200000u);
    } else if (mode == 4u) {
        m.put(scen + 0x318u, 1u);
        m.put(plane + 8u, 0xc1200000u);
        c.abi.gp[2] = 0x12345678u;
        m.put(0x30090000u, 0xc1a00000u);
    } else if (mode == 5u) {
        m.put(scen + 0x318u, 1u);
        static constexpr std::uint32_t specials[]{0x7fc00000u, 0xff800000u, 0x7f800000u, 0x3f800000u, 0xbf800000u};
        m.put(plane + 8u, specials[rng() % 5u]);
        c.abi.gp[2] = 1u | std::uint32_t(rng());
        m.put(0x30090000u, specials[rng() % 5u]);
    } else {
        m.put(scen + 0x318u, 1u);
        m.drop(plane);
    }
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_165610(v); }, [](auto &v, std::uint32_t t, std::uint32_t site) { original::dispatch(v, t, site, false); });
}
void reference(WorldState &s) { original::run_165610(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CTF_ACTIVATION_POINT_BELOW_KILL_PLANE");
    std::mt19937 rng(0x165610u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
