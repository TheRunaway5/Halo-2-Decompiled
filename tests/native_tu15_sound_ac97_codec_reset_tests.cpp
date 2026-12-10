// Validate native TU1.5 AC97 codec soft-reset command (38EDAD) against its
// source body in source_sound_codec_initialization_tu15_generated.cpp.
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_ac97_codec_reset.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_ac97_codec_reset_detail;

namespace {
constexpr std::uint32_t scratch = 0x10030000u;

void write_child(WorldState &s) {
    const auto hash = entry_hash(s, 0x38ed90u);
    log_call(hash);
    w(s.memory, s.observe, 0x38ed90u, scratch, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = r(s.memory, scratch + 4u, 4);
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 12u; // stdcall RET 8
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void run_38ed90(WorldState &s) { write_child(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 4u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack + 0u, 0x38ee00u);
    m.put(scratch, 0u);
    m.put(scratch + 4u, (shape == 0u || shape == 1u) ? 1u : 0u);
    if (shape == 3u) m.drop(stack);

    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_38edad(v); }, write_child);
}
void reference(WorldState &s) { original::run_38edad(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_AC97_CODEC_RESET");
    std::mt19937 rng(0x38edadu + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
