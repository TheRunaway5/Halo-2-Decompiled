// Validate native TU1.5 static registration vtable populator (85E70).
#include "native_tu15_frame_misc_harness.hpp"
#include "platform/native_tu15_static_registration_vtable_populate.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_static_registration_vtable_populate_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
using frame_misc_harness::sign_extend;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 20u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    const auto table_base = 0x20020000u + pick(16u) * 0x100u;
    const auto count_a_ptr = 0x20030000u + pick(16u) * 4u;
    const auto count_b_ptr = 0x20030200u + pick(16u) * 4u;

    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x88887777u);
    m.put(stack + 4u, count_a_ptr);
    m.put(count_a_ptr, std::uint32_t(rng()));
    m.put(count_b_ptr, std::uint32_t(rng()));
    for (std::uint32_t off = 0; off < 0x100u; off += 4u)
        m.put(table_base + off, std::uint32_t(rng()));

    if (shape == 0u) m.drop(table_base + 0x04u);
    else if (shape == 1u) m.drop(stack + 4u);
    else if (shape == 2u) m.drop(count_a_ptr);

    random_abi(rng, c, stack);
    c.abi.gp[0] = table_base;
    c.abi.gp[1] = count_b_ptr;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_85e70(v); });
}
void reference(WorldState &s) { original::run_85e70(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_STATIC_REGISTRATION_VTABLE_POPULATE");
    std::mt19937 rng(0x85e70u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 5u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
