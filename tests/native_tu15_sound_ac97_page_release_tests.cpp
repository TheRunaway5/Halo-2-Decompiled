// Validate native TU1.5 AC97 sound page release wrapper (387A1A) against its
// source body in source_sound_ac97_page_release_tu15_generated.cpp.
#include "audio/native_tu15_sound_ac97_page_release.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_ac97_page_release_detail;

namespace {
constexpr std::uint32_t query_fn_target = 0x00419100u;
constexpr std::uint32_t free_fn_target = 0x00419200u;
constexpr std::uint32_t counter_addr = 0x10000000u;
constexpr std::uint32_t scratch = 0x10010000u;

void dispatch_child(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    auto hash = mix(mix(entry_hash(s, target), site), tail ? 1u : 0u);
    if (site == 0x387a1eu && target == query_fn_target && !tail) {
        hash = mix(hash, r(s.memory, s.gp[4], 4));
        hash = mix(hash, r(s.memory, s.gp[4] + 4u, 4));
        log_call(hash);
        w(s.memory, s.observe, site, scratch, 4, std::uint32_t(hash));
        std::mt19937_64 random(hash);
        s.gp[0] = 1u + (std::uint32_t(random()) % 64u);
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 8u;
    } else if (site == 0x387a2cu && target == free_fn_target && tail) {
        hash = mix(hash, r(s.memory, s.gp[4], 4));
        hash = mix(hash, r(s.memory, s.gp[4] + 4u, 4));
        log_call(hash);
        w(s.memory, s.observe, site, scratch, 4, std::uint32_t(hash));
        std::mt19937_64 random(hash);
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 8u;
    } else {
        throw std::runtime_error("Unexpected 387a1a dispatch");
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
    const auto stack = 0x20010040u + pick(32u) * 4u;

    for (std::uint32_t at = stack - 0x40u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(scratch, 0u);
    m.put(0x41b644u, query_fn_target);
    m.put(0x3912a0u, counter_addr);
    m.put(counter_addr, 100u + pick(1000u));
    m.put(0x41b60cu, free_fn_target);

    if (shape == 7u) {
        const std::uint32_t targets[]{0x41b644u, 0x3912a0u, counter_addr, 0x41b60cu};
        m.drop(targets[pick(4u)]);
    }

    m.put(stack, 0x387000u + pick(0x100u));
    m.put(stack + 4u, 0x12340000u | pick(0x1000u));
    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_387a1a(v); }, dispatch_child);
}
void reference(WorldState &s) { original::run_387a1a(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_AC97_PAGE_RELEASE");
    std::mt19937 rng(0x387a1au + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
