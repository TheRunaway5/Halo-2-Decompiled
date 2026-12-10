// Validate native TU1.5 sound scatter-gather buffer voice bind (38BB72).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_sg_buffer_bind_voice.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_sg_buffer_bind_voice_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;

void bind_range_stub(WorldState &s) {
    const auto hash = entry_hash(s, 0x38bb54u);
    log_call(hash);
    if (policy == 2u) throw std::runtime_error("bind range fault");
    const std::uint32_t a0 = r(s.memory, s.gp[4] + 4u, 4);
    const std::uint32_t a1 = r(s.memory, s.gp[4] + 8u, 4);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, 0x38bb54u, kScratch, 4, acc ^ s.gp[1] ^ a0 ^ a1 ^ std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 12u; // ret 8
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
using frame_misc_harness::sign_extend;
static std::uint32_t selected(std::uint32_t p, halo2::SourcePhysicsContactImage) { return p; }
static void run_38bb54(WorldState &s) { bind_range_stub(s); }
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

    for (std::uint32_t at = stack - 0x20u; at < stack + 0x10u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x38bb90u);
    m.put(stack + 4u, pick(0x10000u));
    m.put(kScratch, std::uint32_t(rng()));

    if (shape == 3u) m.drop(stack);
    else if (shape == 4u) m.denied_write = stack - 4u;

    random_abi(rng, c, stack);
    c.policy = (shape == 2u) ? 2u : 0u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_38bb72(v); },
        [](auto &v) { bind_range_stub(v); });
}
void reference(WorldState &s) { original::run_38bb72(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_SG_BUFFER_BIND_VOICE");
    std::mt19937 rng(0x38bb72u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
