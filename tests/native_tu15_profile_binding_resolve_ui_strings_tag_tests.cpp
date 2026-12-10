// Validate native TU1.5 UI strings tag resolver (14AE8D).
#include "native_tu15_frame_misc_harness.hpp"
#include "input/native_tu15_profile_binding_resolve_ui_strings_tag.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_profile_binding_resolve_ui_strings_tag_detail;

namespace {
constexpr std::uint32_t kGlobals = 0x20020000u;

void stub_14ae25(WorldState &s) {
    const auto hash = entry_hash(s, 0x14ae25u);
    log_call(hash);
    if (policy == 2u) throw std::runtime_error("globals fault");
    std::mt19937_64 random(hash);
    s.gp[0] = (policy == 3u) ? 0u : kGlobals;
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u;
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void run_14ae25(WorldState &s) { stub_14ae25(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 6u;
    const auto stack = 0x20010800u + pick(32u) * 4u;
    constexpr std::uint32_t instances = 0x20024000u;
    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x23cc03u);

    m.put(kGlobals + 4u, (shape == 1u) ? 0xffffffffu : (0x80010000u | pick(8u)));
    m.put(0x4f0414u, instances);
    for (std::uint32_t i = 0u; i < 8u; ++i) {
        m.put(instances + i * 0x10u + 8u, 0x30000000u + i * 0x100u);
    }
    if (shape == 5u) m.drop(0x4f0414u);

    random_abi(rng, c, stack);
    if (shape == 0u) c.policy = 3u;
    else if (shape == 2u) c.policy = 2u;
    else c.policy = 0u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_14ae8d(v); },
        [](auto &v) { stub_14ae25(v); });
}
void reference(WorldState &s) { original::run_14ae8d(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_PROFILE_BINDING_RESOLVE_UI_STRINGS_TAG");
    std::mt19937 rng(0x14ae8du + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 3u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
