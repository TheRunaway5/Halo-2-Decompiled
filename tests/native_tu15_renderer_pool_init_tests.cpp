// Validate native TU1.5 renderer pool initializer (1C7F0) against its source
// body in source_renderer_pool_tu15_generated.cpp.
#include "rendering/renderer/native_tu15_renderer_pool_init.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_renderer_pool_init_detail;

namespace {
constexpr std::uint32_t allocator_obj = 0x10000000u;
constexpr std::uint32_t vtable_base = 0x10010000u;
constexpr std::uint32_t alloc_fn_target = 0x0025a100u;
constexpr std::uint32_t pool_returned = 0x10020100u;
constexpr std::uint32_t scratch = 0x10030000u;

void dispatch_child(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail) throw std::runtime_error("Unexpected tail dispatch in 1c7f0");
    auto hash = mix(entry_hash(s, target), site);
    if (site == 0x1c84cu && target == alloc_fn_target) {
        hash = mix(hash, r(s.memory, s.gp[4], 4));
        hash = mix(hash, r(s.memory, s.gp[4] + 4u, 4));
        log_call(hash);
        w(s.memory, s.observe, site, scratch, 4, std::uint32_t(hash));
        std::mt19937_64 random(hash);
        s.gp[0] = pool_returned + (std::uint32_t(random()) & 0xffu);
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 8u;
    } else if (site == 0x1c86au && target == 0x13fc50u) {
        for (std::uint32_t off = 0u; off <= 0x24u; off += 4u) {
            hash = mix(hash, r(s.memory, s.gp[4] + off, 4));
        }
        log_call(hash);
        w(s.memory, s.observe, site, scratch, 4, std::uint32_t(hash));
        std::mt19937_64 random(hash);
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 40u;
    } else {
        throw std::runtime_error("Unexpected 1c7f0 dispatch");
    }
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
    const auto stack = 0x20010080u + pick(32u) * 4u;

    for (std::uint32_t at = stack - 0x60u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (std::uint32_t at = 0x52df98u; at <= 0x52dfccu; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(0x474cb8u, allocator_obj);
    m.put(0x494328u, std::uint32_t(rng()));
    m.put(allocator_obj, vtable_base);
    m.put(vtable_base, alloc_fn_target);
    m.put(scratch, 0u);

    if (shape == 7u) {
        const std::uint32_t targets[]{0x52dfa8u, 0x474cb8u, allocator_obj, vtable_base, 0x494328u};
        m.drop(targets[pick(5u)]);
    }

    m.put(stack, 0x1c700u + pick(0x100u));
    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_1c7f0(v); }, dispatch_child);
}
void reference(WorldState &s) { original::run_1c7f0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_RENDERER_POOL_INIT");
    std::mt19937 rng(0x1c7f0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
