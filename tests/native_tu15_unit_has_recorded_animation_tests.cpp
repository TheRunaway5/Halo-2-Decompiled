// Validate native TU1.5 unit recorded-animation predicate (2039B0).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/scripting/native_tu15_unit_has_recorded_animation.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_unit_has_recorded_animation_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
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
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));

    constexpr std::uint32_t hdr = 0x10020000u;
    constexpr std::uint32_t bitset = 0x10021000u;
    constexpr std::uint32_t data = 0x10030000u;
    constexpr std::uint32_t stride = 0xa0u;
    const std::uint32_t target_unit = 0xe2000001u + (n % 17u);

    m.put(stack, 0x203a1au);
    m.put(stack + 4u, target_unit);
    m.put(0x5021fcu, hdr);
    m.put(hdr + 0x24u, stride);
    m.put(hdr + 0x44u, data);
    m.put(hdr + 0x48u, bitset);

    if (shape == 0u) {
        m.put(hdr + 0x38u, 0u);
    } else if (shape == 1u) {
        m.put(hdr + 0x38u, 1u + pick(8u));
        m.put(bitset, 0u);
    } else if (shape == 2u) {
        m.put(hdr + 0x38u, 4u);
        m.put(hdr + 0x44u, 0u);
        m.put(bitset, 1u);
    } else {
        const std::uint32_t count = 2u + pick(12u);
        m.put(hdr + 0x38u, count);
        std::uint32_t mask = 0u;
        for (std::uint32_t i = 0u; i < count; ++i) {
            if ((rng() & 1u) || i == count - 1u) mask |= (1u << i);
            const std::uint32_t slot = data + i * stride;
            m.put(slot + 0x04u, (rng() & 3u) == 0u ? target_unit : (target_unit ^ 0x10u));
            m.put(slot + 0x0au, (shape == 3u) ? 1u : (std::uint32_t(rng()) & 3u), 1);
        }
        if (shape == 4u || shape == 5u) {
            const std::uint32_t idx = pick(count);
            mask |= (1u << idx);
            m.put(data + idx * stride + 0x04u, target_unit);
            m.put(data + idx * stride + 0x0au, (shape == 4u) ? 0u : 2u, 1);
        }
        m.put(bitset, mask);
        if (shape == 7u) {
            const std::uint32_t drops[]{0x5021fcu, hdr, bitset, data};
            m.drop(drops[pick(4u)]);
        }
    }

    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_2039b0(v); });
}
void reference(WorldState &s) { original::run_2039b0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_UNIT_HAS_RECORDED_ANIMATION");
    std::mt19937 rng(0x2039b0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
