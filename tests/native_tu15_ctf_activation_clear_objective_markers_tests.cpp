// Validate native TU1.5 CTF activation clear_objective_markers (15D750).
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/multiplayer/native_tu15_ctf_activation_clear_objective_markers.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_ctf_activation_clear_objective_markers_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    log_call(mix(entry_hash(s, target), site));
    const std::uint32_t ret = s.pop();
    const std::uint32_t arg = r(s.memory, s.gp[4], 4);
    s.gp[4] += 4u;
    s.gp[0] = arg ^ ret;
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
    const std::uint32_t gg = 0x30001000u;
    const std::uint32_t scen = 0x30002000u;
    const std::uint32_t eg = 0x30003000u;
    const std::uint32_t markers = 0x30005000u;
    c.abi.gp[7] = markers;
    m.put(0x4f3218u, gg);
    m.put(0x4ecc20u, scen);
    m.put(0x4f63b8u, eg);
    const unsigned mode = n % 6u;
    if (mode == 0u) {
        m.put(gg + 0xcu, 4u, 1);
    } else if (mode == 1u) {
        m.put(gg + 0xcu, 2u, 1);
        m.put(gg + 0x184u, std::uint32_t(rng()) & ~8u);
        m.put(eg + 0x6eu, 1u + (std::uint32_t(rng()) & 7u), 2);
    } else if (mode == 2u) {
        m.put(gg + 0xcu, 2u, 1);
        m.put(gg + 0x184u, std::uint32_t(rng()) | 8u);
        m.put(scen + 0x120u, (rng() & 1u) ? 0u : 0xffffffffu);
    } else {
        m.put(gg + 0xcu, std::uint32_t(rng() % 4u), 1);
        m.put(gg + 0x184u, (mode == 3u) ? (std::uint32_t(rng()) | 8u) : (std::uint32_t(rng()) & ~8u));
        m.put(eg + 0x6eu, 0u, 2);
        const std::uint32_t cnt = 1u + (std::uint32_t(rng()) % 6u);
        m.put(scen + 0x120u, cnt);
        for (std::uint32_t k = 0; k < cnt; ++k) {
            m.put(markers + k * 8u, (rng() & 1u) ? 0xffffffffu : (0x1000u + k));
            m.put(markers + k * 8u + 4u, std::uint32_t(rng()) & 0xffffu, 2);
            m.put(markers + k * 8u + 6u, std::uint32_t(rng()) & 0xffffu, 2);
        }
        if (mode == 5u && (n % 23u) == 22u) m.denied_write = markers + 4u;
    }
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_15d750(v); }, [](auto &v, std::uint32_t t, std::uint32_t site) { original::dispatch(v, t, site, false); });
}
void reference(WorldState &s) { original::run_15d750(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CTF_ACTIVATION_CLEAR_OBJECTIVE_MARKERS");
    std::mt19937 rng(0x15d750u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
