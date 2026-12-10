// Validate native TU1.5 sound frontend voice completion guard & retire trigger (388B72).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_frontend_voice_complete.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_frontend_voice_complete_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;

void voice_retire_stub(WorldState &s) {
    const auto hash = entry_hash(s, 0x38afc1u);
    log_call(hash);
    if (policy == 2u) throw std::runtime_error("voice retire fault");
    const std::uint32_t arg = r(s.memory, s.gp[4] + 4u, 4);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, 0x38afc1u, kScratch, 4, acc ^ s.gp[1] ^ arg ^ std::uint32_t(hash));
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
using frame_misc_harness::sign_extend;
static std::uint32_t selected(std::uint32_t p, halo2::SourcePhysicsContactImage) { return p; }
static void run_38afc1(WorldState &s) { voice_retire_stub(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 10u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    constexpr std::uint32_t ctx = 0x20020000u;
    constexpr std::uint32_t hwtbl = 0x20030000u;
    constexpr std::uint32_t voice = 0x20040000u;

    const std::uint32_t vid = (shape == 0u) ? (0x100u + pick(32u)) : pick(64u);
    const std::uint8_t subcnt = std::uint8_t(1u + pick(4u));

    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x388bd0u);
    m.put(stack + 4u, vid);

    m.put(ctx + 0x84u, (shape == 1u) ? 1u : 0u);
    m.put(0x391390u, hwtbl);
    m.put(hwtbl + (vid << 7u) + 4u, (shape == 2u) ? 0x800000u : 0x0u);
    m.put(ctx + 0x88u + vid * 4u, voice);
    m.put(voice + 0x64u, subcnt, 1);
    m.put(voice + 0xau + std::uint32_t(subcnt) * 2u, std::uint16_t((shape == 3u) ? (vid ^ 1u) : vid), 2);
    m.put(voice + 0x4cu, (shape == 4u) ? (voice + 0x4cu) : (voice + 0x100u));
    m.put(kScratch, std::uint32_t(rng()));

    if (shape == 8u) m.drop(0x391390u);
    else if (shape == 9u) m.drop(voice);

    random_abi(rng, c, stack);
    c.abi.gp[1] = ctx;
    c.policy = (shape == 7u) ? 2u : 0u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_388b72(v); },
        [](auto &v) { voice_retire_stub(v); });
}
void reference(WorldState &s) { original::run_388b72(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_FRONTEND_VOICE_COMPLETE");
    std::mt19937 rng(0x388b72u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
