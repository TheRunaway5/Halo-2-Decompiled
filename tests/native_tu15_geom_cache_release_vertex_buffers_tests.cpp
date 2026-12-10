// Validate native TU1.5 geometry cache vertex buffer release pass (22A810).
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/native_tu15_geom_cache_release_vertex_buffers.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_geom_cache_release_vertex_buffers_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail) throw std::runtime_error("unexpected tail");
    if (target == 0x404e30u && site == 0x22a860u) {
        const auto hash = entry_hash(s, target);
        log_call(hash);
        if (policy == 2u) throw std::runtime_error("release buffer fault");
        const std::uint32_t acc = r(s.memory, kScratch, 4);
        w(s.memory, s.observe, target, kScratch, 4, acc ^ s.gp[0] ^ std::uint32_t(hash));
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
using frame_misc_harness::sign_extend;
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(s, t, p, tail); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 8u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    constexpr std::uint32_t block = 0x20020000u;
    constexpr std::uint32_t desc = 0x20021000u;
    constexpr std::uint32_t res = 0x20022000u;
    constexpr std::uint32_t subarr = 0x20023000u;

    for (std::uint32_t at = stack - 0x40u; at < stack + 0x10u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x22a880u);

    m.put(desc + 0x10u, (shape == 0u) ? 0u : 4u);
    m.put(desc + 0x14u, res);

    // Entry 0: invalid status
    m.put(res + 0x0cu, 0xffffffffu);
    // Entry 1: wrong kind (1 != 2)
    m.put(res + 0x10u, 1u, 1);
    m.put(res + 0x1cu, 0u);
    // Entry 2: direct vertex buffer
    m.put(res + 0x20u, 2u, 1);
    m.put(res + 0x24u, 0x40u, 2);
    m.put(res + 0x26u, 0xffffu, 2);
    m.put(res + 0x2cu, 1u);
    m.put(block + 0x8u + 0x40u + 0x10u, (shape == 1u) ? 0u : 0x30001000u);
    // Entry 3: indirect vertex buffer
    m.put(res + 0x30u, (shape == 2u) ? 1u : 2u, 1);
    m.put(res + 0x34u, 0x80u, 2);
    m.put(res + 0x36u, 2u, 2);
    m.put(res + 0x3cu, 1u);
    m.put(block + 0x8u + 0x80u + 4u, subarr);
    m.put(subarr + (2u << 5u) + 0x10u, (shape == 1u) ? 0u : 0x30002000u);
    m.put(kScratch, std::uint32_t(rng()));

    if (shape == 6u) m.drop(desc);
    else if (shape == 7u) m.drop(subarr);

    random_abi(rng, c, stack);
    c.abi.gp[0] = block;
    c.abi.gp[6] = desc;
    c.policy = (shape == 5u) ? 2u : 0u;
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_22a810(v); }, route);
}
void reference(WorldState &s) { original::run_22a810(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_GEOM_CACHE_RELEASE_VERTEX_BUFFERS");
    std::mt19937 rng(0x22a810u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
