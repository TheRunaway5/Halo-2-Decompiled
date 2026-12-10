// Validate native TU1.5 input controller profile builder (193A4C).
#include "native_tu15_frame_misc_harness.hpp"
#include "input/native_tu15_input_controller_profile_build.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_input_controller_profile_build_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail) throw std::runtime_error("unexpected tail");
    if (target == 0x21ee30u && site == 0x193a68u) {
        const auto hash = entry_hash(s, target);
        log_call(hash);
        if (policy == 2u) throw std::runtime_error("profile init fault");
        const std::uint32_t dst = s.gp[0];
        for (std::uint32_t off = 0; off < 0x1cu; off += 4u)
            w(s.memory, s.observe, target, dst + off, 4, std::uint32_t(hash) ^ off);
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
    const unsigned shape = n % 10u;
    const auto stack = 0x20010800u + pick(32u) * 4u;
    const std::uint32_t ctrl = pick(4u);
    const std::uint32_t src = 0x55d884u + ctrl * 0xc74u;
    const std::uint32_t dst = 0x52d4a8u + ctrl * 0x1cu;

    for (std::uint32_t at = stack - 0x80u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x193b30u);

    for (std::uint32_t i = 0; i < 10u; ++i) {
        m.put(0x44ecd4u + i * 4u, std::bit_cast<std::uint32_t>(1.0f + float(i) * 0.25f));
        m.put(0x44ecfcu + i * 4u, std::bit_cast<std::uint32_t>(0.5f + float(i) * 0.15f));
    }
    for (std::uint32_t at = dst - 0x20u; at < dst + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));

    m.put(src + 0u, std::uint32_t(rng()));
    const std::uint8_t layout = (shape < 4u) ? std::uint8_t(shape) : std::uint8_t(pick(5u));
    const std::uint8_t preset = (shape == 4u) ? 5u : std::uint8_t(pick(4u));
    const std::uint8_t sens = (shape == 5u) ? 0u : ((shape == 6u) ? 15u : std::uint8_t(1u + pick(10u)));
    m.put(src + 4u, layout, 1);
    m.put(src + 5u, preset, 1);
    m.put(src + 6u, sens, 1);
    m.put(kScratch, std::uint32_t(rng()));

    if (shape == 8u) m.drop(src);
    else if (shape == 9u) m.drop(dst);

    random_abi(rng, c, stack);
    c.abi.gp[0] = ctrl;
    c.policy = (shape == 7u) ? 2u : 0u;
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_193a4c(v); }, route);
}
void reference(WorldState &s) { original::run_193a4c(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_INPUT_CONTROLLER_PROFILE_BUILD");
    std::mt19937 rng(0x193a4cu + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 1u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
