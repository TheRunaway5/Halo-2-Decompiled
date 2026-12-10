// Validate native TU1.5 CTF activation flush_round_stats (1F1A60).
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/multiplayer/native_tu15_ctf_activation_flush_round_stats.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_ctf_activation_flush_round_stats_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }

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
    const std::uint32_t eg = 0x30001000u;
    const std::uint32_t gg = 0x30003000u;
    const std::uint32_t tbl = 0x30006000u;
    const std::uint32_t etype = std::uint32_t(rng() & 7u);
    m.put(stack + 4u, tbl);
    m.put(0x4f63b8u, eg);
    m.put(eg + 0xc14u, etype);
    m.put(0x4f3218u, gg);
    m.put(gg + 0x1128u, std::uint32_t((n >> 2u) & 1u), 1);
    const unsigned mode = n % 6u;
    m.put(0x56dfa0u + etype * 4u, (mode == 0u) ? 0u : 0x30009000u);
    const std::uint32_t gsim = (mode == 1u) ? 0xffffffffu : (0x00020000u | (std::uint32_t(rng()) & 0x3fu));
    m.put(eg + 0x28u, gsim);
    static constexpr std::uint32_t roles[]{0u, 3u, 4u, 5u, 4u, 4u};
    const std::uint32_t role = (mode >= 3u) ? 4u : roles[mode];
    const std::uint8_t ef = (mode >= 4u) ? 0x04u : 0x00u;
    store_sim_entity(m, 0x30010000u, 0x30020000u, 0x30040000u, role, gsim, ef, std::uint32_t(rng()));
    for (std::uint32_t p = 0; p < 16u; ++p) {
        const std::uint32_t row = tbl + p * 0x1cu;
        const std::uint16_t rs = ((rng() & 3u) == 0u) ? 0u : std::uint16_t(1u + (rng() & 0xffu));
        m.put(row + 4u, rs, 2);
        m.put(row + 6u, std::uint32_t(rng()) & 0xffffu, 2);
        m.put(row + 0x16u, std::uint32_t(rng()) & 0xffffu, 2);
        m.put(row + 0x18u, std::uint32_t(rng()) & 0xffffu, 2);
        m.put(row + 0x1cu, std::uint32_t(rng()));
    }
    for (std::uint32_t t = 0; t < 8u; ++t) {
        const std::uint32_t row = tbl + 0x1c4u + t * 0x12u;
        const std::uint16_t rs = ((rng() & 3u) == 0u) ? 0u : std::uint16_t(1u + (rng() & 0xffu));
        m.put(row + 0u, rs, 2);
        m.put(row + 2u, std::uint32_t(rng()) & 0xffffu, 2);
    }
    if (mode == 5u && (n % 23u) == 22u) m.denied_write = tbl + 0x1cu;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_1f1a60(v); });
}
void reference(WorldState &s) { original::run_1f1a60(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CTF_ACTIVATION_FLUSH_ROUND_STATS");
    std::mt19937 rng(0x1f1a60u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
