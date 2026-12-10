// Validate native TU1.5 Bink memory subsystem startup (1589D0) against
// its source body in source_bink_memory_startup_tu15_generated.cpp.
#include "native_tu15_frame_misc_harness.hpp"
#include "platform/media/native_tu15_bink_memory_startup.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_bink_memory_startup_detail;

namespace {
constexpr std::uint32_t scratch = 0x10010000u;

void thunk_child(WorldState &s) {
    auto hash = entry_hash(s, 0x3ec900u);
    hash = mix(hash, r(s.memory, s.gp[4] + 4u, 4));
    hash = mix(hash, r(s.memory, s.gp[4] + 8u, 4));
    log_call(hash);
    w(s.memory, s.observe, 0x3ec900u, scratch, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 12u; // ret 8
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void run_3ec900(WorldState &s) { thunk_child(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 8u;
    const auto stack = 0x20010200u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x40u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    for (std::uint32_t at = 0x4f5a58u - 0x100u; at < 0x4f5a58u + 0x100u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(scratch, 0u);
    m.put(stack, 0x123456u);

    if (shape == 7u) {
        m.denied_write = 0x4f5a58u;
    }

    random_abi(rng, c, stack);
    if (shape == 0u || shape == 1u) c.abi.eflags &= ~0x400u;
    else if (shape == 2u || shape == 3u) c.abi.eflags |= 0x400u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_1589d0(v); }, thunk_child);
}
void reference(WorldState &s) { original::run_1589d0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_BINK_MEMORY_STARTUP");
    std::mt19937 rng(0x1589d0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
