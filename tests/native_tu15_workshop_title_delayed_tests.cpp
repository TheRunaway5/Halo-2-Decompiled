// Validate native TU1.5 workshop script builtin cinematic_set_title_delayed (2B3620)
// against its source body in source_workshop_titles_tu15_generated.cpp.
#include "campaign/native_tu15_workshop_title_delayed.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_workshop_title_delayed_detail;

namespace {
constexpr std::uint32_t fn_def_base = 0x10010000u;
constexpr std::uint32_t params_base = 0x10020000u;
constexpr std::uint32_t scratch = 0x10030000u;

void dispatch_child(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (target == 0x212010u) {
        auto hash = entry_hash(s, target);
        for (std::uint32_t k = 1u; k <= 4u; ++k) hash = mix(hash, r(s.memory, s.gp[4] + k * 4u, 4));
        log_call(hash);
        const std::uint32_t ret_ptr = r(s.memory, scratch, 4);
        w(s.memory, s.observe, site, scratch + 4u, 4, std::uint32_t(hash));
        std::mt19937_64 random(hash);
        s.gp[0] = ret_ptr;
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 20u; // ret 16
        return;
    }
    if (target == 0x211da0u) {
        const auto hash = entry_hash(s, target);
        log_call(hash);
        w(s.memory, s.observe, site, scratch + 8u, 4, std::uint32_t(hash));
        std::mt19937_64 random(hash);
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u; // ret 0
        return;
    }
    s.required(site, target, tail);
}

void activate_child(WorldState &s) {
    auto hash = entry_hash(s, 0x13ecc0u);
    hash = mix(hash, r(s.memory, s.gp[4] + 4u, 4));
    hash = mix(hash, r(s.memory, s.gp[4] + 8u, 4));
    log_call(hash);
    w(s.memory, s.observe, 0x13ecc0u, scratch + 12u, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 12u; // ret 8
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t sign_extend(std::uint32_t x, unsigned n) {
    if (n == 1) return std::uint32_t(std::int32_t(std::bit_cast<std::int8_t>(std::uint8_t(x))));
    if (n == 2) return std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(x))));
    throw std::runtime_error("Unverified sign-extension width");
}
static void run_13ecc0(WorldState &s) { activate_child(s); }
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
    const auto stack = 0x20010200u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x40u; at += 4u)
        m.put(at, std::uint32_t(rng()));

    const std::int16_t fn_idx = static_cast<std::int16_t>(pick(64u));
    const std::uint32_t fn_def = fn_def_base + pick(8u) * 0x40u;

    m.put(0x480c00u + static_cast<std::uint32_t>(static_cast<std::int32_t>(fn_idx)) * 4u, fn_def);
    m.put(fn_def + 0xcu, static_cast<std::uint16_t>(2u + pick(3u)), 2);
    m.put(params_base + 0u, static_cast<std::uint16_t>(pick(32u)), 2);
    m.put(params_base + 4u, std::uint32_t(rng()));

    const bool eval_null = (shape == 0u || shape == 1u);
    m.put(scratch, eval_null ? 0u : params_base);
    m.put(scratch + 4u, 0u);
    m.put(scratch + 8u, 0u);
    m.put(scratch + 12u, 0u);

    m.put(stack + 0u, 0x2b0000u);
    m.put(stack + 4u, static_cast<std::uint16_t>(fn_idx), 2);
    m.put(stack + 6u, static_cast<std::uint16_t>(rng() & 0xffffu), 2);
    m.put(stack + 8u, std::uint32_t(rng()));
    m.put(stack + 0xcu, pick(2u));

    if (shape == 7u) {
        const std::uint32_t drops[]{0x480c00u + static_cast<std::uint32_t>(static_cast<std::int32_t>(fn_idx)) * 4u,
                                    fn_def + 0xcu, params_base + 4u};
        m.drop(drops[pick(3u)]);
    }

    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_2b3620(v); },
                         dispatch_child, activate_child);
}
void reference(WorldState &s) { original::run_2b3620(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_WORKSHOP_TITLE_DELAYED");
    std::mt19937 rng(0x2b3620u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
