// Validate native TU1.5 effect particle frame lookup_datum_slot_by_handle (16E940).
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/effects/native_tu15_effect_particle_frame_lookup_datum_slot_by_handle.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_effect_particle_frame_lookup_datum_slot_by_handle_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (std::uint32_t(rng() % 16u) * 4u);
    m.put(stack - 4u, std::uint32_t(rng()));
    m.put(stack, 0x00123456u);
    random_abi(rng, c, stack);
    const std::uint32_t table = 0x20020000u;
    const std::uint32_t data = 0x20030000u;
    const std::uint32_t stride = 0x40u;
    const std::uint32_t max_count = 8u;
    m.put(table + 0x24u, stride);
    m.put(table + 0x38u, max_count);
    m.put(table + 0x44u, data);
    c.abi.gp[6] = table;
    const std::uint32_t mode = n % 5u;
    const std::uint32_t slot_idx = n % max_count;
    const std::uint16_t salt = static_cast<std::uint16_t>((std::uint32_t(rng()) & 0x7ffeu) | 1u);
    if (mode == 0u) {
        c.abi.gp[0] = 0xffffffffu;
    } else if (mode == 1u) {
        c.abi.gp[0] = (static_cast<std::uint32_t>(salt) << 16u) | (max_count + (n % 4u));
    } else if (mode == 2u) {
        m.put(data + slot_idx * stride, 0u);
        c.abi.gp[0] = (static_cast<std::uint32_t>(salt) << 16u) | slot_idx;
    } else if (mode == 3u) {
        m.put(data + slot_idx * stride, static_cast<std::uint32_t>(salt ^ 0x1234u));
        c.abi.gp[0] = (static_cast<std::uint32_t>(salt) << 16u) | slot_idx;
    } else {
        const std::uint16_t signed_salt = (n & 8u) ? static_cast<std::uint16_t>(salt | 0x8000u) : salt;
        m.put(data + slot_idx * stride, static_cast<std::uint32_t>(signed_salt));
        c.abi.gp[0] = (static_cast<std::uint32_t>(signed_salt) << 16u) | slot_idx;
    }
    if (n % 41u == 40u) m.drop(data);
    return c;
}
bool native(WorldState &s) { return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_16e940(v); }); }
void reference(WorldState &s) { original::run_16e940(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_EFFECT_PARTICLE_FRAME_LOOKUP_DATUM_SLOT_BY_HANDLE");
    std::mt19937 rng(0x16e940u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) if (!compare(n, author(rng, n), native, reference, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) { std::fprintf(stderr, "%s\n", e.what()); return 1; }
