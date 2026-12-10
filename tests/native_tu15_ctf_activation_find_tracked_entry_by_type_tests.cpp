// Validate native TU1.5 CTF activation find_tracked_entry_by_type (160E50).
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/multiplayer/native_tu15_ctf_activation_find_tracked_entry_by_type.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_ctf_activation_find_tracked_entry_by_type_detail;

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
    const std::uint32_t etype = std::uint32_t(rng() & 7u);
    const std::uint16_t want = std::uint16_t(rng() & 0xffffu);
    c.abi.gp[3] = (std::uint32_t(rng()) & 0xffff0000u) | want;
    m.put(0x4f63b8u, eg);
    m.put(eg + 0xc14u, etype);
    const unsigned mode = n % 5u;
    if (mode == 0u) {
        m.put(0x56dfa0u + etype * 4u, 0u);
    } else if (mode == 1u) {
        m.put(0x56dfa0u + etype * 4u, 0x30009000u);
        m.put(eg + 0xc18u, (rng() & 1u) ? 0u : 0xffffffffu);
    } else {
        m.put(0x56dfa0u + etype * 4u, 0x30009000u);
        const std::uint32_t cnt = 1u + (std::uint32_t(rng()) % 8u);
        m.put(eg + 0xc18u, cnt);
        const std::uint32_t match_idx = std::uint32_t(rng()) % cnt;
        for (std::uint32_t k = 0; k < cnt; ++k) {
            const std::uint16_t val = (mode >= 3u && k == match_idx) ? want : std::uint16_t(want ^ (k + 1u));
            m.put(eg + 0xc20u + k * 0x10u, val, 2);
        }
        if (mode == 4u && (n % 19u) == 18u) m.drop(eg);
    }
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_160e50(v); });
}
void reference(WorldState &s) { original::run_160e50(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CTF_ACTIVATION_FIND_TRACKED_ENTRY_BY_TYPE");
    std::mt19937 rng(0x160e50u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
