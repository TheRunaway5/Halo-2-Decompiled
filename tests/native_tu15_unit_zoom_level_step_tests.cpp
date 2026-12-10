// Validate native TU1.5 unit zoom level advance step (CAE40).
#include "native_tu15_frame_misc_harness.hpp"
#include "input/native_tu15_unit_zoom_level_step.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_unit_zoom_level_step_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;

void tail_stub(WorldState &s) {
    const auto hash = entry_hash(s, 0x1060e0u);
    log_call(hash);
    if (policy == 2u) throw std::runtime_error("weapon zoom tail fault");
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, 0x1060e0u, kScratch, 4, acc ^ s.gp[0] ^ s.gp[1] ^ std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u;
}

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (target == 0x1060e0u && site == 0xcaeb8u && tail) {
        tail_stub(s);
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
    const unsigned shape = n % 10u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    constexpr std::uint32_t otbl = 0x20020000u;
    constexpr std::uint32_t odata = 0x20021000u;
    constexpr std::uint32_t uobj = 0x20022000u;
    constexpr std::uint32_t wobj = 0x20023000u;
    constexpr std::uint32_t tags = 0x20024000u;
    constexpr std::uint32_t wdef = 0x20025000u;
    constexpr std::uint32_t gg = 0x20026000u;
    constexpr std::uint32_t pc = 0x20027000u;

    const std::uint32_t uidx = pick(5u) | 1u;
    const std::uint32_t widx = 8u + pick(5u);
    const std::uint32_t tidx = pick(6u) | 1u;
    const std::uint32_t wh = (pick(0xffffu) << 16u) | widx;

    for (std::uint32_t at = stack - 0x20u; at < stack + 0x10u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0xcaef0u);

    m.put(0x4ecbd0u, otbl);
    m.put(otbl + 0x44u, odata);
    m.put(odata + uidx * 12u + 8u, uobj);
    m.put(odata + widx * 12u + 8u, wobj);

    const std::int8_t slot = (shape == 4u) ? -1 : std::int8_t(pick(4u));
    m.put(uobj + 0x212u, std::uint8_t(slot), 1);
    for (unsigned k = 0; k < 4u; ++k) m.put(uobj + 0x218u + k * 4u, (shape == 5u) ? 0xffffffffu : wh);

    m.put(wobj + 0u, (pick(0xffffu) << 16u) | tidx);
    m.put(0x4f0414u, tags);
    m.put(tags + (tidx << 4u) + 8u, wdef);
    m.put(wdef + 0x12eu, (shape == 1u) ? 0x1u : 0x0u, 1);
    m.put(wdef + 0x1feu, (shape == 0u || shape == 7u) ? 2u : 0u, 2);

    m.put(0x4ecc1cu, gg);
    m.put(gg + 0x134u, pc);
    m.put(pc + 0xb8u, (shape == 2u) ? 0u : 2u);
    m.put(kScratch, std::uint32_t(rng()));

    if (shape == 8u) m.drop(0x4ecbd0u);
    else if (shape == 9u) m.drop(0x4ecc1cu);

    random_abi(rng, c, stack);
    c.abi.gp[0] = (pick(0xffffu) << 16u) | uidx;
    c.abi.gp[1] = (shape == 3u) ? 2u : 0u;
    c.policy = (shape == 7u) ? 2u : 0u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_cae40(v); },
        [](auto &v) { dispatch_stub(v, 0x1060e0u, 0xcaeb8u, true); });
}
void reference(WorldState &s) { original::run_cae40(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_UNIT_ZOOM_LEVEL_STEP");
    std::mt19937 rng(0xcae40u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
