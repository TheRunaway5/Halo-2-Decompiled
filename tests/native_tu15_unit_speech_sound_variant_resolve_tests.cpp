// Validate native TU1.5 unit speech sound variant resolver (1D4400).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/ai/native_tu15_unit_speech_sound_variant_resolve.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_unit_speech_sound_variant_resolve_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail || target != 0x1e3f30u || site != 0x1d4433u)
        throw std::runtime_error("unexpected dispatch");
    const auto hash = entry_hash(s, target);
    log_call(hash);
    if (policy == 1u) throw std::runtime_error("variant lookup fault");
    const std::uint32_t def_ptr = r(s.memory, s.gp[4] + 4u, 4);
    const std::uint32_t out_slot = r(s.memory, s.gp[4] + 8u, 4);
    const std::uint32_t fa = r(s.memory, s.gp[4] + 12u, 4);
    const std::uint32_t fb = r(s.memory, s.gp[4] + 16u, 4);
    const std::uint32_t fc = r(s.memory, s.gp[4] + 20u, 4);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    const std::uint32_t resolved = def_ptr ^ fa ^ fb ^ fc ^ s.gp[0] ^ std::uint32_t(hash);
    w(s.memory, s.observe, target, out_slot, 4, resolved);
    w(s.memory, s.observe, target, kScratch, 4, acc ^ resolved);
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 36u; // ret 32
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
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
    const auto stack = 0x20010400u + pick(32u) * 4u;
    constexpr std::uint32_t req = 0x20020000u;
    constexpr std::uint32_t tags = 0x20022000u;
    constexpr std::uint32_t out = 0x20024000u;
    const auto tag_slot = pick(15u) | 1u;
    const auto tag_datum = (pick(0xffffu) << 16u) | tag_slot;

    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x1d4499u);
    m.put(req + 0x68u, tag_datum);
    m.put(req + 0x70u, std::uint32_t(rng()));
    m.put(req + 0x74u, std::uint32_t(rng()));
    m.put(req + 0x78u, std::uint32_t(rng()));
    m.put(0x4f0414u, tags);
    m.put(tags + (tag_slot << 4u) + 8u, 0x20050000u + pick(64u) * 4u);
    m.put(out, std::uint32_t(rng()));
    m.put(kScratch, std::uint32_t(rng()));

    if (shape == 7u) m.drop(req + 0x78u);
    else if (shape == 8u) m.drop(0x4f0414u);
    else if (shape == 9u) m.drop(out);

    random_abi(rng, c, stack);
    c.abi.gp[0] = req;
    c.abi.gp[6] = out;
    c.policy = (shape == 6u) ? 1u : 0u;
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_1d4400(v); }, route);
}
void reference(WorldState &s) { original::run_1d4400(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_UNIT_SPEECH_SOUND_VARIANT_RESOLVE");
    std::mt19937 rng(0x1d4400u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
