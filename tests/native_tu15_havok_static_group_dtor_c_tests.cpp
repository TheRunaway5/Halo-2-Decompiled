// Validate native TU1.5 Havok static action-group atexit destructor C (383C10).
#include "native_tu15_frame_misc_harness.hpp"
#include "physics/native_tu15_havok_static_group_dtor_c.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_havok_static_group_dtor_c_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;

void thunk_child(WorldState &s) {
    const auto hash = entry_hash(s, 0x31f810u);
    log_call(hash);
    w(s.memory, s.observe, 0x31f810u, kScratch, 4, s.gp[1] ^ std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u;
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void run_31f810(WorldState &s) { thunk_child(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x383c15u);
    m.put(kScratch, 0u);
    if (n % 5u == 4u) m.drop(kScratch);

    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_383c10(v); }, thunk_child);
}
void reference(WorldState &s) { original::run_383c10(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_HAVOK_STATIC_GROUP_DTOR_C");
    std::mt19937 rng(0x383c10u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
