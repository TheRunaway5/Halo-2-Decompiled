// Validate native TU1.5 cinematic title slot activation (13ECC0) against
// its source body in source_workshop_titles_tu15_generated.cpp.
#include "campaign/native_tu15_cinematic_title_activate.hpp"
#include "native_tu15_frame_misc_harness.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_cinematic_title_activate_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t sign_extend(std::uint32_t x, unsigned n) {
    if (n == 1) return std::uint32_t(std::int32_t(std::bit_cast<std::int8_t>(std::uint8_t(x))));
    if (n == 2) return std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(x))));
    throw std::runtime_error("Unverified sign-extension width");
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
constexpr std::uint32_t cin_base = 0x10000000u;
constexpr std::uint32_t gt_base = 0x10010000u;

std::uint32_t fbits(float v) { return std::bit_cast<std::uint32_t>(v); }

Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 8u;
    const auto stack = 0x20010200u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x40u; at += 4u)
        m.put(at, std::uint32_t(rng()));

    m.put(0x51df50u, cin_base);
    m.put(0x51df54u, gt_base);
    m.put(gt_base + 2u, static_cast<std::uint16_t>(30u + pick(31u)), 2);

    for (std::uint32_t k = 0u; k < 4u; ++k) {
        m.put(cin_base + 8u + k * 4u, static_cast<std::uint16_t>(pick(16u)), 2);
        m.put(cin_base + 10u + k * 4u, static_cast<std::uint16_t>(rng() & 0xffffu), 2);
    }

    float delay = float(pick(400u)) * 0.025f;
    std::uint16_t title = static_cast<std::uint16_t>(pick(32u));

    if (shape == 0u || shape == 1u) {
        // slots_full: all 4 occupied (none 0xffff)
    } else if (shape == 2u) {
        m.put(cin_base + 8u + 0u * 4u, 0xffffu, 2);
    } else if (shape == 3u) {
        m.put(cin_base + 8u + 1u * 4u, 0xffffu, 2);
    } else if (shape == 4u) {
        m.put(cin_base + 8u + 2u * 4u, 0xffffu, 2);
    } else if (shape == 5u) {
        m.put(cin_base + 8u + 3u * 4u, 0xffffu, 2);
        delay = -float(pick(100u)) * 0.05f;
    } else if (shape == 6u) {
        m.put(cin_base + 8u + pick(4u) * 4u, 0xffffu, 2);
        delay = 0.0f;
    } else {
        // fault injection
        m.put(cin_base + 8u, 0xffffu, 2);
        const std::uint32_t drops[]{0x51df50u, cin_base + 8u, 0x51df54u, gt_base + 2u};
        m.drop(drops[pick(4u)]);
    }

    m.put(stack + 0u, 0x2b3658u);
    m.put(stack + 4u, title, 2);
    m.put(stack + 6u, static_cast<std::uint16_t>(rng() & 0xffffu), 2);
    m.put(stack + 8u, fbits(delay));

    random_abi(rng, c, stack);
    if (shape == 6u && (n & 16u)) {
        // Exercise x87 overflow path as well.
        c.abi.x87_depth = 8u;
    }
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(
        s,
        [](auto &v) { original::native_frame_misc_reference_13ecc0(v); },
        [](long double x, std::uint16_t &st) {
            return halo2::physics_world_runtime_detail::integer_spill(x, st);
        });
}
void reference(WorldState &s) { original::run_13ecc0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CINEMATIC_TITLE_ACTIVATE");
    std::mt19937 rng(0x13ecc0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
