// Validate native TU1.5 transparent renderer storage initializer (1E0F0) against
// its source body in source_renderer_transparent_storage_tu15_generated.cpp.
#include "rendering/renderer/native_tu15_transparent_storage_init.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_transparent_storage_init_detail;

namespace {
constexpr std::uint32_t scratch = 0x10020000u;

struct Policy {
    std::uint32_t ret1 = 0x30000000u;
    std::uint32_t ret2 = 0x30020000u;
    std::uint32_t htable = 0x30040000u;
    unsigned valloc_count = 0u;
};

Policy active_policy{};
unsigned valloc_calls = 0u;

void valloc_child(WorldState &s) {
    auto hash = entry_hash(s, 0x33b3acu);
    for (std::uint32_t k = 1u; k <= 4u; ++k) hash = mix(hash, r(s.memory, s.gp[4] + k * 4u, 4));
    log_call(hash);
    w(s.memory, s.observe, 0x33b3acu, scratch, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    const std::uint32_t sz = r(s.memory, s.gp[4] + 8u, 4);
    s.gp[0] = (sz == 0x1c000u) ? active_policy.ret1 : active_policy.ret2;
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 20u; // ret 16
}

void hash_alloc_child(WorldState &s) {
    auto hash = entry_hash(s, 0x140c80u);
    for (std::uint32_t k = 1u; k <= 5u; ++k) hash = mix(hash, r(s.memory, s.gp[4] + k * 4u, 4));
    log_call(hash);
    w(s.memory, s.observe, 0x140c80u, scratch, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = active_policy.htable;
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 24u; // ret 20
}

void child_dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (target == 0x33b3acu) { valloc_child(s); return; }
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
static void run_33b3ac(WorldState &s) { valloc_child(s); }
static void run_140c80(WorldState &s) { hash_alloc_child(s); }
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

    for (std::uint32_t at = stack - 0x60u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(scratch, 0u);
    m.put(0x474cb8u, 0x10050000u + pick(0x100u) * 4u);
    m.put(0x4c2aa0u, std::uint32_t(rng()));
    m.put(0x4c2aa4u, std::uint32_t(rng()));
    m.put(0x4c2aa8u, std::uint32_t(rng()));
    m.put(0x4c2aacu, std::uint32_t(rng()));
    m.put(0x4c2ab0u, std::uint32_t(rng()));
    m.put(0x52dfd0u, std::uint32_t(rng()));

    p.ret1 = 0x30000000u + pick(0x100u) * 0x1000u;
    p.ret2 = 0x31000000u + pick(0x100u) * 0x1000u;
    p.htable = 0x32000000u + pick(0x100u) * 0x100u;

    if (shape == 0u) {
        p.ret1 = 0u; // primary_failed
    } else if (shape == 1u) {
        p.ret2 = 0u; // secondary_failed
    } else if (shape == 2u) {
        p.ret1 = 0u;
        p.ret2 = 0u; // both_failed
    } else if (shape == 7u) {
        const std::uint32_t drops[]{0x474cb8u, 0x4c2aa8u, 0x52dfd0u};
        m.drop(drops[pick(3u)]);
    }

    m.put(stack + 0x00u, 0x1e000u + pick(0x100u));
    random_abi(rng, c, stack);
    return out;
}

bool native(WorldState &s) {
    return owner::bridge(
        s,
        [](auto &v) { original::native_frame_misc_reference_1e0f0(v); },
        [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {
            child_dispatch(v, target, site, tail);
        },
        [](auto &v, std::uint32_t) { valloc_child(v); },
        hash_alloc_child);
}
void reference(WorldState &s) { original::run_1e0f0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_TRANSPARENT_STORAGE_INIT");
    std::mt19937 rng(0x1e0f0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        auto authored = author_with_policy(rng, n);
        active_policy = authored.p;
        if (!compare(n, authored.c, native, reference, t)) return 1;
    }
    if (!census_mode) {
        auto authored = author_with_policy(rng, 3u);
        active_policy = authored.p;
        check_refusals(authored.c, native);
    }
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
