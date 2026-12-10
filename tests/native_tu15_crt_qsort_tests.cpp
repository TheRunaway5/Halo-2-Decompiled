// Validate native TU1.5 MSVC CRT iterative quicksort (32B560).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_crt_qsort.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_crt_qsort_detail;

namespace {
void stub_dispatch(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    if (policy == 2u && target == 0x32b4f0u) throw std::runtime_error("short_sort fault");
    if (policy == 3u && target == 0x1a61e0u) throw std::runtime_error("cmp fault");

    std::mt19937_64 random(hash);
    if (target == 0x32b4f0u) {
        // short_sort(eax=hi, [esp+4]=lo, [esp+8]=width, [esp+12]=cmp), cdecl
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
        return;
    }

    // Comparator: cdecl int cmp(const void *a, const void *b)
    const std::uint32_t pa = r(s.memory, s.gp[4] + 4u, 4);
    const std::uint32_t pb = r(s.memory, s.gp[4] + 8u, 4);
    const std::int32_t va = std::int32_t(r(s.memory, pa, 4));
    const std::int32_t vb = std::int32_t(r(s.memory, pb, 4));
    s.gp[0] = (va < vb) ? 0xffffffffu : (va > vb ? 1u : 0u);
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u;
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t pc, bool b) {
    stub_dispatch(s, target, pc, b);
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 12u;
    const auto stack = 0x20010800u + pick(32u) * 4u;
    constexpr std::uint32_t arr = 0x20020000u;

    for (std::uint32_t at = stack - 0x160u; at < stack + 0x30u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x1a60e7u);
    m.put(stack + 4u, arr);

    std::uint32_t num = 12u;
    std::uint32_t width = 4u;
    if (shape == 0u) num = 0u;
    else if (shape == 1u) num = 1u;
    else if (shape == 2u) { num = 6u; width = 0u; }
    else if (shape == 3u) num = 2u + pick(7u); // 2..8 -> short_sorted_only
    else if (shape == 4u) { num = 10u + pick(14u); width = 4u; } // random values -> deep partitions
    else if (shape == 5u) { num = 18u; width = 8u; } // wider elements (multi-byte swaps)
    else if (shape == 6u) { num = 15u; width = 4u; } // reverse sorted
    else if (shape == 7u) { num = 16u; width = 4u; } // duplicates / equal-to-pivot trim
    else if (shape == 8u) { num = 22u; width = 4u; } // skewed to force both left/right stack pushes
    else if (shape == 9u) { num = 5u; width = 4u; }  // short_sort fault
    else if (shape == 10u) { num = 12u; width = 4u; } // cmp fault
    else { num = 12u; width = 4u; } // memory drop fault

    m.put(stack + 8u, num);
    m.put(stack + 12u, width);
    m.put(stack + 16u, 0x1a61e0u);

    const std::uint32_t elem_w = width ? width : 4u;
    for (std::uint32_t i = 0u; i < num; ++i) {
        std::uint32_t key = 0u;
        if (shape == 6u) key = 100u - i;
        else if (shape == 7u) key = (i % 3u) * 10u;
        else if (shape == 8u) key = (i < 4u) ? (50u + i) : ((i % 2u) ? (200u - i) : i);
        else key = pick(40u);
        m.put(arr + i * elem_w, key);
        if (elem_w == 8u) m.put(arr + i * elem_w + 4u, std::uint32_t(rng()));
    }

    if (shape == 11u) m.drop(arr + 4u * 4u);

    random_abi(rng, c, stack);
    if (shape == 9u) c.policy = 2u;
    else if (shape == 10u) c.policy = 3u;
    else c.policy = 0u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_32b560(v); },
        [](auto &v, std::uint32_t target, std::uint32_t pc) { stub_dispatch(v, target, pc, false); });
}
void reference(WorldState &s) { original::run_32b560(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CRT_QSORT");
    std::mt19937 rng(0x32b560u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
