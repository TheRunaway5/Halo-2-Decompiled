// Validate native TU1.5 CTF activation initialize_engine_state (15AFB0).
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/multiplayer/native_tu15_ctf_activation_initialize_engine_state.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_ctf_activation_initialize_engine_state_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    log_call(mix(mix(entry_hash(s, target), site), tail ? 1u : 0u));
    if (target == 0xb7d60u) {
        (void)s.pop();
        const std::uint32_t a0 = r(s.memory, s.gp[4], 4);
        s.gp[4] += 8u;
        s.gp[0] = (a0 & 1u) ? 0xffffffffu : (0x00100000u | (a0 & 0x3ffu));
        s.flags.logic(s.gp[0], 4);
        return;
    }
    if (target == 0x8df30u) {
        (void)s.pop();
        const std::uint32_t arg_tbl = r(s.memory, s.gp[4], 4);
        const std::uint32_t arg_type = r(s.memory, s.gp[4] + 4u, 4);
        s.gp[4] += 8u;
        const std::uint32_t seq = r(s.memory, 0x30090000u, 4);
        w(s.memory, s.observe, 0x8df30u, 0x30090000u, 4, seq + 1u);
        s.gp[0] = ((seq & 3u) == 3u) ? 0xffffffffu : (((arg_type & 0xffu) << 16u) | ((seq + arg_tbl) & 0x1fu));
        s.flags.logic(s.gp[0], 4);
        return;
    }
    if (target == 0x162001u) {
        (void)s.pop();
        s.gp[0] = r(s.memory, 0x30090004u, 4);
        s.flags.logic(s.gp[0], 4);
        return;
    }
    const std::uint32_t ret = s.pop();
    s.gp[0] = (s.gp[0] ^ target ^ ret ^ site) + (tail ? 3u : 0u);
    s.gp[1] ^= target;
    s.gp[2] ^= (site >> 2u);
    s.flags.logic(s.gp[0], 4);
}
static void run_15a560(WorldState &s) { dispatch(s, 0x15a560u, 0x15afd6u, false); }
static void run_15f5e0(WorldState &s) { dispatch(s, 0x15f5e0u, 0x15b085u, false); }
static void run_15b840(WorldState &s) { dispatch(s, 0x15b840u, 0x15b1c3u, true); }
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
    const std::uint32_t lplayers = 0x30008000u;
    const std::uint32_t sim_state = 0x30010000u;
    const std::uint32_t sim_world = 0x30020000u;
    const std::uint32_t etype = std::uint32_t(rng() & 7u);
    m.put(0x4f63b8u, globals);
    m.put(0x4f3218u, gglobals);
    m.put(0x4f54f0u, lplayers);
    m.put(0x4dc04cu, sim_state);
    m.put(sim_state + 4u, sim_world);
    static constexpr std::uint32_t roles[]{0u, 3u, 4u, 5u, 4u};
    m.put(sim_state + 8u, roles[n % 5u]);
    m.put(globals + 0xc14u, etype);
    m.put(globals + 0xf4u, std::uint32_t(rng()) & 0xffu, 1);
    m.put(0x46a0d0u, std::uint32_t(rng()));
    m.put(engine, vtable);
    m.put(vtable + 0x9cu, 0x162001u);
    m.put(vtable + 0x30u, 0x162002u);
    m.put(0x30090000u, std::uint32_t(rng()) & 3u);
    m.put(0x30090004u, ((n & 3u) == 0u) ? 0xffffffffu : std::uint32_t(rng()));
    for (std::uint32_t k = 0; k < 32u; ++k) {
        m.put(sim_world + 0x2098u + k * 36u + 0x1cu, std::uint32_t(rng()));
    }
    const unsigned lmask = (n >> 1u) & 0xfu;
    for (std::uint32_t k = 0; k < 4u; ++k) {
        m.put(lplayers + 0xcu + k * 4u, (lmask & (1u << k)) ? (0x100u + k) : 0xffffffffu);
    }
    for (std::uint32_t k = 0; k < 4u; ++k) m.put(globals + 0xe4u + k * 4u, std::uint32_t(rng()));
    m.put(globals + 0x6cu, std::uint32_t(rng()) & 0xffffu, 2);
    m.put(globals + 0xc04u, std::uint32_t(rng()));
    m.put(globals + 0x24u, std::uint32_t(rng()));
    m.put(globals + 0x28u, std::uint32_t(rng()));
    for (std::uint32_t k = 0; k < 16u; ++k) m.put(globals + 0x2cu + k * 4u, std::uint32_t(rng()));
    if ((n % 7u) == 0u) {
        m.put(0x56dfa0u + etype * 4u, 0u);
    } else {
        m.put(0x56dfa0u + etype * 4u, engine);
        m.put(gglobals + 0xcu, ((n & 1u) == 0u) ? 4u : std::uint32_t(rng() % 4u), 1);
        if ((n % 19u) == 18u) m.drop(lplayers);
    }
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_15afb0(v); }, [](auto &v, std::uint32_t t, std::uint32_t site, bool tail) { original::dispatch(v, t, site, tail); });
}
void reference(WorldState &s) { original::run_15afb0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CTF_ACTIVATION_INITIALIZE_ENGINE_STATE");
    std::mt19937 rng(0x15afb0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
