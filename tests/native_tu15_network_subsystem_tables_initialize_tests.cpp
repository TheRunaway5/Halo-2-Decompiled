// Validate native TU1.5 network subsystem tables initializer (69220).
#include "native_tu15_frame_misc_harness.hpp"
#include "platform/native_tu15_network_subsystem_tables_initialize.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_network_subsystem_tables_initialize_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;

void vtable_populate_stub(WorldState &s) {
    const auto hash = entry_hash(s, 0x85e70u);
    log_call(hash);
    if (policy == 1u) throw std::runtime_error("vtable fault");
    const std::uint32_t count_a = r(s.memory, s.gp[4] + 4u, 4);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, 0x85e70u, kScratch, 4, acc ^ s.gp[0] ^ s.gp[1] ^ count_a ^ std::uint32_t(hash));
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
using frame_misc_harness::sign_extend;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void run_85e70(WorldState &s) { vtable_populate_stub(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 16u;
    const auto stack = 0x20010400u + pick(32u) * 4u;

    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x66554433u);
    m.put(0x4dc040u, std::uint32_t(rng()));
    m.put(0x4dc04cu, std::uint32_t(rng()));
    m.put(0x4dc050u, std::uint32_t(rng()));
    m.put(0x4dc054u, std::uint32_t(rng()));
    for (std::uint32_t addr = 0x555780u; addr < 0x555920u; addr += 4u)
        m.put(addr, std::uint32_t(rng()));
    m.put(kScratch, std::uint32_t(rng()));

    if (shape == 2u) m.drop(0x4dc054u);
    else if (shape == 3u) m.drop(0x555820u);

    random_abi(rng, c, stack);
    if (shape == 1u) c.abi.eflags |= 0x400u;
    else c.abi.eflags &= ~0x400u;
    c.policy = (shape == 4u) ? 1u : 0u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_69220(v); },
        [](auto &v) { vtable_populate_stub(v); });
}
void reference(WorldState &s) { original::run_69220(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_NETWORK_SUBSYSTEM_TABLES_INITIALIZE");
    std::mt19937 rng(0x69220u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 5u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
