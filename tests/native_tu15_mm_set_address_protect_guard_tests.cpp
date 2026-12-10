// Validate native TU1.5 MmSetAddressProtect zero-size guard (2DB4CA) against
// its source body in source_renderer_target_storage_tu15_generated.cpp (and
// variants in source_startup_sound_storage and physics_live_support).
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/renderer/native_tu15_mm_set_address_protect_guard.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_mm_set_address_protect_guard_detail;

namespace {
constexpr std::uint32_t scratch = 0x10030000u;

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    w(s.memory, s.observe, target, scratch, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 16u; // stdcall RET 12
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(s, t, p, tail); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 5u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack + 0u, 0x2db500u);
    m.put(scratch, 0u);
    m.put(0x41b648u, 0x410100u);

    m.put(stack + 4u, 0x80100000u);
    m.put(stack + 8u, (shape == 0u || shape == 2u) ? 0u : (0x1000u * (1u + pick(16u))));
    m.put(stack + 12u, 0x404u);

    if (shape == 4u) {
        if (pick(2u)) m.drop(stack + 8u);
        else m.drop(0x41b648u);
    }

    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_2db4ca(v); }, dispatch_stub);
}
void reference(WorldState &s) { original::run_2db4ca(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_MM_SET_ADDRESS_PROTECT_GUARD");
    std::mt19937 rng(0x2db4cau + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
