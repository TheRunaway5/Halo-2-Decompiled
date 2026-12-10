// Validate native TU1.5 unit speech mouth aperture smoother (18F7A0).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/ai/native_tu15_unit_speech_mouth_aperture_step.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_unit_speech_mouth_aperture_step_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail || target != 0xbcdf0u || site != 0x18f7b3u)
        throw std::runtime_error("unexpected dispatch");
    const auto hash = entry_hash(s, target);
    log_call(hash);
    if (policy == 2u) throw std::runtime_error("type check fault");
    const std::uint32_t mask = r(s.memory, s.gp[4] + 4u, 4);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, target, kScratch, 4, acc ^ mask ^ s.gp[0] ^ std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = (policy == 1u) ? 0u : (1u + std::uint32_t(random() % 5u));
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 8u; // ret 4
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(s, t, p, tail); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 12u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    constexpr std::uint32_t lg = 0x20020000u;
    constexpr std::uint32_t table = 0x20021000u;
    constexpr std::uint32_t data = 0x20022000u;
    constexpr std::uint32_t unit = 0x20030000u;
    const auto idx = pick(7u) | 1u;
    const auto unit_handle = (pick(0xffffu) << 16u) | idx;

    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x18f7f0u);
    m.put(0x4f9b5cu, lg);
    m.put(lg + 0x29u, (shape == 0u) ? 0u : 1u, 1);
    m.put(0x4ecbd0u, table);
    m.put(table + 0x44u, data);
    m.put(data + idx * 12u + 8u, unit);
    m.put(0x46a468u, std::bit_cast<std::uint32_t>(-0.25f));
    m.put(0x456918u, std::bit_cast<std::uint32_t>(0.25f));
    m.put(unit + 0x208u, std::bit_cast<std::uint32_t>(0.5f));
    m.put(kScratch, std::uint32_t(rng()));

    float target = 0.6f; // delta = +0.1 (unclamped)
    if (shape == 2u) target = 0.0f;       // delta = -0.5 (< -0.25 -> clamped_min)
    else if (shape == 3u) target = 1.0f;  // delta = +0.5 (> +0.25 -> clamped_max)
    else if (shape == 4u) target = 0.5f;  // delta = 0.0
    else if (shape == 5u) target = std::bit_cast<float>(0x7fc00001u); // NaN

    if (shape == 9u) m.drop(0x4f9b5cu);
    else if (shape == 10u) m.drop(0x4ecbd0u);
    else if (shape == 11u) m.drop(unit + 0x208u);

    random_abi(rng, c, stack);
    c.abi.gp[0] = unit_handle;
    c.abi.xmm[0][0] = std::bit_cast<std::uint32_t>(target);
    if (shape == 1u) c.policy = 1u;
    else if (shape == 8u) c.policy = 2u;
    else c.policy = 0u;
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_18f7a0(v); }, route);
}
void reference(WorldState &s) { original::run_18f7a0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_UNIT_SPEECH_MOUTH_APERTURE_STEP");
    std::mt19937 rng(0x18f7a0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
