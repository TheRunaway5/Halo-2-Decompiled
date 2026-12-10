// Validate native TU1.5 iterative 4-byte element quicksort (140910).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_level_handles_quicksort4.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_level_handles_quicksort4_detail;

namespace {
constexpr std::uint32_t kCmpFn = 0x1a6000u;

void stub_140bc0(WorldState &s) {
    const auto hash = entry_hash(s, 0x140bc0u);
    log_call(hash);
    if (policy == 2u) throw std::runtime_error("short sort fault");
    const std::uint32_t lo = r(s.memory, s.gp[4] + 4u, 4);
    const std::uint32_t hi = s.gp[0];
    // Perform deterministic in-place sort of [lo..hi]
    if (hi > lo) {
        for (std::uint32_t p = lo; p <= hi; p += 4u) {
            for (std::uint32_t q = p + 4u; q <= hi; q += 4u) {
                const std::int32_t vp = std::bit_cast<std::int32_t>(r(s.memory, p, 4));
                const std::int32_t vq = std::bit_cast<std::int32_t>(r(s.memory, q, 4));
                if (vp > vq) {
                    w(s.memory, s.observe, 0x140bc0u, p, 4, std::bit_cast<std::uint32_t>(vq));
                    w(s.memory, s.observe, 0x140bc0u, q, 4, std::bit_cast<std::uint32_t>(vp));
                }
            }
        }
    }
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 16u; // stdcall ret 12 + ret addr
}

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail || target != kCmpFn || (site != 0x14099au && site != 0x1409bau)) {
        throw std::runtime_error("unexpected dispatch");
    }
    const auto hash = entry_hash(s, target);
    log_call(hash);
    if (policy == 3u) throw std::runtime_error("cmp fault");
    const std::int32_t a = std::bit_cast<std::int32_t>(r(s.memory, s.gp[4] + 4u, 4));
    const std::int32_t b = std::bit_cast<std::int32_t>(r(s.memory, s.gp[4] + 8u, 4));
    std::mt19937_64 random(hash);
    s.gp[0] = (std::uint32_t(random()) & ~0xffu) | ((a > b) ? 1u : 0u);
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 16u;
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void run_140bc0(WorldState &s) { stub_140bc0(s); }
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
    constexpr std::uint32_t arr = 0x20020000u;

    for (std::uint32_t at = stack - 0x140u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x140a60u);
    m.put(stack + 4u, 0u);
    m.put(stack + 8u, kCmpFn);
    m.put(stack + 12u, 0x5555u);

    std::uint32_t count = 0u;
    if (shape == 0u) count = pick(2u);          // 0 or 1 -> fewer_than_two
    else if (shape == 1u) count = 2u + pick(7u); // 2..8 -> small_sort_only
    else count = 10u + pick(18u);                // 10..27 -> quicksort_partitioned

    for (std::uint32_t i = 0u; i < count; ++i) {
        std::uint32_t val = std::uint32_t(int(rng() % 50) - 25);
        if (shape == 2u) val = count - i;  // reverse sorted
        else if (shape == 3u) val = i;     // already sorted
        else if (shape == 4u) val = 7u;    // all equal
        m.put(arr + i * 4u, val);
    }

    if (shape == 9u) m.drop(arr);

    random_abi(rng, c, stack);
    c.abi.gp[0] = count;
    c.abi.gp[1] = arr;
    if (shape == 7u) c.policy = 2u;      // fault in 140bc0
    else if (shape == 8u) c.policy = 3u; // fault in cmp
    else c.policy = 0u;
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_140910(v); }, route,
        [](auto &v) { stub_140bc0(v); });
}
void reference(WorldState &s) { original::run_140910(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_LEVEL_HANDLES_QUICKSORT4");
    std::mt19937 rng(0x140910u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
