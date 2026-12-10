// Validate native TU1.5 cloth instance creator (119060).
#include "native_tu15_frame_misc_harness.hpp"
#include "physics/native_tu15_cloth_instance_create.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_cloth_instance_create_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;

void init_cloth_stub(WorldState &s) {
    const auto hash = entry_hash(s, 0x119ac0u);
    log_call(hash);
    if (policy == 5u) throw std::runtime_error("init cloth fault");
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, 0x119ac0u, kScratch, 4, acc ^ s.gp[0] ^ r(s.memory, s.gp[4] + 4u, 4) ^ std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = (std::uint32_t(random()) & ~0xffu) | ((policy == 2u) ? 0u : 1u);
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 8u; // ret 4
}

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail) throw std::runtime_error("unexpected tail");
    const auto hash = entry_hash(s, target);
    log_call(hash);
    if (target == 0x16e6a0u && site == 0x11907eu) {
        if (policy == 4u) throw std::runtime_error("alloc fault");
        // Note: original preserves EDX = cloth_table across 0x16e6a0!
        std::mt19937_64 random(hash);
        s.gp[0] = (policy == 1u) ? 0xffffffffu : (0x00030000u | 3u); // odd slot 3
        s.gp[1] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
        return;
    }
    if (target == 0x16e8a0u && site == 0x1190bcu) {
        if (policy == 6u) throw std::runtime_error("free fault");
        const std::uint32_t acc = r(s.memory, kScratch, 4);
        w(s.memory, s.observe, target, kScratch, 4, acc ^ s.gp[0] ^ s.gp[2] ^ std::uint32_t(hash));
        std::mt19937_64 random(hash);
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
        return;
    }
    throw std::runtime_error("unexpected dispatch");
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(s, t, p, tail); }
static void run_119ac0(WorldState &s) { init_cloth_stub(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 11u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    constexpr std::uint32_t ctbl = 0x20020000u;
    constexpr std::uint32_t cdata = 0x20030000u;

    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x119199u);
    m.put(stack + 4u, (shape == 0u) ? 0xffffffffu : (pick(0xffffu) << 16u) | 1u);
    m.put(stack + 8u, (shape == 1u) ? 0xffffffffu : (pick(0xffffu) << 16u) | 5u);

    m.put(0x4ecc08u, ctbl);
    m.put(ctbl + 0x44u, cdata);
    for (std::uint32_t at = cdata + 3u * 0x1258u; at < cdata + 3u * 0x1258u + 0x20u; at += 4u)
        m.put(at, 0u);
    m.put(kScratch, std::uint32_t(rng()));

    if (shape == 9u) m.drop(0x4ecc08u);
    else if (shape == 10u) m.drop(cdata + 3u * 0x1258u);

    random_abi(rng, c, stack);
    if (shape == 2u) c.policy = 1u; // alloc failed
    else if (shape == 3u) c.policy = 2u; // init failed -> freed
    else if (shape == 6u) c.policy = 4u; // alloc fault
    else if (shape == 7u) c.policy = 5u; // init fault
    else if (shape == 8u) c.policy = 6u; // free fault
    else c.policy = 0u; // created!
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_119060(v); },
        route,
        [](auto &v) { init_cloth_stub(v); });
}
void reference(WorldState &s) { original::run_119060(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CLOTH_INSTANCE_CREATE");
    std::mt19937 rng(0x119060u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 4u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
