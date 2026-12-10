// Validate native TU1.5 sound scatter-gather buffer range bind (38BB54).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_sg_buffer_bind_range.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_sg_buffer_bind_range_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;

void reset_flags_stub(WorldState &s) {
    const auto hash = entry_hash(s, 0x38a9c4u);
    log_call(hash);
    if (policy == 2u) throw std::runtime_error("reset flags fault");
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, 0x38a9c4u, kScratch, 4, acc ^ s.gp[1] ^ std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u;
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
using frame_misc_harness::sign_extend;
static std::uint32_t selected(std::uint32_t p, halo2::SourcePhysicsContactImage) { return p; }
static void run_38a9c4(WorldState &s) { reset_flags_stub(s); }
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
    constexpr std::uint32_t desc = 0x20020000u;

    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x38bb78u);
    m.put(stack + 4u, pick(64u));
    m.put(stack + 8u, 1u + pick(8u));
    m.put(0x3913a0u, 0x20030000u);
    m.put(desc + 0u, 0u);
    m.put(desc + 4u, 0u);
    m.put(kScratch, std::uint32_t(rng()));

    if (shape == 3u) m.drop(0x3913a0u);
    else if (shape == 4u) m.drop(desc);

    random_abi(rng, c, stack);
    c.abi.gp[1] = desc;
    c.policy = (shape == 2u) ? 2u : 0u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_38bb54(v); },
        [](auto &v) { reset_flags_stub(v); });
}
void reference(WorldState &s) { original::run_38bb54(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_SG_BUFFER_BIND_RANGE");
    std::mt19937 rng(0x38bb54u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
