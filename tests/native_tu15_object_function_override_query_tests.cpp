// Validate native TU1.5 object function override query (10FB70).
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/objects/native_tu15_object_function_override_query.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_object_function_override_query_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 9u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));

    constexpr std::uint32_t globals = 0x10010000u;
    constexpr std::uint32_t time_g = 0x10020000u;
    constexpr std::uint32_t out_val = 0x10030000u;
    constexpr std::uint32_t out_slot = 0x10030010u;

    const std::uint32_t handle = 0x10000000u | (1u + pick(4095u));
    const std::uint32_t func_name = 0x20000000u | (1u + pick(4095u));

    m.put(stack, 0x10fc25u);
    m.put(stack + 4u, func_name);
    m.put(stack + 8u, out_val);
    m.put(stack + 0xcu, out_slot);

    m.put(0x51daf4u, globals);
    m.put(0x51df54u, time_g);
    m.put(time_g + 0x8u, 1000u);
    m.put(out_val, std::uint32_t(rng()));
    m.put(out_slot, std::uint32_t(rng()));

    for (std::uint32_t i = 0; i < 32u; ++i) {
        m.put(globals + 0x280u + i * 4u, (i == 3u) ? handle : 0xffffffffu);
        const std::uint32_t e = globals + i * 0x14u;
        m.put(e + 0x0u, (i == 3u) ? (func_name ^ 1u) : 0u);
        m.put(e + 0x4u, std::bit_cast<std::uint32_t>(0.25f));
        m.put(e + 0x8u, std::bit_cast<std::uint32_t>(0.75f));
        m.put(e + 0xcu, 900u);
        m.put(e + 0x10u, 200u);
    }

    if (shape >= 2u && shape <= 4u) {
        const std::uint32_t match_slot = pick(32u);
        m.put(globals + 0x280u + match_slot * 4u, handle);
        const std::uint32_t e = globals + match_slot * 0x14u;
        m.put(e + 0x0u, func_name);
        m.put(e + 0x4u, std::bit_cast<std::uint32_t>(float(pick(100u)) * 0.1f));
        m.put(e + 0x8u, std::bit_cast<std::uint32_t>(float(pick(100u)) * 0.1f));
        if (shape == 2u) {
            // elapsed < duration && duration != 0 (interpolated)
            m.put(e + 0xcu, 950u);
            m.put(e + 0x10u, 100u);
        } else if (shape == 3u) {
            // elapsed >= duration (completed)
            m.put(e + 0xcu, 800u);
            m.put(e + 0x10u, 100u);
        } else {
            // elapsed < 0 && duration == 0 (zero duration clamp)
            m.put(e + 0xcu, 1050u);
            m.put(e + 0x10u, 0u);
        }
    }

    if (shape >= 5u) {
        const std::uint32_t drops[]{0x51daf4u, globals, 0x51df54u, out_val};
        m.drop(drops[shape - 5u]);
    }

    random_abi(rng, c, stack);
    c.abi.gp[3] = (shape == 0u) ? 0xffffffffu : handle;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_10fb70(v); });
}
void reference(WorldState &s) { original::run_10fb70(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_OBJECT_FUNCTION_OVERRIDE_QUERY");
    std::mt19937 rng(0x10fb70u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
