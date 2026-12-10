// Validate native TU1.5 CTF activation unit_team_from_datum (106350).
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/multiplayer/native_tu15_ctf_activation_unit_team_from_datum.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_ctf_activation_unit_team_from_datum_detail;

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
    const std::uint32_t obj_idx = std::uint32_t(rng() & 0x3fu);
    const std::uint32_t tag_idx = std::uint32_t(rng() & 0x3fu);
    c.abi.gp[0] = ((std::uint32_t(rng()) & 0xffffu) << 16u) | obj_idx;
    const std::uint32_t obj_arr = 0x30001000u;
    const std::uint32_t obj_base = 0x30002000u;
    const std::uint32_t obj_ptr = 0x30004000u;
    const std::uint32_t tag_base = 0x30006000u;
    const std::uint32_t tag_data = 0x30008000u;
    m.put(0x4ecbd0u, obj_arr);
    m.put(obj_arr + 0x44u, obj_base);
    m.put(obj_base + obj_idx * 12u + 8u, obj_ptr);
    m.put(obj_ptr, ((std::uint32_t(rng()) & 0xffffu) << 16u) | tag_idx);
    m.put(0x4f0414u, tag_base);
    m.put(tag_base + tag_idx * 16u + 8u, tag_data);
    m.put(tag_data + 0x290u, std::uint32_t(rng()) & 0xffffu, 2);
    if ((n % 19u) == 18u) m.drop(tag_data);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_106350(v); });
}
void reference(WorldState &s) { original::run_106350(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CTF_ACTIVATION_UNIT_TEAM_FROM_DATUM");
    std::mt19937 rng(0x106350u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
