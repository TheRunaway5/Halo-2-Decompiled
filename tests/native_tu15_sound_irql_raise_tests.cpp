// Validate native TU1.5 Xbox audio IRQL lock raise (383D70) against
// its source bodies across 6 audio units.
#include "audio/native_tu15_sound_irql_raise.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_irql_raise_detail;

namespace {
constexpr std::uint32_t lock_base = 0x10010000u;
constexpr std::uint32_t kpcr_base = 0x10020000u;
constexpr std::uint32_t iat_target = 0x399100u;
constexpr std::uint32_t scratch = 0x10030000u;

void dispatch_child(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    const auto hash = entry_hash(s, target ^ site ^ (tail ? 1u : 0u));
    log_call(hash);
    w(s.memory, s.observe, target, scratch, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u; // ret 0
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    dispatch_child(s, target, site, tail);
}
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
    m.put(stack, 0x38f3eau);
    m.put(scratch, 0u);

    const std::uint32_t lock = lock_base + pick(8u) * 0x10u;
    const std::uint32_t fs_base = kpcr_base + pick(8u) * 0x100u;
    m.put(lock + 0u, std::uint32_t(rng()));
    m.put(lock + 4u, std::uint32_t(rng()));
    m.put(0x41b7acu, iat_target + pick(4u) * 4u);

    std::uint8_t irql = 0u;
    switch (shape) {
    case 0:
    case 1:
    case 2: // already_at_dispatch_level (irql >= 2)
        irql = static_cast<std::uint8_t>(2u + pick(14u));
        break;
    case 3:
    case 4:
    case 5:
    case 6: // raised_to_dispatch_level (irql < 2: 0 or 1)
        irql = static_cast<std::uint8_t>(pick(2u));
        break;
    default: // fault injection
        irql = 0u;
        {
            const std::uint32_t drops[]{fs_base + 0x24u, 0x41b7acu};
            if (n & 8u) m.drop(drops[pick(2u)]);
            else m.denied_write = (n & 16u) ? (lock + 4u) : lock;
        }
        break;
    }

    m.put(fs_base + 0x24u, irql, 1);
    random_abi(rng, c, stack);
    c.abi.gp[1] = lock;
    c.abi.fs_base = fs_base;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_383d70(v); }, dispatch_child);
}
void reference(WorldState &s) { original::run_383d70(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_IRQL_RAISE");
    std::mt19937 rng(0x383d70u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
