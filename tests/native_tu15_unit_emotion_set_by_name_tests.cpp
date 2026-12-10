// Validate native TU1.5 unit emotion name lookup and apply wrapper (111080)
// against its source body in source_unit_cinematic_tu15_generated.cpp.
#include "campaign/native_tu15_unit_emotion_set_by_name.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_unit_emotion_set_by_name_detail;

namespace {
constexpr std::uint32_t scratch = 0x10020000u;

void apply_child(WorldState &s) {
    auto hash = entry_hash(s, 0x1110d0u);
    hash = mix(hash, r(s.memory, s.gp[4] + 4u, 4));
    log_call(hash);
    w(s.memory, s.observe, 0x1110d0u, scratch, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 8u; // ret 4
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void run_1110d0(WorldState &s) { apply_child(s); }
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

    for (std::uint32_t k = 0; k < 13u; ++k) {
        m.put(0x44a9a4u + k * 4u, 0x10000010u + k * 7u);
    }
    std::uint32_t emotion_id = 0x10000010u + pick(13u) * 7u;
    if (shape == 0u || shape == 1u) emotion_id = 0x7000001u;
    else if (shape == 2u || shape == 3u) emotion_id = 0x22222222u;
    else if (shape == 4u) emotion_id = 0x10000010u; // index 0
    else if (shape == 5u) emotion_id = 0x10000010u + 12u * 7u; // index 12 (boundary!)

    m.put(scratch, 0u);
    m.put(stack, 0x110000u);
    if (shape == 7u) m.drop(0x44a9a4u);

    random_abi(rng, c, stack);
    c.abi.gp[1] = emotion_id;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_111080(v); }, apply_child);
}
void reference(WorldState &s) { original::run_111080(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_UNIT_EMOTION_SET_BY_NAME");
    std::mt19937 rng(0x111080u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
