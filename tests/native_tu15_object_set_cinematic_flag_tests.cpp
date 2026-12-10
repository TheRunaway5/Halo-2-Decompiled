// Validate native TU1.5 object cinematic-control flag mutator (BDF70).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_object_set_cinematic_flag.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_object_set_cinematic_flag_detail;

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
    const unsigned shape = n % 5u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));

    constexpr std::uint32_t arr = 0x10020000u;
    constexpr std::uint32_t data = 0x10021000u;
    constexpr std::uint32_t obj = 0x10030000u;
    const std::uint32_t idx = pick(16u);
    const std::uint32_t datum = (shape == 0u) ? 0xffffffffu : ((0x1234u << 16u) | idx);

    m.put(stack, 0xbdfaau);
    m.put(stack + 4u, (shape == 1u) ? (1u | (std::uint32_t(rng()) & 0xffu)) : 0u);
    m.put(0x4ecbd0u, arr);
    m.put(arr + 0x44u, data);
    m.put(data + idx * 12u + 8u, obj);
    m.put(obj + 4u, std::uint32_t(rng()));
    if (shape == 4u) m.drop((n & 1u) ? 0x4ecbd0u : obj);

    random_abi(rng, c, stack);
    c.abi.gp[0] = datum;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_bdf70(v); });
}
void reference(WorldState &s) { original::run_bdf70(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_OBJECT_SET_CINEMATIC_FLAG");
    std::mt19937 rng(0xbdf70u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
