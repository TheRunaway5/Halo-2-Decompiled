// Validate native TU1.5 AI prop actor iterator initializer (20CFF0) against
// its source bodies in source_ai_frame and source_ai_actor. Covers AI
// disabled, orphan prop_handle == -1, normal prop handle, and memory faults.
#include "campaign/ai/native_tu15_ai_prop_actor_iter_init.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_ai_prop_actor_iter_init_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
constexpr std::uint32_t ai_globals = 0x10100000u;
constexpr std::uint32_t props_hdr = 0x10110000u;
constexpr std::uint32_t props_data = 0x10111000u;
constexpr std::uint32_t iter_buf = 0x10120000u;

Case author(std::mt19937 &rng, unsigned index) {
    Case c;
    auto &m = c.memory;
    const auto shape = index % 8u;
    const auto stack = 0x20030000u + std::uint32_t(rng() % 16u) * 4u;

    for (auto at = stack - 0x40u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = ai_globals; at < ai_globals + 0x30u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = props_hdr; at < props_hdr + 0x60u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = props_data; at < props_data + 0x98u * 6u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = iter_buf; at < iter_buf + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));

    m.put(0x5020a8u, ai_globals);
    m.put(0x52be7cu, props_hdr);
    m.put(props_hdr + 0x44u, props_data);
    m.put(ai_globals + 0x01u, 1u, 1);
    m.put(ai_globals + 0x14u, 0xaa000001u);

    std::uint32_t prop_handle = (std::uint32_t(rng()) << 16u) | (rng() % 6u);
    if (shape == 0u) {
        m.put(ai_globals + 0x01u, 0u, 1);
    } else if (shape == 1u) {
        prop_handle = 0xffffffffu;
    } else if (shape == 2u) {
        const auto drop = rng() % 4u;
        if (drop == 0u) m.drop(0x5020a8u);
        else if (drop == 1u) m.drop(ai_globals);
        else if (drop == 2u) m.drop(0x52be7cu);
        else m.drop(props_data);
    }

    m.put(stack + 0u, 0x22223333u);
    random_abi(rng, c, stack);
    c.abi.gp[0] = prop_handle;
    c.abi.gp[1] = iter_buf;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_20cff0(v); });
}
void reference(WorldState &s) { original::run_20cff0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_AI_PROP_ACTOR_ITER_INIT");
    std::mt19937 rng(0x20cff0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        const auto c = author(rng, n);
        if (!compare(n, c, native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 3u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
