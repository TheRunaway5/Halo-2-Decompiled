// Validate native TU1.5 Xbox XGetLanguage query (33A4A6) against
// its source body in source_cache_startup_tu15_generated.cpp.
#include "assets/native_tu15_xbox_get_language.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_xbox_get_language_detail;

namespace {
constexpr std::uint32_t scratch = 0x10020000u;

void query_child(WorldState &s) {
    auto hash = entry_hash(s, 0x2e101cu);
    for (std::uint32_t k = 1u; k <= 5u; ++k) hash = mix(hash, r(s.memory, s.gp[4] + k * 4u, 4));
    log_call(hash);
    const std::uint32_t status = r(s.memory, scratch, 4);
    const std::uint32_t out_val = r(s.memory, scratch + 4u, 4);
    const std::uint32_t val_ptr = r(s.memory, s.gp[4] + 12u, 4);
    w(s.memory, s.observe, 0x2e101cu, val_ptr, 4, out_val);
    w(s.memory, s.observe, 0x2e101cu, scratch + 8u, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = status;
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 24u; // stdcall ret 20
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void run_2e101c(WorldState &s) { query_child(s); }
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
    m.put(stack, 0x21c119u);

    std::uint32_t status = 0u;
    std::uint32_t lang = pick(10u);
    if (shape == 0u || shape == 1u) {
        status = 0x80000000u | pick(0x1000u); // negative NTSTATUS -> query_failed
    } else if (shape == 2u || shape == 3u) {
        status = pick(0x100u); // >= 0
        lang = 10u + pick(50u); // > 9 -> fallback 1
    } else if (shape == 4u) {
        lang = 9u; // boundary <= 9
    } else if (shape == 5u) {
        lang = 0u; // boundary <= 9
    } else if (shape == 7u) {
        m.drop(stack - 4u); // fault on push/read
    }

    m.put(scratch, status);
    m.put(scratch + 4u, lang);
    m.put(scratch + 8u, 0u);

    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_33a4a6(v); }, query_child);
}
void reference(WorldState &s) { original::run_33a4a6(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_XBOX_GET_LANGUAGE");
    std::mt19937 rng(0x33a4a6u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
