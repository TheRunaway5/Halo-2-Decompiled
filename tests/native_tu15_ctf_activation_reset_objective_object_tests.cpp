// Validate native TU1.5 CTF activation reset_objective_object (160DA0).
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/multiplayer/native_tu15_ctf_activation_reset_objective_object.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_ctf_activation_reset_objective_object_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    log_call(mix(entry_hash(s, target), site));
    const std::uint32_t ret = s.pop();
    if (target == 0xd0a00u) {
        const std::uint32_t a0 = r(s.memory, s.gp[4], 4);
        s.gp[4] += 4u;
        s.gp[0] ^= a0 ^ ret;
    } else if (target == 0xb95d0u) {
        const std::uint32_t a0 = r(s.memory, s.gp[4], 4);
        s.gp[4] += 12u;
        s.gp[0] ^= a0 ^ ret;
    } else if (target == 0xb93e0u) {
        s.gp[0] ^= ret;
    } else if (target == 0x3ddc0u) {
        (void)r(s.memory, s.gp[4], 4);
        s.gp[4] += 4u;
        s.gp[0] = r(s.memory, 0x30090000u, 4);
    }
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
    const std::uint32_t eg = 0x30001000u;
    const std::uint32_t obj_arr = 0x30003000u;
    const std::uint32_t obj_base = 0x30004000u;
    const std::uint32_t obj_ptr = 0x30006000u;
    const std::uint32_t aux_arr = 0x30008000u;
    const std::uint32_t aux_base = 0x30010000u;
    const std::uint32_t etype = std::uint32_t(rng() & 7u);
    const std::uint32_t oidx = std::uint32_t(rng() & 0x3fu);
    const std::uint32_t datum = ((std::uint32_t(rng()) & 0xffffu) << 16u) | oidx;
    c.abi.gp[6] = datum;
    m.put(stack + 4u, 0x3000a000u);
    m.put(0x4f63b8u, eg);
    m.put(eg + 0xc14u, etype);
    m.put(0x4ecbd0u, obj_arr);
    m.put(obj_arr + 0x44u, obj_base);
    m.put(obj_base + oidx * 12u + 8u, obj_ptr);
    m.put(obj_ptr + 0x16cu, (n & 1u) ? (std::uint32_t(rng()) | 0x80u) : (std::uint32_t(rng()) & 0x7fu), 1);
    m.put(obj_ptr + 0x154u, std::uint32_t(rng()));
    m.put(obj_ptr + 0x150u, std::uint32_t(rng()));
    m.put(obj_ptr + 0x14cu, std::uint32_t(rng()));
    m.put(0x474d10u, std::uint32_t(rng()));
    m.put(0x474d08u, std::uint32_t(rng()));
    m.put(0x515f14u, aux_arr);
    m.put(aux_arr + 0x44u, aux_base);
    const std::uint32_t aux_idx = std::uint32_t(rng() & 0xfu);
    m.put(0x30090000u, ((n & 2u) == 0u) ? 0xffffffffu : (0x00100000u | aux_idx));
    m.put(aux_base + (aux_idx << 8u) + 2u, std::uint32_t(rng()) & 0xffu, 1);
    m.put(0x56dfa0u + etype * 4u, (n % 5u == 0u) ? 0u : 0x30009000u);
    if ((n % 23u) == 22u && (n % 5u != 0u)) m.denied_write = obj_ptr + 0x150u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_160da0(v); }, [](auto &v, std::uint32_t t, std::uint32_t site) { original::dispatch(v, t, site, false); });
}
void reference(WorldState &s) { original::run_160da0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CTF_ACTIVATION_RESET_OBJECTIVE_OBJECT");
    std::mt19937 rng(0x160da0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
