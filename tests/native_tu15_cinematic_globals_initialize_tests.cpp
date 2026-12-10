// Validate native TU1.5 cinematic globals allocator & initializer (13E9E0).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_cinematic_globals_initialize.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_cinematic_globals_initialize_detail;

namespace {
void crc_child(WorldState &s) {
    const auto hash = entry_hash(s, 0x166a80u);
    log_call(hash);
    const std::uint32_t crc_ptr = r(s.memory, s.gp[4] + 4u, 4);
    const std::uint32_t val = r(s.memory, s.gp[0], 4);
    const std::uint32_t prev = r(s.memory, crc_ptr, 4);
    w(s.memory, s.observe, 0x166a80u, crc_ptr, 4, (prev ^ val) + s.gp[7]);
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 8u;
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void run_166a80(WorldState &s) { crc_child(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x13ea39u);

    constexpr std::uint32_t heap_base = 0x10100000u;
    const std::uint32_t cursor = pick(32u) * 4u;
    m.put(0x4f2950u, heap_base);
    m.put(0x4f2954u, cursor);
    m.put(0x4f295cu, std::uint32_t(rng()));
    m.put(0x51df50u, std::uint32_t(rng()));
    for (std::uint32_t off = 0u; off < 0x24u; off += 4u)
        m.put(heap_base + cursor + off, std::uint32_t(rng()));
    if (n % 6u == 5u) m.drop((n & 1u) ? 0x4f2950u : heap_base);

    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_13e9e0(v); }, crc_child);
}
void reference(WorldState &s) { original::run_13e9e0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CINEMATIC_GLOBALS_INITIALIZE");
    std::mt19937 rng(0x13e9e0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
