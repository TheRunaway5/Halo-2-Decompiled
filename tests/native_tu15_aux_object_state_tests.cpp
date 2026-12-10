// Validate native TU1.5 auxiliary object state initializer (10FA30) against
// its source bodies in source_aux_object_state and source_object_functions.
#include "gameplay/objects/native_tu15_aux_object_state.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_aux_object_state_detail;

namespace {
constexpr std::uint32_t arena_mem = 0x10000000u;
constexpr std::uint32_t scratch = 0x10020000u;

void dispatch_child(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (target != 0x166a80u || site != 0x10fa61u || tail) {
        throw std::runtime_error("Unexpected 10FA30 dispatch");
    }
    auto hash = mix(entry_hash(s, target), site);
    hash = mix(hash, r(s.memory, s.gp[4], 4));
    hash = mix(hash, r(s.memory, s.gp[4] + 4u, 4));
    hash = mix(hash, r(s.memory, s.gp[0], 4));
    log_call(hash);
    w(s.memory, s.observe, site, scratch, 4, std::uint32_t(hash));

    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 8u; // ret 4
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
    const auto stack = 0x20010040u + pick(32u) * 4u;

    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(scratch, 0u);
    const std::uint32_t off = pick(16u) * 0x10u;
    m.put(0x4f2950u, arena_mem);
    m.put(0x4f2954u, off);
    m.put(0x51daf4u, 0u);
    m.put(arena_mem + off + 0x300u, 0xffu, 1);

    if (shape == 7u) {
        const std::uint32_t targets[]{0x4f2950u, 0x4f2954u, 0x51daf4u};
        m.drop(targets[pick(3u)]);
    }

    m.put(stack, 0x10f000u + pick(0x100u));
    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_10fa30(v); }, dispatch_child);
}
void reference(WorldState &s) { original::run_10fa30(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_AUX_OBJECT_STATE");
    std::mt19937 rng(0x10fa30u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
