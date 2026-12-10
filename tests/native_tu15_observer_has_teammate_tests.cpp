// Validate native TU1.5 observer teammate existence check (246E90) against its
// source body in source_unit_view_reset_tu15_generated.cpp.
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/units/native_tu15_observer_has_teammate.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_observer_has_teammate_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 5u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack + 0u, 0x247200u);

    const std::uint32_t arr = 0x10010000u;
    const std::uint32_t data = 0x10020000u;
    const std::uint32_t bmp = 0x10030000u;
    const std::uint32_t stride = 0x21cu;
    const std::uint32_t count = 6u;

    m.put(0x4f54f4u, arr);
    m.put(arr + 0x24u, stride);
    m.put(arr + 0x38u, count);
    m.put(arr + 0x44u, data);
    m.put(arr + 0x48u, bmp);

    std::uint32_t mask = 0u;
    for (std::uint32_t i = 0u; i < count; ++i) {
        const std::uint16_t salt = static_cast<std::uint16_t>(0x1000u + i);
        m.put(data + i * stride + 0u, salt, 2);
        m.put(data + i * stride + 0xc0u, static_cast<std::uint8_t>(i & 1u), 1);
    }

    const std::uint32_t self_idx = pick(count);
    const std::uint32_t self_salt = 0x1000u + self_idx;
    const std::uint32_t self_datum = (self_salt << 16u) | self_idx;
    const std::uint8_t self_team = static_cast<std::uint8_t>(pick(4u));
    m.put(data + self_idx * stride + 0xc0u, self_team, 1);

    switch (shape) {
    case 0: // teammate_found
    case 1:
        {
            const std::uint32_t mate = (self_idx + 1u + pick(count - 1u)) % count;
            mask = (1u << self_idx) | (1u << mate);
            m.put(data + mate * stride + 0xc0u, self_team, 1);
        }
        break;
    case 2: // no_teammate_empty
        mask = 0u;
        if (pick(2u)) m.put(arr + 0x38u, 0u);
        break;
    case 3: // no_teammate_exhausted (self + enemy only)
        {
            const std::uint32_t enemy = (self_idx + 1u) % count;
            mask = (1u << self_idx) | (1u << enemy);
            m.put(data + enemy * stride + 0xc0u, static_cast<std::uint8_t>(self_team ^ 1u), 1);
        }
        break;
    default: // fault injection
        mask = (1u << self_idx) | (1u << ((self_idx + 1u) % count));
        {
            const std::uint32_t drops[]{0x4f54f4u, arr, bmp, data + self_idx * stride + 0xc0u};
            m.drop(drops[pick(4u)]);
        }
        break;
    }

    m.put(bmp, mask);
    m.put(stack + 4u, self_datum);

    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_246e90(v); });
}
void reference(WorldState &s) { original::run_246e90(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_OBSERVER_HAS_TEAMMATE");
    std::mt19937 rng(0x246e90u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
