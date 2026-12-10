// Validate native TU1.5 top-down virtual buffer allocator (11F3F0) against
// its source body in source_renderer_transparent_storage_tu15_generated.cpp.
#include "rendering/renderer/native_tu15_virtual_alloc_topdown.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_virtual_alloc_topdown_detail;

namespace {
constexpr std::uint32_t scratch = 0x10020000u;

struct Policy {
    std::uint32_t alloc_ret = 0x30000000u;
};

Policy active_policy{};

void alloc_child(WorldState &s) {
    auto hash = entry_hash(s, 0x33b3acu);
    for (std::uint32_t k = 1u; k <= 4u; ++k) hash = mix(hash, r(s.memory, s.gp[4] + k * 4u, 4));
    log_call(hash);
    w(s.memory, s.observe, 0x33b3acu, scratch, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = active_policy.alloc_ret;
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 20u; // ret 16
}

void child_dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    auto hash = entry_hash(s, target ^ (site << 1u) ^ (tail ? 1u : 0u));
    log_call(hash);
    w(s.memory, s.observe, site, scratch, 4, std::uint32_t(hash));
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
static void run_33b3ac(WorldState &s) { alloc_child(s); }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    child_dispatch(s, target, site, tail);
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
struct Authored {
    Case c;
    Policy p;
};

Authored author_with_policy(std::mt19937 &rng, unsigned n) {
    Authored out{};
    Case &c = out.c;
    Policy &p = out.p;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 8u;
    const auto stack = 0x20010200u + pick(32u) * 4u;

    for (std::uint32_t at = stack - 0x40u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(scratch, 0u);

    p.alloc_ret = 0x30000000u + pick(0x1000u) * 0x1000u;
    if (shape == 0u || shape == 1u) {
        p.alloc_ret = 0u; // alloc_failed
    } else if (shape == 7u) {
        m.drop(stack + 0x04u);
    }

    m.put(stack + 0x00u, 0x11f300u + pick(0x100u));
    if (shape != 7u) m.put(stack + 0x04u, 0x1000u + pick(0x8000u));
    random_abi(rng, c, stack);
    return out;
}

bool native(WorldState &s) {
    return owner::bridge(
        s,
        [](auto &v) { original::native_frame_misc_reference_11f3f0(v); },
        [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {
            child_dispatch(v, target, site, tail);
        },
        alloc_child);
}
void reference(WorldState &s) { original::run_11f3f0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_VIRTUAL_ALLOC_TOPDOWN");
    std::mt19937 rng(0x11f3f0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        auto authored = author_with_policy(rng, n);
        active_policy = authored.p;
        if (!compare(n, authored.c, native, reference, t)) return 1;
    }
    if (!census_mode) {
        auto authored = author_with_policy(rng, 2u);
        active_policy = authored.p;
        check_refusals(authored.c, native);
    }
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
