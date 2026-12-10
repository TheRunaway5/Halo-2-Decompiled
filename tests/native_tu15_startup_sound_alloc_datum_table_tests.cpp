// Validate native TU1.5 startup sound datum table allocator (11F5E0).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_startup_sound_alloc_datum_table.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_startup_sound_alloc_datum_table_detail;

namespace {
void stub_dispatch(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    if (policy == 2u && target == 0x166a80u) throw std::runtime_error("account fault");
    if (policy == 3u && target == 0x16e450u) throw std::runtime_error("init fault");
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += (target == 0x166a80u) ? 8u : 16u;
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t pc, bool b) {
    stub_dispatch(s, target, pc, b);
}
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
    m.put(stack, 0x11f660u);
    m.put(stack + 4u, 0x463384u);
    m.put(stack + 8u, 0x10u + pick(0x100u));
    m.put(0x51db00u, 0x30000000u + pick(4u)); // unaligned + aligned bases
    m.put(0x51db04u, pick(4096u));
    m.put(0x474cbcu, 0x20030000u);
    if (shape == 5u) m.drop(0x51db00u);
    random_abi(rng, c, stack);
    c.abi.gp[0] = (shape == 0u) ? 0u : (1u + pick(512u));
    if (shape == 2u) c.policy = 2u;
    else if (shape == 3u) c.policy = 3u;
    else c.policy = 0u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_11f5e0(v); },
        [](auto &v, std::uint32_t target, std::uint32_t pc) { stub_dispatch(v, target, pc, false); });
}
void reference(WorldState &s) { original::run_11f5e0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_STARTUP_SOUND_ALLOC_DATUM_TABLE");
    std::mt19937 rng(0x11f5e0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 1u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
