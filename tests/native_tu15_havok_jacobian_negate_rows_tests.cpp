// Validate native TU1.5 Havok constraint Jacobian row negator (2FC7F0).
#include "native_tu15_frame_misc_harness.hpp"
#include "physics/native_tu15_havok_jacobian_negate_rows.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_havok_jacobian_negate_rows_detail;

namespace {
constexpr std::uint32_t kMockAdd = 0x10030000u;

void build_child(WorldState &s) {
    const auto hash = entry_hash(s, 0x2fbba0u);
    log_call(hash);
    const std::uint32_t out_ptr = r(s.memory, s.gp[4] + 16u, 4);
    const std::uint32_t arr = r(s.memory, out_ptr, 4);
    const std::uint32_t cur = r(s.memory, arr + 4u, 4);
    const std::uint32_t add = r(s.memory, kMockAdd, 4);
    w(s.memory, s.observe, 0x2fbba0u, arr + 4u, 4, cur + add);
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 20u; // stdcall RET 16
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void run_2fbba0(WorldState &s) { build_child(s); }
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
    for (std::uint32_t at = stack - 0x60u; at < stack + 0x30u; at += 4u)
        m.put(at, std::uint32_t(rng()));

    constexpr std::uint32_t out_ptr = 0x10020000u;
    constexpr std::uint32_t arr = 0x10021000u;
    constexpr std::uint32_t data = 0x10040000u;
    m.put(stack, 0x2fc84cu);
    m.put(stack + 16u, out_ptr);

    for (std::uint32_t lane = 0u; lane < 4u; ++lane)
        m.put(0x461960u + lane * 4u, 0x80000000u);

    const std::uint32_t start = pick(4u);
    const std::uint32_t add = (shape == 0u) ? 0u : (1u + pick(5u));
    m.put(out_ptr, arr);
    m.put(arr, data);
    m.put(arr + 4u, start);
    m.put(kMockAdd, add);
    for (std::uint32_t off = 0u; off < 0x30u * (start + add + 1u); off += 4u)
        m.put(data + off, std::uint32_t(rng()));

    if (shape == 4u) {
        const std::uint32_t drops[]{out_ptr, arr, data, 0x461960u};
        m.drop(drops[pick(4u)]);
    }

    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_2fc7f0(v); }, build_child);
}
void reference(WorldState &s) { original::run_2fc7f0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_HAVOK_JACOBIAN_NEGATE_ROWS");
    std::mt19937 rng(0x2fc7f0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
