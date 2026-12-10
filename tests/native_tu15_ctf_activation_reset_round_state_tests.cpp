// Validate native TU1.5 CTF activation reset_round_state (15A560).
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/multiplayer/native_tu15_ctf_activation_reset_round_state.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_ctf_activation_reset_round_state_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    log_call(mix(mix(entry_hash(s, target), site), tail ? 1u : 0u));
    const std::uint32_t ret = s.pop();
    if (target == 0x1f1a60u) {
        const std::uint32_t arg = r(s.memory, s.gp[4], 4);
        s.gp[4] += 4u;
        s.gp[0] = arg ^ ret ^ 0x1f1a60u;
        s.flags.logic(s.gp[0], 4);
        return;
    }
    s.gp[0] = (s.gp[0] ^ target ^ ret) + (tail ? 1u : 0u);
    s.gp[1] ^= target;
    s.gp[2] ^= (target >> 4u);
    s.flags.logic(s.gp[0], 4);
}
static void run_160680(WorldState &s) { dispatch(s, 0x160680u, 0x15a5b9u, false); }
static void run_15d750(WorldState &s) { dispatch(s, 0x15d750u, 0x15a5c4u, false); }
static void run_1f1a60(WorldState &s) { dispatch(s, 0x1f1a60u, 0x15a5ebu, false); }
static void run_15a500(WorldState &s) { dispatch(s, 0x15a500u, 0x15a610u, false); }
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
    const std::uint32_t globals = 0x30001000u;
    const std::uint32_t gglobals = 0x30004000u;
    const std::uint32_t engine = 0x30006000u;
    const std::uint32_t vtable = 0x30007000u;
    const std::uint32_t etype = std::uint32_t(rng() & 7u);
    fill_words(m, globals - 0x100u, 0x100u, rng); // covers DF=1 rep stosd backward
    fill_words(m, globals, 0x80u, rng);
    m.put(0x4f63b8u, globals);
    m.put(0x4f3218u, gglobals);
    m.put(globals + 0xc14u, etype);
    m.put(globals + 0x0u, std::uint32_t(rng()));
    m.put(globals + 0x6eu, std::uint16_t((n & 1u) ? (1 + (rng() & 7u)) : (0 - (rng() & 3u))), 2);
    m.put(gglobals + 0x190u, std::uint32_t(rng()) & 0xffffu, 2);
    m.put(0x51dfa0u, std::uint32_t((n >> 2u) & 1u), 1);
    m.put(0x51dfa1u, std::uint32_t(rng()) & 0xffu, 1);
    m.put(engine, vtable);
    m.put(vtable + 0xcu, 0x00161000u + (std::uint32_t(rng()) & 0xffu));
    const unsigned mode = n % 6u;
    if (mode == 0u) {
        m.put(0x56dfa0u + etype * 4u, 0u);
    } else if (mode == 1u) {
        m.put(0x56dfa0u + etype * 4u, engine);
        m.put(gglobals + 0xcu, 4u, 1);
    } else {
        m.put(0x56dfa0u + etype * 4u, engine);
        m.put(gglobals + 0xcu, std::uint32_t(rng() % 4u), 1);
        if (mode == 5u) m.denied_write = globals + 0xe0u;
    }
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_15a560(v); }, [](auto &v, std::uint32_t t, std::uint32_t site, bool tail) { original::dispatch(v, t, site, tail); });
}
void reference(WorldState &s) { original::run_15a560(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CTF_ACTIVATION_RESET_ROUND_STATE");
    std::mt19937 rng(0x15a560u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
