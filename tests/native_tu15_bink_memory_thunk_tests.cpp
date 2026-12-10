// Validate native TU1.5 Bink memory callback thunk (3EC900) against
// its source body in source_bink_memory_startup_tu15_generated.cpp.
#include "native_tu15_frame_misc_harness.hpp"
#include "platform/media/native_tu15_bink_memory_thunk.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_bink_memory_thunk_detail;

namespace {
constexpr std::uint32_t scratch = 0x10010000u;

void handlers_child(WorldState &s) {
    auto hash = entry_hash(s, 0x377460u);
    hash = mix(hash, r(s.memory, s.gp[4] + 4u, 4));
    hash = mix(hash, r(s.memory, s.gp[4] + 8u, 4));
    log_call(hash);
    w(s.memory, s.observe, 0x377460u, scratch, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 12u; // ret 8
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void run_377460(WorldState &s) { handlers_child(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned) {
    Case c;
    auto &m = c.memory;
    const auto stack = 0x20010200u + std::uint32_t(rng() % 32u) * 4u;
    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(scratch, 0u);
    m.put(stack, 0x1589eeu);
    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_3ec900(v); }, handlers_child);
}
void reference(WorldState &s) { original::run_3ec900(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_BINK_MEMORY_THUNK");
    std::mt19937 rng(0x3ec900u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
