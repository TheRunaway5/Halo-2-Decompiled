// Validate native TU1.5 CTF activation reset_player_objectives (160680).
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/multiplayer/native_tu15_ctf_activation_reset_player_objectives.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_ctf_activation_reset_player_objectives_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    log_call(mix(entry_hash(s, target), site));
    s.pop();
    const std::uint32_t iter = s.gp[6];
    const std::uint32_t arr = r(s.memory, iter + 4u, 4);
    const std::uint32_t count = r(s.memory, arr, 4);
    const std::uint32_t idx = r(s.memory, iter + 12u, 4) + 1u;
    if (idx < count) {
        const std::uint32_t ptr = r(s.memory, arr + 4u + idx * 4u, 4);
        w(s.memory, s.observe, 0x1a8e50u, iter + 0u, 4, ptr);
        w(s.memory, s.observe, 0x1a8e50u, iter + 8u, 4, 0xe0000000u | idx);
        w(s.memory, s.observe, 0x1a8e50u, iter + 12u, 4, idx);
        s.set(0, 1u, 1, 0);
    } else {
        s.set(0, 0u, 1, 0);
    }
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
    const std::uint32_t arr = 0x30001000u;
    const std::uint32_t eg = 0x30002000u;
    const std::uint32_t etype = std::uint32_t(rng() & 7u);
    const std::uint32_t count = (n % 5u == 0u) ? 0u : (1u + (std::uint32_t(rng()) % 4u));
    m.put(0x4f54f4u, arr);
    m.put(arr, count);
    m.put(0x4f63b8u, eg);
    m.put(eg + 0xc14u, etype);
    m.put(0x56dfa0u + etype * 4u, (n % 7u == 1u) ? 0u : 0x30090000u);
    static constexpr std::uint32_t roles[]{0u, 3u, 4u, 5u, 4u};
    const std::uint32_t role = roles[n % 5u];
    for (std::uint32_t k = 0; k < count; ++k) {
        const std::uint32_t p = 0x30004000u + k * 0x200u;
        m.put(arr + 4u + k * 4u, p);
        m.put(p + 0x164u, std::uint32_t(rng()));
        m.put(eg + (0xabu + k * 3u) * 8u, std::uint32_t(rng()) & 0xffu, 1);
        const std::uint32_t sim_d = ((rng() & 3u) == 0u) ? 0xffffffffu : (0x00010000u | (k + 2u));
        m.put(eg + 0x2cu + k * 4u, sim_d);
        if (sim_d != 0xffffffffu) {
            store_sim_entity(m, 0x30010000u, 0x30020000u, 0x30040000u,
                             role, sim_d, (rng() & 1u) ? 0x04u : 0x00u, std::uint32_t(rng()));
        }
    }
    if ((n % 23u) == 22u && count > 0u) m.denied_write = 0x30004000u + 0x164u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_160680(v); }, [](auto &v, std::uint32_t t, std::uint32_t site) { original::dispatch(v, t, site, false); });
}
void reference(WorldState &s) { original::run_160680(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CTF_ACTIVATION_RESET_PLAYER_OBJECTIVES");
    std::mt19937 rng(0x160680u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
