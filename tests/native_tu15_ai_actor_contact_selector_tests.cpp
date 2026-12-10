// Validate native TU1.5 AI actor contact selector (272200) against its source
// body in source_ai_actor_contact_selector_tu15_generated.cpp.
#include "campaign/ai/native_tu15_ai_actor_contact_selector.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_ai_actor_contact_selector_detail;

namespace {
constexpr std::uint32_t actor_base = 0x10000120u;
constexpr std::uint32_t record_base = 0x10010240u;
constexpr std::uint32_t scratch = 0x10020000u;

void dispatch_child(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (target != 0x267410u || site != 0x27220bu || tail) {
        throw std::runtime_error("Unexpected 272200 dispatch");
    }
    auto hash = mix(entry_hash(s, target), site);
    hash = mix(hash, r(s.memory, s.gp[4], 4));
    log_call(hash);
    w(s.memory, s.observe, site, scratch, 4, std::uint32_t(hash));

    std::mt19937_64 random(hash);
    s.gp[0] = (policy & 1u) ? 0u : record_base;
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u;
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

    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(scratch, 0u);
    m.put(actor_base + 0x338u, 0x12340000u | pick(64u));
    m.put(record_base, std::uint32_t(rng()), 2);

    std::uint32_t custom_policy = 0u;
    if (shape == 0u || shape == 1u) {
        m.put(actor_base + 0x338u, 0xffffffffu);
    } else if (shape == 2u || shape == 3u) {
        custom_policy = 1u;
    } else if (shape == 7u) {
        m.drop(pick(2u) ? (actor_base + 0x338u) : record_base);
    }

    m.put(stack, 0x272000u + pick(0x100u));
    random_abi(rng, c, stack);
    c.abi.gp[0] = actor_base;
    c.policy = custom_policy;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_272200(v); }, dispatch_child);
}
void reference(WorldState &s) { original::run_272200(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_AI_ACTOR_CONTACT_SELECTOR");
    std::mt19937 rng(0x272200u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
