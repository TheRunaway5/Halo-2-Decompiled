// Validate native TU1.5 profile binding slot update applier (55E30).
#include "native_tu15_frame_misc_harness.hpp"
#include "input/native_tu15_profile_binding_apply_slot_update.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_profile_binding_apply_slot_update_detail;

namespace {
constexpr std::uint32_t kDevice = 0x20020000u;
constexpr std::uint32_t kPreset = 0x20021000u;

void stub_33ce8d(WorldState &s) {
    const auto hash = entry_hash(s, 0x33ce8du);
    log_call(hash);
    if (policy == 2u) throw std::runtime_error("thunk fault");
    std::mt19937_64 random(hash);
    s.gp[0] = (policy == 3u) ? 0x80004005u : 0u;
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 16u; // stdcall ret 12
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void run_33ce8d(WorldState &s) { stub_33ce8d(s); }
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
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x5386du);

    for (std::uint32_t at = kDevice; at < kDevice + 0x80u; at += 4u) m.put(at, 0u);
    m.put(kDevice + 4u, (shape == 0u) ? 0u : 1u);
    m.put(kDevice + 0x10u, 0x20030000u);
    for (std::uint32_t i = 0u; i < 4u; ++i) m.put(kPreset + i * 4u, std::uint32_t(rng()));
    if (shape == 5u) m.drop(kPreset + 8u);

    random_abi(rng, c, stack);
    c.abi.gp[0] = pick(4u);
    c.abi.gp[3] = kDevice;
    c.abi.gp[6] = kPreset;
    if (shape == 1u) c.policy = 3u;
    else if (shape == 2u) c.policy = 2u;
    else c.policy = 0u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_55e30(v); },
        [](auto &v) { stub_33ce8d(v); });
}
void reference(WorldState &s) { original::run_55e30(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_PROFILE_BINDING_APPLY_SLOT_UPDATE");
    std::mt19937 rng(0x55e30u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
